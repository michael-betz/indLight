// --------------------------------------
//  indLight: Christmas tree firmware for ESP8266
// --------------------------------------
// Build / Upload / Monitor it with
// $ platformio run -t upload -t monitor
//
// Plays Christmas animations (src/effects.cpp) on a WS2812 strip and changes
// them every few minutes. Outside office hours a dim, calm night mode
// (src/daynight.cpp). Web interface at http://tree.local or http://tree/
// (src/web.cpp). Settings in include/config.h

#include "state.h"
#include "ws2812_dma.h"
#include "effects.h"
#include "web.h"
#include "wifi.h"
#include "settings.h"
#include "daynight.h"

#define PIN_TRIGGER 2  // GPIO2 -> U3B -> P4 pin 2: high while a frame is sent (scope trigger)
#define FX_NONE   -1  // no crossfade running

TreeState g;

static CRGB bufs[2][N_LEDS];  // the current and the previous animation
static CRGB frame[N_LEDS];    // crossfade result
static uint8_t out_buf[N_LEDS * 3];

static int8_t prev_fx = FX_NONE;
static uint8_t cur_buf = 0;
static bool cur_first = true;
static uint32_t fade_start, last_frame;
static uint8_t power_level = 0;  // fades lights on / off
static uint8_t startup_level = 0; // slow fade in after power-up
static uint8_t bright_level;     // fades between day and night brightness
static bool sched_save;          // schedule changed, save soon
static uint32_t t_sched, t_daynight;
static uint16_t frame_count;
static uint32_t fps_time;
static LedSetup active_led;  // the setup the LED output currently runs with

// Output a frame: apply brightness, power on/off, the power budget and the
// strip's color order. raw: send the colors unchanged (test pattern)
static void show(const CRGB *src, bool raw = false) {
	const uint16_t n = active_led.n_leds;
	uint8_t sc = raw ? 255 : scale8(scale8(bright_level, power_level), startup_level);

	uint32_t sum = 0;
	for (uint16_t i = 0; i < n; i++)
		sum += src[i].r + src[i].g + src[i].b;
	sum = sum * sc / 255;

	const uint32_t budget = MAX_LIT_LEDS * 3 * 255;
	if (sum > budget && !raw)
		sc = (uint32_t)sc * budget / sum;

	const uint8_t *map = COLOR_MAP[active_led.order];
	uint8_t *p = out_buf;
	for (uint16_t i = 0; i < n; i++) {
		const uint8_t c[3] = {scale8(src[i].r, sc), scale8(src[i].g, sc), scale8(src[i].b, sc)};
		*p++ = c[map[0]];
		*p++ = c[map[1]];
		*p++ = c[map[2]];
	}
	GPOS = 1 << PIN_TRIGGER;  // rising edge: frame starts (within 0.1 ms)
	ws_dma_show(out_buf, n * 3);
	GPOC = 1 << PIN_TRIGGER;
}

static void start_effect(int8_t fx) {
	prev_fx = g.mode;
	g.mode = fx;
	cur_buf ^= 1;
	cur_first = true;
	fill_solid(bufs[cur_buf], N_LEDS, CRGB::Black);
	g.mode_start = fade_start = millis();
	Serial.printf("Animation: %s\n", effects[fx].name);
}

static int8_t random_effect() {
	int8_t fx;
	do {
		fx = random8(N_EFFECTS);
	} while (!effects[fx].shuffle || fx == g.mode || (g.night && !effects[fx].calm));
	return fx;
}

static void render_frame() {
	uint32_t now = millis();
	uint32_t dt = now - last_frame;
	last_frame = now;
	if (dt > 100)  // after a stall, don't let the animations jump
		dt = 100;

	// virtual animation clock in us, so slow speeds don't lose fractions
	static uint64_t fx_us;
	uint32_t speed = g.night ? (uint32_t)g.speed * g.sched.night_speed / 100 : g.speed;
	uint32_t us = (uint64_t)dt * 1000 * speed * SPEED_SCALE / 10000;
	fx_us += us;
	fx_time = fx_us / 1000;
	fx_dts = us / 1e6f;
	fx_rate = us / 25000.0f;

	// after power-up: dark, then a slow fade in
	if (now < STARTUP_DARK_MS)
		startup_level = 0;
	else if (now < STARTUP_DARK_MS + STARTUP_FADE_MS)
		startup_level = (uint64_t)(now - STARTUP_DARK_MS) * 255 / STARTUP_FADE_MS;
	else
		startup_level = 255;

	// power on / off fades over ~1 s
	if (g.power)
		power_level = qadd8(power_level, 8);
	else
		power_level = qsub8(power_level, 8);

	// brightness changes fade over a few seconds
	uint8_t target = g.bright_override >= 0 ? g.bright_override
		: g.night ? g.sched.night_brightness : g.sched.day_brightness;
	if (bright_level < target)
		bright_level++;
	else if (bright_level > target)
		bright_level--;

	const uint16_t n = active_led.n_leds;
	effects[g.mode].fn(bufs[cur_buf], n, cur_first);
	cur_first = false;

	uint32_t fe = now - fade_start;
	if (g.mode == FX_TEST) {
		prev_fx = FX_NONE;
		show(bufs[cur_buf], true);
	} else if (prev_fx != FX_NONE && fe < FADE_MS) {
		CRGB *old = bufs[cur_buf ^ 1];
		if (prev_fx >= 0)
			effects[prev_fx].fn(old, n, false);
		uint8_t a = fe * 255 / FADE_MS;
		for (uint16_t i = 0; i < n; i++)
			frame[i] = blend(old[i], bufs[cur_buf][i], a);
		show(frame);
	} else {
		prev_fx = FX_NONE;
		show(bufs[cur_buf]);
	}

	frame_count++;
	if (now - fps_time >= 1000) {
		g.fps = frame_count * 1000 / (now - fps_time);
		frame_count = 0;
		fps_time = now;
	}
}

// Switch the LED output to g.led (timing, color order, number of LEDs)
static void apply_led_setup() {
	// blank the old strip length first, so no LEDs keep shining past a shorter one
	memset(out_buf, 0, sizeof(out_buf));
	ws_dma_show(out_buf, active_led.n_leds * 3);
	if (ws_dma_begin(g.led.timing, g.led.n_leds * 3)) {
		active_led = g.led;
	} else {
		Serial.println("LED setup: out of memory, keeping the old one");
		g.led = active_led;
	}
}

// Runs right after reset, before anything else: drive the LED data line low.
// Until now GPIO3 (RX) is an input and the line may float high, which can
// latch up the first LED of a strip that is still powering up.
extern "C" void preinit() {
	pinMode(PIN_DATA, OUTPUT);
	digitalWrite(PIN_DATA, LOW);
}

void setup() {
	// TX only: GPIO3 (RX) is the LED data line, driven by I2S
	Serial.begin(115200, SERIAL_8N1, SERIAL_TX_ONLY);
	settings_load();
	if (!ws_dma_begin(g.led.timing, g.led.n_leds * 3)) {
		Serial.println("LED output: out of memory");
		g.led = LED_SETUP_DEFAULT;
		ws_dma_begin(g.led.timing, g.led.n_leds * 3);
	}
	active_led = g.led;
	pinMode(PIN_TRIGGER, OUTPUT);
	digitalWrite(PIN_TRIGGER, LOW);
	// clear every LED a few times, in case the first frame came while the
	// supply was still settling
	for (uint8_t i = 0; i < 5; i++) {
		show(bufs[0]);
		delay(20);
	}

	random16_set_seed(RANDOM_REG32);
	random16_add_entropy(RANDOM_REG32);

	Serial.printf("\nThis is indLight, %d LEDs\n", g.led.n_leds);
	daynight_begin();
	bright_level = g.sched.day_brightness;
	wifi_begin();
	web_begin();

	// the animations run right away, WiFi connects in the background
	start_effect(random_effect());
	prev_fx = FX_NONE;
	last_frame = fps_time = millis();
}

void loop() {
	wifi_loop();
	web_loop();

	uint32_t now = millis();
	if (now - last_frame < 1000 / FPS)
		return;

	// day / night: check every second, and right after a schedule change
	if (g.sched_changed || now - t_daynight >= 1000) {
		if (g.sched_changed) {
			g.sched_changed = false;
			daynight_set_tz();
			sched_save = true;
			t_sched = now;
		}
		t_daynight = now;
		bool night = night_now();
		if (night != g.night) {
			g.night = night;
			g.bright_override = -1;  // the schedule's brightness applies again
			Serial.println(night ? "Night mode" : "Day mode");
			// switch to a fitting animation, unless one was picked on purpose
			bool special = g.mode == FX_SOLID || g.mode == FX_TEST;
			if (!special && (!night || !effects[g.mode].calm))
				start_effect(random_effect());
		}
	}
	if (sched_save && now - t_sched > 3000) {  // save once the changes settled
		sched_save = false;
		settings_save_schedule();
	}

	// requests from the web interface
	if (g.led_changed) {
		g.led_changed = false;
		apply_led_setup();
	}
	if (g.req_mode >= 0) {
		int8_t m = g.req_mode;
		g.req_mode = -1;
		if (m != g.mode) {
			if (m == prev_fx)  // effect can't render into two buffers at once
				prev_fx = FX_NONE;
			start_effect(m);
		}
	}
	if (g.req_next) {
		g.req_next = false;
		start_effect(random_effect());
	}
	if (g.shuffle && g.mode != FX_TEST && now - g.mode_start > g.interval * 1000UL)
		start_effect(random_effect());

	render_frame();
}
