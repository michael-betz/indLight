// Christmas tree animations
#pragma once
#include "state.h"

// Render one frame into l[0 .. n-1].
// first is true on the first frame after the effect was (re)started.
typedef void (*EffectFn)(CRGB *l, uint16_t n, bool first);

struct Effect {
	const char *name;
	EffectFn fn;
	bool shuffle;  // part of the automatic rotation
	bool calm;     // slow and gentle, used in night mode
};

extern const Effect effects[];
extern const uint8_t N_EFFECTS;
extern const uint8_t FX_SOLID;  // index of the "Solid Color" effect
extern const uint8_t FX_TEST;   // index of the "Test Pattern" effect

// Virtual animation clock, scaled by the speed setting. Advanced by main.ino.
extern uint32_t fx_time;  // [ms]
extern float fx_dts;      // [s] animation time since last frame
extern float fx_rate;     // animation time since last frame / 25 ms (one frame at
                          // the original design speed). Scales per-frame steps.
