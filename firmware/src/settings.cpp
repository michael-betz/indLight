// Settings kept in flash (EEPROM sector at 0x7B000 of the 512 KB layout)
#include <EEPROM.h>
#include "settings.h"

#define MAGIC 0x54524533  // "TRE3", change when the layout of Stored changes

struct Stored {
	uint32_t magic;
	LedSetup led;
	Schedule sched;
	uint32_t check;
};

// Older versions: "TRE1" without schedule, "TRE2" with another schedule
// layout. Both start with the LED setup, which is kept.
#define MAGIC_V1 0x54524531
#define MAGIC_V2 0x54524532
struct StoredOld {
	uint32_t magic;
	LedSetup led;
};

static LedSetup saved_led = LED_SETUP_DEFAULT;

static uint32_t fnv1a(const void *data, size_t n) {
	const uint8_t *p = (const uint8_t *)data;
	uint32_t h = 2166136261u;
	for (size_t i = 0; i < n; i++)
		h = (h ^ p[i]) * 16777619u;
	return h;
}

static uint32_t checksum(const Stored &s) {
	return fnv1a(&s, offsetof(Stored, check));  // everything before check
}

bool led_setup_valid(const LedSetup &s) {
	return ws_timing_valid(s.timing) && s.order < N_COLOR_ORDERS &&
		s.n_leds >= 1 && s.n_leds <= N_LEDS;
}

bool schedule_valid(const Schedule &s) {
	return s.day_start < 24 * 60 && s.day_end < 24 * 60 &&
		s.days < 0x80 && s.night_speed >= 10 && s.night_speed <= 400 && s.tz < N_TIMEZONES;
}

void settings_load() {
	EEPROM.begin(sizeof(Stored));
	Stored s;
	EEPROM.get(0, s);
	if (s.magic == MAGIC_V1 || s.magic == MAGIC_V2) {  // keep the LED setup of older versions
		StoredOld old;
		EEPROM.get(0, old);
		if (led_setup_valid(old.led)) {
			g.led = saved_led = old.led;
			Serial.println("Settings: loaded LED setup (old format)");
		}
		return;
	}
	if (s.magic != MAGIC || s.check != checksum(s))
		return;
	if (led_setup_valid(s.led))
		g.led = saved_led = s.led;
	if (schedule_valid(s.sched))
		g.sched = s.sched;
	Serial.println("Settings: loaded");
}

static bool write() {
	Stored s;
	memset(&s, 0, sizeof(s));
	s.magic = MAGIC;
	s.led = saved_led;
	s.sched = g.sched;
	s.check = checksum(s);
	EEPROM.put(0, s);
	return EEPROM.commit();
}

bool settings_save_led() {
	saved_led = g.led;
	return write();
}

bool settings_save_schedule() {
	return write();
}
