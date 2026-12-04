// Christmas tree animations
//
// Built on FastLED's color math (palettes, Perlin noise, blending). Ideas from
// Mark Kriegsman's FastLED demos (TwinkleFOX, Pride, Pacifica, NoisePlusPalette),
// written from scratch here, timed by a virtual clock so the speed is adjustable.
#include "effects.h"

uint32_t fx_time = 0;
float fx_dts = 0.025f;
float fx_rate = 1.0f;

// ---------------------------------------------------------------------------
//  Helpers
// ---------------------------------------------------------------------------
static inline uint32_t hash32(uint32_t x) {
	x ^= x >> 16; x *= 0x7feb352d;
	x ^= x >> 15; x *= 0x846ca68b;
	x ^= x >> 16;
	return x;
}

// Sine wave over the virtual clock: one cycle per period_ms
static uint8_t wave8(uint32_t period_ms, uint8_t lo, uint8_t hi, uint8_t phase = 0) {
	uint8_t th = (uint64_t)(fx_time % period_ms) * 256 / period_ms + phase;
	return lo + scale8(sin8(th), hi - lo);
}

static uint16_t wave16(uint32_t period_ms, uint16_t lo, uint16_t hi, uint16_t phase = 0) {
	uint16_t th = (uint64_t)(fx_time % period_ms) * 65536 / period_ms + phase;
	return lo + (((uint32_t)(sin16(th) + 32768) * (hi - lo)) >> 16);
}

// Perlin noise, stretched to use more of the 0 .. 255 range
static inline uint8_t nz(uint16_t x, uint16_t y) {
	uint8_t v = qsub8(inoise8(x, y), 16);
	return qadd8(v, scale8(v, 39));
}

// Like nz(), but with a fractional time t in 8.8 fixed point: interpolates
// between neighbouring noise samples, for very slow but smooth motion
static uint8_t nz_smooth(uint16_t x, uint32_t t) {
	uint16_t ti = t >> 8;  // noise repeats every 65536, so wrapping is seamless
	uint8_t a = inoise8(x, ti), b = inoise8(x, (uint16_t)(ti + 1));
	uint8_t v = qsub8(lerp8by8(a, b, t & 0xFF), 16);
	return qadd8(v, scale8(v, 39));
}

// Map height above the bottom of the tree to the strip index
static inline uint16_t idx(int h, uint16_t n) {
#ifdef LED0_AT_TOP
	return n - 1 - h;
#else
	return h;
#endif
}

// Add a color at a fractional height, anti-aliased over two pixels
static void add_aa(CRGB *l, uint16_t n, float h, CRGB c) {
	if (h <= -1.0f || h >= n)
		return;
	int i = floorf(h);
	uint8_t f = (h - i) * 255;
	if (i >= 0) {
		CRGB a = c;
		l[idx(i, n)] += a.nscale8(255 - f);
	}
	if (i + 1 < n) {
		CRGB b = c;
		l[idx(i + 1, n)] += b.nscale8(f);
	}
}

// Scale a per-frame amount (fade step, probability, decay) by the animation
// time that passed, so effects slow down as a whole, not just their motion.
// Fractions are rounded randomly to stay correct on average.
static uint8_t per_frame(uint8_t amount) {
	float x = amount * fx_rate;
	if (x >= 255)
		return 255;
	uint8_t q = x;
	if (random8() < (uint8_t)((x - q) * 256))
		q++;
	return q;
}

static float randf(float lo, float hi) {
	return lo + (hi - lo) * random16() / 65535.0f;
}

// Glitter: random pixels flash up and decay slowly
static uint8_t glow[N_LEDS];

static void glitter(CRGB *l, uint16_t n, uint8_t chance, uint8_t decay, CRGB c) {
	if (random8() < per_frame(chance))
		glow[random16(n)] = 255;
	decay = per_frame(decay);
	for (uint16_t i = 0; i < n; i++) {
		if (!glow[i])
			continue;
		CRGB s = c;
		l[i] += s.nscale8(scale8(glow[i], glow[i]));
		glow[i] = qsub8(glow[i], decay);
	}
}

// ---------------------------------------------------------------------------
//  Palettes
// ---------------------------------------------------------------------------
#define RED   0xB80400
#define GRN   0x00580C
#define WHT   0x606060
static const CRGBPalette16 pal_rgw(
	RED, RED, RED, RED, RED, RED, RED, RED,
	RED, RED, WHT, WHT, GRN, GRN, GRN, GRN
);
static const CRGBPalette16 pal_holly(
	0x00580C, 0x00580C, 0x00580C, 0x00580C, 0x00580C, 0x00580C, 0x00580C, 0x00580C,
	0x00580C, 0x00580C, 0x00580C, 0x00580C, 0x00580C, 0x00580C, 0x00580C, 0xB00402
);
static const CRGBPalette16 pal_candy(
	RED, RED, WHT, WHT, RED, RED, WHT, WHT,
	RED, RED, WHT, WHT, RED, RED, WHT, WHT
);
static const CRGBPalette16 pal_snow(
	0x304048, 0x304048, 0x304048, 0x304048, 0x304048, 0x304048, 0x304048, 0x304048,
	0x304048, 0x304048, 0x304048, 0x304048, 0x304048, 0x304048, 0x304048, 0xE0F0FF
);
static const CRGBPalette16 pal_ice(
	0x0C1040, 0x0C1040, 0x0C1040, 0x0C1040, 0x0C1040, 0x0C1040, 0x0C1040, 0x0C1040,
	0x0C1040, 0x0C1040, 0x0C1040, 0x0C1040, 0x182080, 0x182080, 0x182080, 0x5080C0
);
static const CRGBPalette16 pal_c9(  // old school incandescent C9 bulbs
	0xB80400, 0x902C02, 0x046002, 0x070758, 0x606820, 0xB80400, 0x902C02, 0x046002,
	0x070758, 0x606820, 0xB80400, 0x902C02, 0x046002, 0x070758, 0x606820, 0xB80400
);
static const CRGBPalette16 pal_fairy(
	0xFFE042, 0xFFE042, 0xFFE042, 0xFFE042, 0x3F3810, 0x3F3810, 0x3F3810, 0x3F3810,
	0xFFE042, 0xFFE042, 0xFFE042, 0xFFE042, 0xFF9020, 0xFF9020, 0x3F3810, 0xFFFFFF
);
static const CRGBPalette16 pal_gold(
	0xFFB000, 0xFF8000, 0xFFE070, 0xC06000, 0xFFB000, 0xFF8000, 0xFFE070, 0xC06000,
	0xFFB000, 0xFF8000, 0xFFE070, 0xC06000, 0xFFB000, 0xFF8000, 0xFFE070, 0xFFFFFF
);
static const CRGBPalette16 pal_aurora(
	0x000000, 0x002010, 0x006030, 0x00C050, 0x00FF60, 0x00E080, 0x00A0A0, 0x0060C0,
	0x2030C0, 0x5000C0, 0x8000A0, 0x500060, 0x200030, 0x004020, 0x00A040, 0x000000
);
static const CRGBPalette16 pal_frost(
	0x000010, 0x000830, 0x001060, 0x0020A0, 0x0040C0, 0x0070E0, 0x40A0FF, 0xA0D0FF,
	0x40A0FF, 0x0070E0, 0x0040C0, 0x0020A0, 0x001060, 0x000830, 0x000010, 0x000000
);

static const CRGBPalette16 *const xmas_pals[] = {
	&pal_rgw, &pal_holly, &pal_candy, &pal_snow, &pal_ice, &pal_c9, &pal_fairy, &pal_gold
};

// ---------------------------------------------------------------------------
//  Effects
// ---------------------------------------------------------------------------

// Every pixel twinkles on and off on its own clock, a new palette color each time
static void fx_twinkle(CRGB *l, uint16_t n, bool first) {
	static const CRGBPalette16 *pal;
	if (first)
		pal = xmas_pals[random8(sizeof(xmas_pals) / sizeof(xmas_pals[0]))];

	for (uint16_t i = 0; i < n; i++) {
		uint32_t h = hash32(i + 1);
		uint32_t period = 1200 + (h & 0xFFF);  // 1.2 .. 5.3 s per twinkle
		uint32_t t = fx_time + (h >> 12);
		uint32_t cyc = t / period;
		uint32_t ph = (t % period) * 256 / period;
		uint32_t hc = hash32(i * 7919u ^ (cyc * 2654435761u));
		if ((hc & 0xFF) > 150) {  // pixel stays dark during this cycle
			l[i] = CRGB::Black;
			continue;
		}
		// fast attack, slow decay
		uint8_t b = ph < 64 ? ph * 4 : 255 - (ph - 64) * 4 / 3;
		b = scale8(b, b);
		l[i] = ColorFromPalette(*pal, hc >> 8, b, NOBLEND);
	}
}

// Flowing rainbow with breathing hue density and brightness waves.
// All hue math in 8.8 fixed point so nothing ever jumps.
static void fx_rainbow(CRGB *l, uint16_t n, bool first) {
	uint16_t base = (uint64_t)fx_time * 256 / 30;         // 8.8 hue, drifts ~33 hues/s
	uint16_t dh = wave16(34000, 384, 768);       // 1.5 .. 3 hues per LED, 8.8
	uint8_t sat = wave8(11000, 190, 255);
	for (uint16_t i = 0; i < n; i++) {
		int32_t d = (int32_t)i - n / 2;          // breathe around the middle
		uint8_t hue = (base + d * dh) >> 8;
		uint8_t w = sin8(i * 7 - fx_time / 6);
		l[idx(i, n)] = CHSV(hue, sat, 64 + scale8(w, 191));
	}
}

// Red and white stripes spiraling up the tree
static void fx_candy_cane(CRGB *l, uint16_t n, bool first) {
	for (uint16_t i = 0; i < n; i++) {
		uint8_t s = sin8(i * 20 - fx_time / 12);
		uint8_t a = s < 104 ? 0 : s > 152 ? 255 : (s - 104) * 5;
		l[idx(i, n)] = blend(CRGB(220, 0, 0), CRGB(150, 150, 150), a);
	}
}

// Random sparks in Christmas colors
static void fx_confetti(CRGB *l, uint16_t n, bool first) {
	fadeToBlackBy(l, n, per_frame(10));
	uint8_t chance = per_frame(160);
	for (uint8_t k = 0; k < 1 + n / 80; k++) {
		if (random8() < chance) {
			const CRGBPalette16 &p = random8() & 1 ? pal_rgw : pal_gold;
			l[random16(n)] += ColorFromPalette(p, random8());
		}
	}
}

// Colored dots weaving up and down the tree
static void fx_juggle(CRGB *l, uint16_t n, bool first) {
	static const CRGB cols[] = {
		CRGB(255, 160, 0), CRGB(255, 0, 0), CRGB(0, 255, 0), CRGB(200, 200, 200), CRGB(0, 80, 255)
	};
	fadeToBlackBy(l, n, per_frame(24));
	for (uint8_t k = 0; k < 5; k++) {
		uint16_t p = wave16(9000 + k * 2300, 0, n - 1, k * 13107);
		l[p] |= cols[k];
	}
}

// Northern lights: slow Perlin noise curtains in green, teal and purple
static void fx_aurora(CRGB *l, uint16_t n, bool first) {
	uint32_t t1 = (uint64_t)fx_time * 256 / 120;  // 8.8 fixed point noise time
	uint32_t t2 = (uint64_t)fx_time * 256 / 50;
	for (uint16_t i = 0; i < n; i++) {
		uint8_t c = nz_smooth(i * 24, t1);
		uint8_t b = qsub8(nz_smooth(i * 14 + 40000, t2), 60);
		b = qadd8(b, b);
		b = scale8(b, b);
		l[idx(i, n)] = ColorFromPalette(pal_aurora, c, b);
	}
}

// Icy blue shimmer from two layers of noise, with sparkling frost
static void fx_frost(CRGB *l, uint16_t n, bool first) {
	uint16_t t1 = fx_time / 30, t2 = fx_time / 45 + 5000, t3 = fx_time / 15;
	for (uint16_t i = 0; i < n; i++) {
		uint8_t c = (nz(i * 40, t1) + nz(i * 25 + 20000, t2)) / 2;
		uint8_t b = 40 + scale8(nz(i * 10 + 9999, t3), 215);
		l[i] = ColorFromPalette(pal_frost, c, b);
	}
	glitter(l, n, 60, 6, CRGB(180, 200, 255));
}

// Snowflakes drifting down over a dark blue night sky
static void fx_snowfall(CRGB *l, uint16_t n, bool first) {
	struct Flake { float h, v; uint8_t b; };
	static Flake fl[24];
	const uint8_t nf = constrain(n / 10, 4, 24);
	float dt = fx_dts;

	if (first)
		for (uint8_t k = 0; k < nf; k++)
			fl[k] = {randf(0, n), randf(1.5f, 6.0f), (uint8_t)random8(80, 255)};

	uint16_t t = fx_time / 20;
	for (uint16_t i = 0; i < n; i++)
		l[i] = CRGB(0, 0, 3 + scale8(nz(i * 30, t), 12));

	for (uint8_t k = 0; k < nf; k++) {
		Flake &f = fl[k];
		f.h -= f.v * dt;
		if (f.h < -1)
			f = {(float)n + randf(0, n / 4), randf(1.5f, 6.0f), (uint8_t)random8(80, 255)};
		add_aa(l, n, f.h, CRGB(f.b, f.b, f.b));
	}
}

// Shooting stars with sparkling tails
static void fx_meteor(CRGB *l, uint16_t n, bool first) {
	struct Meteor { float h, v; CRGB c; };
	static Meteor m[4];
	static const CRGB cols[] = {
		CRGB(255, 255, 255), CRGB(255, 180, 40), CRGB(120, 180, 255), CRGB(255, 80, 160)
	};
	float dt = fx_dts;

	if (first)
		for (auto &x : m)
			x = {-100.0f, 0, CRGB::Black};

	// random decay gives the trails a sparkly look
	uint8_t chance = per_frame(128);
	for (uint16_t i = 0; i < n; i++)
		if (random8() < chance)
			l[i].nscale8(random8(160, 230));

	for (auto &x : m) {
		if (x.h < -20) {
			if (random8() < per_frame(3))  // launch a new one now and then
				x = {(float)n + randf(0, 20), randf(25, 90), cols[random8(4)]};
			continue;
		}
		x.h -= x.v * dt;
		add_aa(l, n, x.h, x.c);
		add_aa(l, n, x.h + 0.5f, x.c);
	}
}

// Rockets shoot up the tree and burst into colorful sparks
static void fx_fireworks(CRGB *l, uint16_t n, bool first) {
	struct Spark { float h, v; CRGB c; uint8_t life; };
	static Spark sp[40];
	static float rh, rv;  // rocket height, velocity
	static bool rocket;
	const float g = 120.0f;  // gravity [LEDs / s^2]
	float dt = fx_dts;

	if (first) {
		for (auto &s : sp) s.life = 0;
		rocket = false;
	}

	fadeToBlackBy(l, n, per_frame(60));

	if (!rocket && random8() < per_frame(6)) {
		float apex = randf(n * 0.35f, n * 0.95f);
		rh = 0;
		rv = sqrtf(2 * g * apex);
		rocket = true;
	}
	if (rocket) {
		rv -= g * dt;
		rh += rv * dt;
		add_aa(l, n, rh, CRGB(120, 60, 10));
		if (rv <= 0) {  // burst
			rocket = false;
			uint8_t hue = random8();
			uint8_t k = 0;
			for (auto &s : sp) {
				if (s.life || k >= 16) continue;
				CRGB c = random8() < 40 ? CRGB(255, 255, 255) : CRGB(CHSV(hue + random8(30), 255, 255));
				float v = randf(5, 45) * (random8() & 1 ? 1 : -1);
				s = {rh, v, c, 255};
				k++;
			}
		}
	}
	float drag = powf(0.96f, fx_rate);
	uint8_t burn = per_frame(4);
	for (auto &s : sp) {
		if (!s.life) continue;
		s.v *= drag;
		s.v -= 15 * dt;
		s.h += s.v * dt;
		s.life = qsub8(s.life, burn);
		CRGB c = s.c;
		c.nscale8(s.life);
		if (s.life < 100 && random8() < 40)  // crackle when fading out
			c = CRGB::Black;
		add_aa(l, n, s.h, c);
	}
}

// Warm, gently flickering candle light
static void fx_candles(CRGB *l, uint16_t n, bool first) {
	uint16_t t1 = fx_time / 3, t2 = fx_time;
	for (uint16_t i = 0; i < n; i++) {
		uint8_t f = nz(i * 57, t1);
		uint8_t flick = scale8(inoise8(i * 113 + 777, t2), 60);
		uint8_t b = qsub8(70 + scale8(f, 170), flick);
		l[i] = CHSV(16 + (f >> 5), 225, b);
	}
}

// Old school C9 bulbs: alternate blink, chase and random twinkle
static void fx_retro(CRGB *l, uint16_t n, bool first) {
	static const CRGB c9[] = {
		CRGB(255, 10, 0), CRGB(255, 90, 0), CRGB(0, 200, 10), CRGB(10, 20, 255), CRGB(255, 180, 0)
	};
	uint8_t pattern = (fx_time / 15000) % 3;
	for (uint16_t i = 0; i < n; i++) {
		uint8_t b;
		switch (pattern) {
			case 0:  // alternate
				b = sin8(fx_time / 4 + (i & 1) * 128);
				b = scale8(b, b);
				break;
			case 1:  // marquee chase
				b = qsub8(sin8(fx_time / 2 - (i % 3) * 85), 100);
				b = qadd8(b, b);
				break;
			default:  // random twinkle
				b = qsub8(nz(i * 300, fx_time / 2), 80);
				b = qadd8(b, b);
		}
		l[i] = c9[i % 5];
		l[i].nscale8(b);
	}
}

// Shimmering gold with bright glitter
static void fx_gold(CRGB *l, uint16_t n, bool first) {
	uint16_t t1 = fx_time / 16, t2 = fx_time / 9;
	for (uint16_t i = 0; i < n; i++) {
		uint8_t b = 30 + scale8(nz(i * 9 + 5000, t2), 110);
		l[i] = ColorFromPalette(pal_gold, nz(i * 20, t1), b);
	}
	glitter(l, n, 140, 8, CRGB(255, 230, 180));
}

// One steady color from the web interface. A new color fades in over 1 s.
static void fx_solid(CRGB *l, uint16_t n, bool first) {
	const uint32_t fade_ms = 1000;
	static CRGB from, to, shown;
	static uint32_t t0;
	if (first) {
		from = to = shown = g.color;
	} else if (g.color != to) {  // color changed: fade from what is shown now
		from = shown;
		to = g.color;
		t0 = millis();
	}
	uint32_t dt = millis() - t0;
	shown = dt >= fade_ms ? to : blend(from, to, dt * 255 / fade_ms);
	fill_solid(l, n, shown);
}

// Static frame with known bytes, for checking the data line with a scope.
// Output is not scaled (brightness, power cap) in this mode, see main.ino
// LED 0 sends G R B = 0xF0 0xCC 0xAA (bits 11110000 11001100 10101010),
// then dim red, green, blue, white repeating. Any flicker = corrupted bits.
static void fx_test(CRGB *l, uint16_t n, bool first) {
	static const CRGB cols[] = {
		CRGB(16, 0, 0), CRGB(0, 16, 0), CRGB(0, 0, 16), CRGB(16, 16, 16)
	};
	for (uint16_t i = 0; i < n; i++)
		l[i] = cols[i % 4];
	l[0] = CRGB(0xCC, 0xF0, 0xAA);
}

const Effect effects[] = {
	//                                shuffle calm
	{"Twinkle",        fx_twinkle,    true,  true},
	{"Rainbow",        fx_rainbow,    true,  false},
	{"Candy Cane",     fx_candy_cane, true,  false},
	{"Confetti",       fx_confetti,   true,  false},
	{"Juggle",         fx_juggle,     true,  false},
	{"Aurora",         fx_aurora,     true,  true},
	{"Frost",          fx_frost,      true,  true},
	{"Snowfall",       fx_snowfall,   true,  true},
	{"Shooting Stars", fx_meteor,     true,  false},
	{"Fireworks",      fx_fireworks,  true,  false},
	{"Candles",        fx_candles,    true,  true},
	{"Retro Bulbs",    fx_retro,      true,  false},
	{"Golden Glitter", fx_gold,       true,  true},
	{"Solid Color",    fx_solid,      false, false},
	{"Test Pattern",   fx_test,       false, false},
};
const uint8_t N_EFFECTS = sizeof(effects) / sizeof(effects[0]);
const uint8_t FX_SOLID = N_EFFECTS - 2;
const uint8_t FX_TEST = N_EFFECTS - 1;
