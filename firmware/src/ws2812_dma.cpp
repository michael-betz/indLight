// WS2812 output by I2S + DMA on GPIO3 (ESP8266), see include/ws2812_dma.h
//
// Register setup follows the core's I2S driver (core_esp8266_i2s.cpp), but
// with our own DMA descriptors: one chain over the whole encoded frame,
// ending in a zero buffer that loops on itself while idle. To send a frame,
// the idle loop is pointed at the frame for a moment.
#include "ws2812_dma.h"
#include <esp8266_peri.h>
#include <esp8266_undocumented.h>

extern "C" {
#include <ets_sys.h>
}

// SLC DMA descriptor, same layout as in the core
typedef struct slc_desc {
	uint32_t blocksize : 12;
	uint32_t datalen : 12;
	uint32_t unused : 5;
	uint32_t sub_sof : 1;
	uint32_t eof : 1;
	volatile uint32_t owner : 1;
	uint32_t *buf_ptr;
	struct slc_desc *volatile next_link_ptr;
} slc_desc_t;

#define IDLE_WORDS 8     // zero buffer looped between frames
#define MAX_DESC_BYTES 4092

static WsTiming tim;
static uint8_t div1, div2;
static uint32_t *buf;    // encoded frame
static int buf_words;
static int cur_bytes;   // LED data bytes the buffer is made for
static slc_desc_t *descs;
static int n_desc;
static slc_desc_t idle_desc, dummy_desc;
static uint32_t idle_buf[IDLE_WORDS];
static uint32_t frame_us, idle_us, t_free;
static bool running;

// Split the clock divider into the two hardware dividers (6 bit each)
static bool split_div(uint8_t div, uint8_t &d1, uint8_t &d2) {
	for (uint8_t a = 2; a <= 63; a++) {
		if (div % a == 0 && div / a >= 2 && div / a <= 63) {
			d1 = a;
			d2 = div / a;
			return true;
		}
	}
	return false;
}

bool ws_timing_valid(const WsTiming &t) {
	uint8_t a, b;
	return t.div >= WS_DIV_MIN && t.div <= WS_DIV_MAX && split_div(t.div, a, b) &&
		t.slots >= 2 && t.slots <= WS_SLOTS_MAX &&
		t.t0h >= 1 && t.t1h > t.t0h && t.t1h < t.slots;
}

static void desc_init(slc_desc_t *d, uint32_t *b, int bytes, slc_desc_t *next) {
	d->unused = 0;
	d->owner = 1;
	d->eof = 1;
	d->sub_sof = 0;
	d->datalen = bytes;
	d->blocksize = bytes;
	d->buf_ptr = b;
	d->next_link_ptr = next;
}

// duration of n 32-bit words on the line [us]
static uint32_t words_us(int n) {
	return (uint64_t)n * 32 * tim.div / 160 + 1;
}

static void wait_idle() {
	while (running && (int32_t)(micros() - t_free) < 0)
		yield();
}

static void start_hw() {
	pinMode(3, FUNCTION_1);  // GPIO3 = I2SO_DATA, clock pins are not used

	// SLC DMA: reset, mode 1, our descriptors, no interrupts
	ETS_SLC_INTR_DISABLE();
	SLCC0 |= SLCRXLR | SLCTXLR;
	SLCC0 &= ~(SLCRXLR | SLCTXLR);
	SLCIC = 0xFFFFFFFF;
	SLCC0 &= ~(SLCMM << SLCM);
	SLCC0 |= (1 << SLCM);
	SLCRXDC |= SLCBINR | SLCBTNR;
	SLCRXDC &= ~(SLCBRXFE | SLCBRXEM | SLCBRXFM);
	// Data to I2S goes through RXLINK. TXLINK is unused but needs a valid descriptor.
	SLCTXL &= ~(SLCTXLAM << SLCTXLA);
	SLCRXL &= ~(SLCRXLAM << SLCRXLA);
	SLCTXL |= (uint32_t)&dummy_desc << SLCTXLA;
	SLCRXL |= (uint32_t)&idle_desc << SLCRXLA;
	// No SLC interrupt sources, but the interrupt line must be enabled again
	// (like the core's I2S driver does): left masked, the WiFi stack got
	// slow at sending, about 15% of the web pages were cut short.
	SLCIE = 0;
	ETS_SLC_INTR_ENABLE();
	SLCTXL |= SLCTXLS;
	SLCRXL |= SLCRXLS;

	// I2S: reset, DMA, 16 bit dual channel, start
	I2S_CLK_ENABLE();
	I2SIC = 0x3F;
	I2SIE = 0;
	I2SC &= ~(I2SRST);
	I2SC |= I2SRST;
	I2SC &= ~(I2SRST);
	I2SFC &= ~(I2SDE | (I2STXFMM << I2STXFM) | (I2SRXFMM << I2SRXFM));
	I2SFC |= I2SDE;
	I2SCC &= ~((I2STXCMM << I2STXCM) | (I2SRXCMM << I2SRXCM));
	I2SC |= I2STXS;
}

static void set_clock() {
	uint32_t c = I2SC | I2STXR;  // hold the transmitter in reset while changing
	I2SC = c;
	c &= ~(I2STSM | I2SRSM | (I2SBMM << I2SBM) | (I2SBDM << I2SBD) | (I2SCDM << I2SCD));
	c |= I2SRF | I2SMR | I2SRMS | I2STMS | (div1 << I2SBD) | (div2 << I2SCD);
	I2SC = c;
	I2SC = c & ~I2STXR;
}

bool ws_dma_begin(const WsTiming &t, int n_bytes) {
	uint8_t d1, d2;
	if (!ws_timing_valid(t) || !split_div(t.div, d1, d2))
		return false;

	int words = (n_bytes * 8 * t.slots + 31) / 32 + 1;  // one extra word: the line ends low
	int nd = (words * 4 + MAX_DESC_BYTES - 1) / MAX_DESC_BYTES;

	// the DMA must not read the old buffer while we replace it
	wait_idle();
	free(buf);
	free(descs);
	buf = (uint32_t *)calloc(words, 4);
	descs = (slc_desc_t *)calloc(nd, sizeof(slc_desc_t));
	if (!buf || !descs) {
		free(buf);
		free(descs);
		buf = NULL;
		descs = NULL;
		// back to the old size and timing, which did fit
		if (running)
			ws_dma_begin(tim, cur_bytes);
		return false;
	}
	buf_words = words;
	cur_bytes = n_bytes;
	n_desc = nd;
	tim = t;
	div1 = d1;
	div2 = d2;

	for (int i = 0; i < n_desc; i++) {
		int bytes = min(MAX_DESC_BYTES, buf_words * 4 - i * MAX_DESC_BYTES);
		desc_init(&descs[i], buf + i * (MAX_DESC_BYTES / 4), bytes,
			i + 1 < n_desc ? &descs[i + 1] : &idle_desc);
	}
	frame_us = words_us(buf_words);
	idle_us = words_us(IDLE_WORDS);

	if (!running) {
		desc_init(&idle_desc, idle_buf, sizeof(idle_buf), &idle_desc);
		desc_init(&dummy_desc, idle_buf, sizeof(idle_buf), &dummy_desc);
		start_hw();
		running = true;
	}
	set_clock();
	t_free = micros();
	return true;
}

void ws_dma_show(const uint8_t *p, int n) {
	if (!buf)
		return;
	wait_idle();

	const uint32_t p0 = ((1u << tim.t0h) - 1) << (tim.slots - tim.t0h);
	const uint32_t p1 = ((1u << tim.t1h) - 1) << (tim.slots - tim.t1h);
	if (n > cur_bytes)
		n = cur_bytes;

	// MSB first; the I2S unit sends the upper half of each word first
	uint64_t acc = 0;
	int nb = 0;
	uint32_t *o = buf;
	for (int i = 0; i < n; i++) {
		uint8_t b = p[i];
		for (int k = 0; k < 8; k++) {
			acc = (acc << tim.slots) | ((b & 0x80) ? p1 : p0);
			b <<= 1;
			nb += tim.slots;
			if (nb >= 32) {
				nb -= 32;
				*o++ = (uint32_t)(acc >> nb);
			}
		}
	}
	if (nb)
		*o++ = (uint32_t)(acc << (32 - nb));
	while (o < buf + buf_words)
		*o++ = 0;

	// Let the idle loop run into the frame. The DMA follows the link at the
	// end of the zero buffer, so after two idle periods it surely left.
	// The frame's last descriptor leads back to the idle loop.
	idle_desc.next_link_ptr = &descs[0];
	delayMicroseconds(2 * idle_us + 5);
	idle_desc.next_link_ptr = &idle_desc;

	// frame done + reset time before the buffer may be touched again
	t_free = micros() + frame_us + 300;
}
