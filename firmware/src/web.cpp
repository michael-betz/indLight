// Web interface: http://tree.local or http://tree/
//
// GET /            the control page (src/web_page.h)
// GET /api/state   JSON with settings and status
// GET /api/set     change settings, returns the new state as JSON
//
// Short URLs for curl, they answer with one line of plain text:
//   curl tree.local/help
//   curl tree.local/mode/aurora      (name, part of a name or number)
//   curl tree.local/color/gold       (name or hex like ff8800)
//   curl tree.local/brightness/50%   (0 .. 255 or percent)
//   curl tree.local/off
//
// Every setting works in both forms: /<key>/<value> or /api/set?<key>=<value>
//
// GET /daynight       day & night mode settings page (uses /api/state and /api/set)
//
// LED strip setup (timing, color order, number of LEDs), see /led:
// GET  /led              setup page
// GET  /api/led          current setup
// GET  /api/led/set      div=8..128 (slot = div * 6.25 ns)  slots=2..16  t0h=..  t1h=..
//                        order=GRB|RGB|..  n_leds=1..N_LEDS   applied right away, not saved
// GET  /api/led/save     save the current setup (survives reboots)
// GET  /api/led/defaults back to the compiled-in defaults (not saved)
//
// WiFi (see src/wifi.cpp):
// GET  /wifi             WiFi settings page, also the captive portal of the setup network
// GET  /api/wifi         connection status
// GET  /api/wifi/scan    networks in range (starts a scan, poll until "scanning" is false)
// POST /api/wifi/save    ssid=..&password=..  try new credentials, saved only if they work
#include <ESP8266WebServer.h>
#include <ESP8266WiFi.h>
#include "web.h"
#include "wifi.h"
#include "settings.h"
#include "daynight.h"
#include "effects.h"
#include "web_page.h"

static ESP8266WebServer server(80);

static const struct {
	const char *name;
	uint32_t rgb;
} COLORS[] = {
	{"red", 0xFF0000},    {"green", 0x00FF00},   {"blue", 0x0000FF},
	{"white", 0xFFFFFF},  {"warmwhite", 0xFF9A40}, {"gold", 0xFFA000},
	{"orange", 0xFF4000}, {"yellow", 0xFFD000},  {"lime", 0x80FF00},
	{"cyan", 0x00FFFF},   {"teal", 0x00A080},    {"ice", 0x60A0FF},
	{"purple", 0x8000FF}, {"magenta", 0xFF00FF}, {"pink", 0xFF2060},
};

static const char HELP[] PROGMEM =
	"Christmas tree, control it with curl:\n"
	"\n"
	"  curl " HOSTNAME ".local/status              current settings\n"
	"  curl " HOSTNAME ".local/modes               list of animations\n"
	"  curl " HOSTNAME ".local/mode/aurora         pick an animation (name, part of it, or number)\n"
	"  curl " HOSTNAME ".local/next                random other animation\n"
	"  curl " HOSTNAME ".local/color/gold          solid color: name or hex (ff8800)\n"
	"  curl " HOSTNAME ".local/colors              list of color names\n"
	"  curl " HOSTNAME ".local/on                  lights on\n"
	"  curl " HOSTNAME ".local/off                 lights off\n"
	"  curl " HOSTNAME ".local/brightness/50%      0 .. 255 or percent, until the next day / night switch\n"
	"  curl " HOSTNAME ".local/brightness/auto     back to the day / night brightness\n"
	"  curl " HOSTNAME ".local/speed/0.5x          10 .. 400 [%] or factor\n"
	"  curl " HOSTNAME ".local/shuffle/off         change animation automatically: on / off\n"
	"  curl " HOSTNAME ".local/interval/5m         time per animation: seconds or minutes\n"
	"\n"
	"Day & night mode (dim and calm outside office hours), also at " HOSTNAME ".local/daynight:\n"
	"  curl " HOSTNAME ".local/daynight/on         on / off (off: always day)\n"
	"  curl " HOSTNAME ".local/daybrightness/80%   day brightness\n"
	"  curl " HOSTNAME ".local/daystart/8:00       office hours start\n"
	"  curl " HOSTNAME ".local/dayend/18:00        office hours end\n"
	"  curl " HOSTNAME ".local/days/12345          office days, 1 = Monday .. 7 = Sunday\n"
	"  curl " HOSTNAME ".local/nightbrightness/10% night brightness\n"
	"  curl " HOSTNAME ".local/nightspeed/50%      night speed, relative to the day speed\n"
	"  curl " HOSTNAME ".local/timezone/pacific    see the web page for the list\n"
	"\n"
	"Several at once: curl '" HOSTNAME ".local/api/set?mode=candles&brightness=40%'\n"
	"\n"
	"New WiFi: curl -d ssid=MyNetwork -d password=secret " HOSTNAME ".local/api/wifi/save\n";

// Send a page from flash: in chunks through a RAM buffer, written with
// WiFiClient::write(), which waits for the TCP acknowledgements properly.
// server.send_P() streamed with a 1 s timeout (pages cut short on a lost
// packet), and its send loop could spin without letting WiFi run: pages
// stalled after two TCP packets while the tree didn't even answer pings.
static inline uint32_t intr_level() {
	uint32_t ps;
	__asm__ __volatile__("rsr %0, ps" : "=a"(ps));
	return ps & 0xf;
}

static void send_page(const char *type, PGM_P content) {
	if (intr_level())  // should never happen: interrupts disabled here
		Serial.printf("send_page: interrupt level %u\n", (unsigned)intr_level());
	const size_t len = strlen_P(content);
	server.setContentLength(len);
	server.send(200, type, "");  // headers only
	WiFiClient client = server.client();
	char buf[512];
	for (size_t i = 0; i < len; i += sizeof(buf)) {
		size_t n = min(sizeof(buf), len - i);
		memcpy_P(buf, content + i, n);
		if (client.write((const uint8_t *)buf, n) != n) {
			Serial.printf("send_page: client gone after %u of %u bytes\n", (unsigned)i, (unsigned)len);
			break;
		}
		yield();
	}
}

// ---------------------------------------------------------------------------
//  Parsing
// ---------------------------------------------------------------------------

// lower case, letters and digits only: "Candy-Cane" -> "candycane"
static String normalize(const String &s) {
	String r;
	for (char c : s)
		if (isalnum(c))
			r += (char)tolower(c);
	return r;
}

static bool is_number(const String &s) {
	if (!s.length())
		return false;
	for (char c : s)
		if (!isdigit(c))
			return false;
	return true;
}

// Animation by number or name. Exact name first, then names starting with q,
// then names containing q. Returns -1 if nothing matches.
static int find_mode(const String &val) {
	if (is_number(val)) {
		int m = val.toInt();
		return m < N_EFFECTS ? m : -1;
	}
	String q = normalize(val);
	if (!q.length())
		return -1;
	for (uint8_t pass = 0; pass < 3; pass++) {
		for (uint8_t i = 0; i < N_EFFECTS; i++) {
			String nm = normalize(effects[i].name);
			if ((pass == 0 && nm == q) ||
			    (pass == 1 && nm.startsWith(q)) ||
			    (pass == 2 && nm.indexOf(q) >= 0))
				return i;
		}
	}
	return -1;
}

static bool parse_color(const String &val, CRGB &c) {
	String s = val;
	s.trim();
	if (s.startsWith("#"))
		s.remove(0, 1);
	bool hex = s.length() == 6;
	for (char ch : s)
		hex &= isxdigit(ch) != 0;
	if (hex) {
		uint32_t v = strtoul(s.c_str(), NULL, 16);
		c = CRGB(v >> 16, v >> 8, v);
		return true;
	}
	String q = normalize(s);
	for (auto &col : COLORS) {
		if (q == col.name) {
			c = CRGB(col.rgb >> 16, col.rgb >> 8, col.rgb);
			return true;
		}
	}
	return false;
}

static int parse_bool(const String &val) {
	String q = normalize(val);
	if (q == "1" || q == "on" || q == "true" || q == "yes")
		return 1;
	if (q == "0" || q == "off" || q == "false" || q == "no")
		return 0;
	return -1;
}

// 0 .. 255, or a percentage like 50%. -1 if invalid.
static int parse_level(const String &val) {
	if (!val.length() || !isdigit(val[0]))
		return -1;
	float v = val.toFloat();
	if (val.endsWith("%"))
		v = v * 255 / 100;
	return constrain((int)(v + 0.5f), 0, 255);
}

// 10 .. 400 [%], or a factor like 0.5x (numbers below 10 are factors). -1 if invalid.
static int parse_speed(const String &val) {
	if (!val.length() || !(isdigit(val[0]) || val[0] == '.'))
		return -1;
	float v = val.toFloat();
	if (val.endsWith("x") || (v < 10 && !val.endsWith("%")))
		v *= 100;
	return constrain((int)(v + 0.5f), 10, 400);
}

// "8:30", "08:30" or "8" -> minutes after midnight. -1 if invalid.
static int parse_time(const String &val) {
	int colon = val.indexOf(':');
	String h = colon < 0 ? val : val.substring(0, colon);
	String m = colon < 0 ? "0" : val.substring(colon + 1);
	if (!is_number(h) || !is_number(m))
		return -1;
	int hh = h.toInt(), mm = m.toInt();
	if (hh > 23 || mm > 59)
		return -1;
	return hh * 60 + mm;
}

// "12345" (1 = Monday), "weekdays", "all" -> bit mask. -1 if invalid.
static int parse_days(const String &val) {
	String q = normalize(val);
	if (q == "weekdays" || q == "monfri")
		return 0x1F;
	if (q == "all" || q == "everyday")
		return 0x7F;
	if (q == "none")
		return 0;
	int mask = 0;
	for (char c : q) {
		if (c < '1' || c > '7')
			return -1;
		mask |= 1 << (c - '1');
	}
	return mask;
}

// Apply one setting. Returns an empty string on success, else the error.
static String apply(const String &key, const String &val) {
	String k = normalize(key);
	Schedule &s = g.sched;
	if (k == "power") {
		int b = parse_bool(val);
		if (b < 0) return "power: use on or off";
		g.power = b;
	} else if (k == "shuffle") {
		int b = parse_bool(val);
		if (b < 0) return "shuffle: use on or off";
		g.shuffle = b;
		g.mode_start = millis();  // restart the countdown
	} else if (k == "interval") {
		float v = val.toFloat();
		if (val.endsWith("m") || val.endsWith("min"))
			v *= 60;
		if (v <= 0) return "interval: seconds (e.g. 180) or minutes (e.g. 3m)";
		g.interval = constrain((int)v, 10, 3600);
	} else if (k == "brightness") {
		// With day & night on, a temporary override until the next switch.
		// Without, there is nothing to return to: it's the (saved) day brightness.
		if (normalize(val) == "auto") {
			g.bright_override = -1;
			return "";
		}
		int v = parse_level(val);
		if (v < 0) return "brightness: 0 .. 255, percent (e.g. 50%) or auto";
		if (s.enabled) {
			g.bright_override = v;
		} else {
			s.day_brightness = v;
			g.bright_override = -1;
			g.sched_changed = true;
		}
	} else if (k == "speed") {
		int v = parse_speed(val);
		if (v < 0) return "speed: 10 .. 400 [%] or a factor (e.g. 0.5x)";
		g.speed = v;
	} else if (k == "daynight") {
		int b = parse_bool(val);
		if (b < 0) return "daynight: on or off";
		s.enabled = b;
		g.bright_override = -1;
		g.sched_changed = true;
	} else if (k == "daybrightness") {
		int v = parse_level(val);
		if (v < 0) return "day_brightness: 0 .. 255 or percent (e.g. 80%)";
		s.day_brightness = v;
		if (!g.night)
			g.bright_override = -1;  // show the change right away
		g.sched_changed = true;
	} else if (k == "daystart" || k == "dayend") {
		int m = parse_time(val);
		if (m < 0) return key + ": a time like 8:00 or 18:30";
		(k == "daystart" ? s.day_start : s.day_end) = m;
		g.sched_changed = true;
	} else if (k == "days") {
		int d = parse_days(val);
		if (d < 0) return "days: digits 1 (Monday) .. 7 (Sunday), e.g. 12345, or weekdays / all";
		s.days = d;
		g.sched_changed = true;
	} else if (k == "nightbrightness") {
		int v = parse_level(val);
		if (v < 0) return "night_brightness: 0 .. 255 or percent (e.g. 10%)";
		s.night_brightness = v;
		if (g.night)
			g.bright_override = -1;  // show the change right away
		g.sched_changed = true;
	} else if (k == "nightspeed") {
		int v = parse_speed(val);
		if (v < 0) return "night_speed: 10 .. 400 [%] of the day speed, or a factor (e.g. 0.5x)";
		s.night_speed = v;
		g.sched_changed = true;
	} else if (k == "timezone" || k == "tz") {
		int tz = -1;
		if (is_number(val)) {
			tz = val.toInt();
		} else {
			String q = normalize(val);
			for (int i = 0; i < N_TIMEZONES && tz < 0; i++)
				if (q.length() && normalize(TIMEZONES[i][0]).indexOf(q) >= 0)
					tz = i;
		}
		if (tz < 0 || tz >= N_TIMEZONES) return "timezone: unknown '" + val + "', e.g. pacific, eastern, utc, europe";
		s.tz = tz;
		g.sched_changed = true;
	} else if (k == "color" || k == "colour") {
		if (!parse_color(val, g.color)) return "color: unknown '" + val + "', try a hex value like ff8800 or /colors";
		g.req_mode = FX_SOLID;
	} else if (k == "mode") {
		int m = find_mode(val);
		if (m < 0) return "mode: unknown '" + val + "', see /modes";
		g.req_mode = m;
	} else if (k == "next") {
		g.req_next = true;
	} else {
		return "unknown setting '" + key + "', see /help";
	}
	return "";
}

// ---------------------------------------------------------------------------
//  Responses
// ---------------------------------------------------------------------------

static void send_state() {
	String s;
	s.reserve(700);
	s += "{\"modes\":[";
	for (uint8_t i = 0; i < N_EFFECTS; i++) {
		if (i) s += ',';
		s += '"';
		s += effects[i].name;
		s += '"';
	}
	char buf[420];
	uint32_t elapsed = (millis() - g.mode_start) / 1000;
	snprintf(buf, sizeof(buf),
		"],\"mode\":%d,\"power\":%d,\"shuffle\":%d,\"interval\":%u,"
		"\"brightness\":%u,\"speed\":%u,\"color\":\"%02x%02x%02x\","
		"\"elapsed\":%u,\"n_leds\":%u,\"max_lit\":%u,\"fps\":%u,"
		"\"rssi\":%d,\"uptime\":%u,\"ip\":\"%s\",\"heap\":%u",
		g.req_mode >= 0 ? g.req_mode : g.mode, g.power, g.shuffle, g.interval,
		g.bright_override >= 0 ? g.bright_override : g.night ? g.sched.night_brightness : g.sched.day_brightness,
		g.speed, g.color.r, g.color.g, g.color.b,
		(unsigned)elapsed, g.led.n_leds, MAX_LIT_LEDS, g.fps,
		WiFi.RSSI(), (unsigned)(millis() / 1000), WiFi.localIP().toString().c_str(),
		ESP.getFreeHeap()
	);
	s += buf;

	// day / night
	const Schedule &d = g.sched;
	int wday;
	int now = local_minutes(wday);
	char clock[16] = "";
	if (now >= 0)
		snprintf(clock, sizeof(clock), "%02d:%02d", now / 60, now % 60);
	snprintf(buf, sizeof(buf),
		",\"night\":%d,\"daynight\":%d,\"override\":%d,\"day_start\":\"%02d:%02d\",\"day_end\":\"%02d:%02d\","
		"\"days\":%u,\"day_brightness\":%u,\"night_brightness\":%u,\"night_speed\":%u,\"tz\":%u,"
		"\"time\":\"%s\",\"wday\":%d,\"tzs\":[",
		g.night, d.enabled, g.bright_override >= 0, d.day_start / 60, d.day_start % 60, d.day_end / 60, d.day_end % 60,
		d.days, d.day_brightness, d.night_brightness, d.night_speed, d.tz, clock, now >= 0 ? wday : -1
	);
	s += buf;
	for (uint8_t i = 0; i < N_TIMEZONES; i++)
		s += String(i ? ",\"" : "\"") + TIMEZONES[i][0] + "\"";
	s += "]}";
	server.sendHeader("Cache-Control", "no-store");
	server.send(200, "application/json", s);
}

static void send_text(int code, const String &s) {
	server.sendHeader("Cache-Control", "no-store");
	server.send(code, "text/plain; charset=utf-8", s);
}

// One line summary for curl
static void send_status() {
	char buf[200];
	int m = g.req_mode >= 0 ? g.req_mode : g.mode;
	const char *name = g.req_next ? "(surprise)" : effects[m].name;
	if (m == FX_SOLID && !g.req_next)
		snprintf(buf, sizeof(buf), "%s #%02x%02x%02x", name, g.color.r, g.color.g, g.color.b);
	else
		snprintf(buf, sizeof(buf), "%s", name);
	String s = String(g.power ? "on" : "off") + " | " + buf;
	int bright = g.bright_override >= 0 ? g.bright_override
		: g.night ? g.sched.night_brightness : g.sched.day_brightness;
	snprintf(buf, sizeof(buf), " | brightness %d%% | speed %d.%dx | shuffle ",
		(bright * 100 + 127) / 255, g.speed / 100, g.speed % 100 / 10);
	s += buf;
	if (g.shuffle)
		s += "every " + String(g.interval) + " s";
	else
		s += "off";
	if (!g.sched.enabled)
		s += " | day & night off";
	else
		s += g.night ? " | night" : " | day";
	send_text(200, s + "\n");
}

static void handle_set() {
	String err;
	for (int i = 0; i < server.args() && !err.length(); i++)
		if (server.argName(i) != "plain")  // body of a POST request
			err = apply(server.argName(i), server.arg(i));
	if (err.length()) {
		err.replace("\"", "'");
		server.send(400, "application/json", "{\"error\":\"" + err + "\"}");
		return;
	}
	send_state();
}

// Undo %XX escapes in a URL path segment
static String url_decode(const String &s) {
	String r;
	for (unsigned i = 0; i < s.length(); i++) {
		if (s[i] == '%' && i + 2 < s.length() && isxdigit(s[i + 1]) && isxdigit(s[i + 2])) {
			char h[3] = {s[i + 1], s[i + 2], 0};
			r += (char)strtol(h, NULL, 16);
			i += 2;
		} else {
			r += s[i] == '+' ? ' ' : s[i];
		}
	}
	return r;
}

// ---------------------------------------------------------------------------
//  WiFi
// ---------------------------------------------------------------------------

// On the setup network, send every foreign host name (phones probing for
// internet access) to the WiFi page: that makes the captive portal pop up.
static bool captive_redirect() {
	if (!wifi_ap_active() || server.client().localIP() != WiFi.softAPIP())
		return false;
	String ap_ip = WiFi.softAPIP().toString();
	if (server.hostHeader() == ap_ip)
		return false;
	server.sendHeader("Location", "http://" + ap_ip + "/wifi");
	server.send(302, "text/plain", "");
	return true;
}

static String json_escape(const String &s) {
	String r;
	for (char c : s) {
		if (c == '"' || c == '\\')
			r += '\\';
		if ((uint8_t)c >= 0x20)
			r += c;
	}
	return r;
}

static void handle_wifi_scan() {
	int n = WiFi.scanComplete();
	if (n == WIFI_SCAN_FAILED) {
		WiFi.scanNetworks(true);  // async
		n = WIFI_SCAN_RUNNING;
	}
	if (n == WIFI_SCAN_RUNNING) {
		server.send(200, "application/json", "{\"scanning\":true}");
		return;
	}
	// strongest entry per network name, strongest first
	String s = "{\"scanning\":false,\"networks\":[";
	bool used[n];
	memset(used, 0, sizeof(used));
	bool first = true;
	for (;;) {
		int best = -1;
		for (int i = 0; i < n; i++)
			if (!used[i] && WiFi.SSID(i).length() && (best < 0 || WiFi.RSSI(i) > WiFi.RSSI(best)))
				best = i;
		if (best < 0)
			break;
		String name = WiFi.SSID(best);
		for (int i = 0; i < n; i++)
			if (WiFi.SSID(i) == name)
				used[i] = true;
		if (!first)
			s += ',';
		first = false;
		s += "{\"ssid\":\"" + json_escape(name) + "\",\"rssi\":" + String(WiFi.RSSI(best)) +
			",\"secure\":" + (WiFi.encryptionType(best) == ENC_TYPE_NONE ? "false" : "true") + "}";
	}
	s += "]}";
	WiFi.scanDelete();  // the next request starts a fresh scan
	server.sendHeader("Cache-Control", "no-store");
	server.send(200, "application/json", s);
}

static void handle_wifi_save() {
	String ssid = server.arg("ssid"), pw = server.arg("password");
	if (!ssid.length() || ssid.length() > 32) {
		server.send(400, "application/json", "{\"error\":\"The network name must have 1 to 32 characters\"}");
		return;
	}
	if (pw.length() && (pw.length() < 8 || pw.length() > 63)) {
		server.send(400, "application/json", "{\"error\":\"WiFi passwords have 8 to 63 characters (or none)\"}");
		return;
	}
	wifi_try(ssid, pw);
	server.send(200, "application/json", wifi_status_json());
}

// ---------------------------------------------------------------------------
//  LED strip setup
// ---------------------------------------------------------------------------

static void send_led() {
	const WsTiming &t = g.led.timing;
	String s = "{\"div\":" + String(t.div) + ",\"slots\":" + String(t.slots) +
		",\"t0h\":" + String(t.t0h) + ",\"t1h\":" + String(t.t1h) +
		",\"order\":\"" + COLOR_ORDERS[g.led.order] + "\",\"n_leds\":" + String(g.led.n_leds) +
		",\"max_leds\":" + String(N_LEDS) + ",\"orders\":[";
	for (uint8_t i = 0; i < N_COLOR_ORDERS; i++)
		s += String(i ? ",\"" : "\"") + COLOR_ORDERS[i] + "\"";
	s += "]}";
	server.sendHeader("Cache-Control", "no-store");
	server.send(200, "application/json", s);
}

static void send_error(const String &err) {
	server.send(400, "application/json", "{\"error\":\"" + err + "\"}");
}

static void handle_led_set() {
	LedSetup s = g.led;
	if (server.hasArg("div"))
		s.timing.div = constrain(server.arg("div").toInt(), 0, 255);
	if (server.hasArg("slots"))
		s.timing.slots = constrain(server.arg("slots").toInt(), 0, 255);
	if (server.hasArg("t0h"))
		s.timing.t0h = constrain(server.arg("t0h").toInt(), 0, 255);
	if (server.hasArg("t1h"))
		s.timing.t1h = constrain(server.arg("t1h").toInt(), 0, 255);
	if (server.hasArg("n_leds"))
		s.n_leds = constrain(server.arg("n_leds").toInt(), 0, 65535);
	if (server.hasArg("order")) {
		String o = server.arg("order");
		o.toUpperCase();
		uint8_t i;
		for (i = 0; i < N_COLOR_ORDERS && o != COLOR_ORDERS[i]; i++);
		if (i == N_COLOR_ORDERS)
			return send_error("order: one of RGB, RBG, GRB, GBR, BRG, BGR");
		s.order = i;
	}
	if (!ws_timing_valid(s.timing))
		return send_error("timing: need 1 <= t0h < t1h < slots <= 16, and a divider 8 .. 128 "
			"that is a product of two numbers 2 .. 63");
	if (s.n_leds < 1 || s.n_leds > N_LEDS)
		return send_error("n_leds: 1 .. " + String(N_LEDS));
	g.led = s;
	g.led_changed = true;
	send_led();
}

// Short URLs: /on, /off, /next, /status, /modes, /colors, /help, /<key>/<value>
static void handle_short() {
	if (captive_redirect())
		return;
	String path = server.uri();
	if (path.startsWith("/"))
		path.remove(0, 1);
	if (path.endsWith("/"))
		path.remove(path.length() - 1);

	int slash = path.indexOf('/');
	String key = url_decode(slash < 0 ? path : path.substring(0, slash));
	String val = slash < 0 ? "" : url_decode(path.substring(slash + 1));
	String k = normalize(key);

	if (slash < 0) {
		if (k == "help") {
			send_page("text/plain; charset=utf-8", HELP);
			return;
		}
		if (k == "modes") {
			String s;
			for (uint8_t i = 0; i < N_EFFECTS; i++)
				s += String(i) + "  " + effects[i].name + "\n";
			send_text(200, s);
			return;
		}
		if (k == "colors" || k == "colours") {
			String s;
			for (auto &c : COLORS)
				s += String(c.name) + "\n";
			send_text(200, s + "or any hex value like ff8800\n");
			return;
		}
		if (k == "status") {
			send_status();
			return;
		}
		if (k == "on" || k == "off") {
			key = "power";
			val = k;
		} else if (k != "next") {
			send_text(404, "Ho ho no. Not found. Try: curl " HOSTNAME ".local/help\n");
			return;
		}
	}

	String err = apply(key, val);
	if (err.length()) {
		send_text(400, "error: " + err + "\n");
		return;
	}
	send_status();
}

void web_begin() {
	server.on("/", HTTP_GET, []() {
		if (captive_redirect())
			return;
		// curl gets the help text, browsers the page
		if (server.header("User-Agent").startsWith("curl/"))
			send_page("text/plain; charset=utf-8", HELP);
		else
			send_page("text/html; charset=utf-8", WEB_PAGE);
	});
	server.on("/api/state", HTTP_GET, send_state);
	server.on("/api/set", handle_set);
	server.on("/wifi", HTTP_GET, []() {
		send_page("text/html; charset=utf-8", WIFI_PAGE);
	});
	server.on("/api/wifi", HTTP_GET, []() {
		server.sendHeader("Cache-Control", "no-store");
		server.send(200, "application/json", wifi_status_json());
	});
	server.on("/api/wifi/scan", HTTP_GET, handle_wifi_scan);
	server.on("/daynight", HTTP_GET, []() {
		send_page("text/html; charset=utf-8", DAYNIGHT_PAGE);
	});
	server.on("/led", HTTP_GET, []() {
		send_page("text/html; charset=utf-8", LED_PAGE);
	});
	server.on("/api/led", HTTP_GET, send_led);
	server.on("/api/led/set", handle_led_set);
	server.on("/api/led/save", []() {
		if (!settings_save_led())
			return send_error("could not write the flash");
		send_led();
	});
	server.on("/api/led/defaults", []() {
		g.led = LED_SETUP_DEFAULT;
		g.led_changed = true;
		send_led();
	});
	server.on("/api/wifi/save", HTTP_POST, handle_wifi_save);
	server.onNotFound(handle_short);
	server.collectHeaders("User-Agent");
	server.begin();
}

void web_loop() {
	server.handleClient();
}
