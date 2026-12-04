// WS2812 output by I2S + DMA on GPIO3 (ESP8266), no CPU timing involved.
//
// The I2S data line is GPIO3 (RX). Each LED bit becomes a number of slots of
// the I2S bit clock: a "0" is high for t0h slots, a "1" for t1h slots.
// The default is the WS2812B datasheet timing (5 MHz clock, 200 ns slots,
// 6 slots per bit):
//   "0": 400 ns high, 800 ns low   "1": 800 ns high, 400 ns low
// Other strips: change it at runtime on the /led page.
//
// The whole frame is encoded into one buffer and sent by DMA. Between frames
// the DMA loops over a small zero buffer, which keeps the line low (= reset).
// Nothing is interrupted by WiFi and nothing blocks interrupts.
#pragma once
#include <Arduino.h>

// Timing, can be changed at runtime (web interface /led)
struct WsTiming {
	uint8_t div;    // I2S clock divider: one slot = div / 160 MHz = div * 6.25 ns
	uint8_t slots;  // slots per LED bit
	uint8_t t0h;    // high slots of a "0"
	uint8_t t1h;    // high slots of a "1"
};

// WS2812B: 200 ns slots, 6 per bit: "0" = 400 ns high, "1" = 800 ns high, 1200 ns per bit
#define WS_DEFAULT_TIMING {32, 6, 2, 4}

#define WS_DIV_MIN 8      // 50 ns slots
#define WS_DIV_MAX 128    // 800 ns slots
#define WS_SLOTS_MAX 16

// Is the timing usable? The divider must split into two hardware dividers.
bool ws_timing_valid(const WsTiming &t);

// Start the I2S / DMA (first call, takes over GPIO3) or change the timing
// and the frame size. Returns false if out of memory or the timing is
// invalid; the previous setup then stays active.
bool ws_dma_begin(const WsTiming &t, int n_bytes);

// Send n bytes (already in the strip's color order). Waits until the
// previous frame is out, encodes, starts the DMA and returns: the data is
// sent in the background (~6.5 ms for 225 LEDs).
void ws_dma_show(const uint8_t *p, int n);
