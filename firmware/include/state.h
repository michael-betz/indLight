// State shared between the animation engine (main.ino) and the web interface
#pragma once
#define FASTLED_INTERNAL  // silence FastLED's build banner
#include <FastLED.h>
#include "config.h"
#include "ws2812_dma.h"

// Order in which the strip expects the colors. Each entry says which
// channel (0 = red, 1 = green, 2 = blue) goes out first, second, third.
static const char *const COLOR_ORDERS[] = {"RGB", "RBG", "GRB", "GBR", "BRG", "BGR"};
static const uint8_t COLOR_MAP[][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
#define N_COLOR_ORDERS 6

// Strip setup, changed at /led and saved to EEPROM (src/settings.cpp)
struct LedSetup {
	WsTiming timing;
	uint8_t order;
	uint16_t n_leds;
};
#define LED_SETUP_DEFAULT {WS_DEFAULT_TIMING, LED_ORDER, N_LEDS}

// Time zones for the day / night schedule, as POSIX TZ strings
static const char *const TIMEZONES[][2] = {
	{"US Pacific", "PST8PDT,M3.2.0,M11.1.0"},
	{"US Mountain", "MST7MDT,M3.2.0,M11.1.0"},
	{"US Central", "CST6CDT,M3.2.0,M11.1.0"},
	{"US Eastern", "EST5EDT,M3.2.0,M11.1.0"},
	{"UTC", "UTC0"},
	{"UK", "GMT0BST,M3.5.0/1,M10.5.0"},
	{"Central Europe", "CET-1CEST,M3.5.0,M10.5.0/3"},
};
#define N_TIMEZONES 7

// Day mode during office hours, a dim and calm night mode otherwise.
// Changed at the web interface (/daynight), saved automatically (src/settings.cpp).
struct Schedule {
	bool enabled;              // day & night mode on. Off: always day
	uint16_t day_start;        // [minutes after midnight]
	uint16_t day_end;
	uint8_t days;              // bit 0 = Monday .. bit 6 = Sunday
	uint8_t day_brightness;
	uint8_t night_brightness;
	uint16_t night_speed;      // [%] of the day speed
	uint8_t tz;                // index into TIMEZONES
};
#define SCHEDULE_DEFAULT {true, DAY_START, DAY_END, DAY_DAYS, BRIGHTNESS, NIGHT_BRIGHTNESS, NIGHT_SPEED, TIMEZONE}

struct TreeState {
	// settings, changed by the web interface
	bool power = true;
	bool shuffle = true;
	uint16_t interval = MODE_SECONDS;  // [s] per animation when shuffling
	int16_t bright_override = -1;      // brightness set on the home page, until the next day / night switch
	uint16_t speed = 100;              // [%] animation speed
	CRGB color = CRGB(255, 60, 0);     // for the "Solid Color" mode

	LedSetup led = LED_SETUP_DEFAULT;
	bool led_changed = false;          // apply g.led in the main loop

	Schedule sched = SCHEDULE_DEFAULT;
	bool sched_changed = false;        // save (and maybe switch day / night) in the main loop

	// requests from the web interface, handled in the main loop
	int8_t req_mode = -1;
	bool req_next = false;

	// status, written by the main loop
	int8_t mode = -1;
	uint32_t mode_start = 0;  // millis() when the current animation started
	bool night = false;       // night mode active
	uint16_t fps = 0;
};

extern TreeState g;
