// indLight Christmas tree configuration. All values can be overridden
// from build_flags in platformio.ini, e.g. -D N_LEDS=150
#pragma once

#define PIN_DATA 3            // GPIO3 = RX of the ESP-02, buffered by U3A to P3

#ifndef N_LEDS
	#define N_LEDS 225        // number of LEDs on the strip (maximum, can be lowered at /led)
#endif
#ifndef LED_ORDER
	#define LED_ORDER 2       // color order, index into COLOR_ORDERS (state.h): 2 = GRB
#endif
#ifndef MAX_LIT_LEDS
	#define MAX_LIT_LEDS 100  // power budget: never draw more than this many LEDs at full white
#endif
#ifndef BRIGHTNESS
	#define BRIGHTNESS 255    // default global brightness (0 .. 255)
#endif
#ifndef MODE_SECONDS
	#define MODE_SECONDS 180  // default time per animation when shuffling
#endif
#ifndef FADE_MS
	#define FADE_MS 3000      // crossfade time between animations
#endif
#ifndef SPEED_SCALE
	#define SPEED_SCALE 50    // [%] animation speed at 1.0x in the web interface
#endif
#ifndef DAY_START
	#define DAY_START (8 * 60)   // office hours [minutes after midnight], day mode
#endif
#ifndef DAY_END
	#define DAY_END (18 * 60)
#endif
#ifndef DAY_DAYS
	#define DAY_DAYS 0x1F        // office days, bit 0 = Monday .. bit 6 = Sunday
#endif
#ifndef NIGHT_BRIGHTNESS
	#define NIGHT_BRIGHTNESS 40  // night mode brightness (0 .. 255)
#endif
#ifndef NIGHT_SPEED
	#define NIGHT_SPEED 50       // [%] of the day speed in night mode
#endif
#ifndef TIMEZONE
	#define TIMEZONE 0           // index into TIMEZONES (state.h): 0 = US Pacific
#endif
#ifndef STARTUP_DARK_MS
	#define STARTUP_DARK_MS 1500   // all LEDs off after power-up (WiFi starts meanwhile)
#endif
#ifndef STARTUP_FADE_MS
	#define STARTUP_FADE_MS 10000  // then fade in this slowly: no big current step on weak supplies
#endif
#ifndef FPS
	#define FPS 40
#endif
#ifndef HOSTNAME
	#define HOSTNAME "tree"  // DHCP and mDNS name: http://tree/ or http://tree.local
#endif
#ifndef AP_NAME
	#define AP_NAME "Christmas Tree Setup"  // WiFi network opened when the tree can't connect
#endif
#ifndef AP_WINDOW_S
	#define AP_WINDOW_S 300   // the setup network may only open this long after power-on
#endif
#ifndef AP_PASSWORD
	#define AP_PASSWORD ""    // empty: open network, else at least 8 characters
#endif

// Define LED0_AT_TOP if the strip starts at the top of the tree.
// Effects with a direction (snow, meteors, fireworks) use it.
