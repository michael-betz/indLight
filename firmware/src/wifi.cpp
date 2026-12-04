// WiFi connection with a setup access point as fallback
//
// 1. Connect with the saved credentials (ESP8266 SDK flash area, survives
//    reflashing the firmware).
// 2. If that fails, or nothing is saved yet (new board), open the access
//    point AP_NAME with a captive portal that leads to the WiFi page
//    (http://192.168.4.1/wifi). The animations keep running. While nobody is
//    connected to it, the normal network is retried every few minutes.
//    The setup network is only available during the first AP_WINDOW_S after
//    power-on (longer only while a phone is still connected to it).
// 3. After that the tree runs offline: radio off, just the animations. The
//    saved network is still retried every few minutes.
// 4. New credentials from the WiFi page are saved only after they worked,
//    otherwise the old ones are used again. A typo can't lock the tree out.
//
// Credentials are written to flash explicitly (save()), WiFi.persistent is
// off so that WiFi.begin() / disconnect() never touch the saved ones.
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <DNSServer.h>
#include "wifi.h"
#include "config.h"

extern "C" {
#include <user_interface.h>
}

#define TRY_MS       20000   // time for one connection attempt
#define LOST_MS      60000   // connection lost this long: open the setup network
#define RETRY_MS     180000  // retry the normal network from setup / offline mode
#define AP_LINGER_MS 60000   // keep the setup network after connecting, so the phone sees the result
#define DEFER_MS     500     // let the web server answer before switching networks
#define AP_WINDOW_MS (AP_WINDOW_S * 1000UL)

enum State { TRY_SAVED, TRY_NEW, ONLINE, SETUP, OFFLINE };

static State state;
static uint32_t t_state;       // when the state started / connection last seen
static uint32_t t_online;
static bool ap = false;
static bool new_from_setup;    // new credentials were entered in setup mode
static bool pending_new;
static uint32_t t_pending;
static bool mdns_started;
static String try_ssid, try_pw, last_error;
static DNSServer dns;

// ---------------------------------------------------------------------------

static void get_saved(String &ssid, String &pw) {
	struct station_config c;
	wifi_station_get_config_default(&c);
	char s[33] = {0}, p[65] = {0};
	memcpy(s, c.ssid, 32);
	memcpy(p, c.password, 64);
	ssid = s;
	pw = p;
}

static void save(const String &ssid, const String &pw) {
	String s, p;
	get_saved(s, p);
	if (s == ssid && p == pw)
		return;
	struct station_config c;
	memset(&c, 0, sizeof(c));
	strncpy((char *)c.ssid, ssid.c_str(), sizeof(c.ssid));
	strncpy((char *)c.password, pw.c_str(), sizeof(c.password));
	wifi_station_set_config(&c);
	Serial.printf("WiFi: saved credentials for %s\n", ssid.c_str());
}

static void connect(State st, const String &ssid, const String &pw) {
	state = st;
	t_state = millis();
	try_ssid = ssid;
	try_pw = pw;
	Serial.printf("WiFi: connecting to %s\n", ssid.c_str());
	WiFi.mode(ap ? WIFI_AP_STA : WIFI_STA);
	WiFi.begin(ssid.c_str(), pw.c_str());
}


static void start_ap() {
	if (ap)
		return;
	WiFi.mode(WIFI_AP_STA);
	WiFi.softAP(AP_NAME, AP_PASSWORD[0] ? AP_PASSWORD : nullptr);
	dns.setErrorReplyCode(DNSReplyCode::NoError);
	dns.start(53, "*", WiFi.softAPIP());  // every name points to us: captive portal
	ap = true;
	Serial.printf("WiFi: setup network '%s' is open, go to http://%s/wifi\n",
		AP_NAME, WiFi.softAPIP().toString().c_str());
}

static void stop_ap() {
	if (!ap)
		return;
	dns.stop();
	WiFi.softAPdisconnect(true);
	WiFi.mode(WIFI_STA);
	ap = false;
	Serial.println("WiFi: setup network closed");
}

static void go_offline() {
	stop_ap();
	WiFi.disconnect(false, false);  // keep the saved credentials
	WiFi.mode(WIFI_OFF);
	state = OFFLINE;
	t_state = millis();
	Serial.println("WiFi: offline, retrying now and then");
}

// Connecting failed: open the setup network if still allowed, else go offline
static void enter_setup(const String &err) {
	last_error = err;
	Serial.printf("WiFi: %s\n", err.c_str());
	if (!ap && millis() > AP_WINDOW_MS) {
		go_offline();
		return;
	}
	WiFi.disconnect(false, false);  // stop trying, keep the saved credentials
	start_ap();
	state = SETUP;
	t_state = millis();
}

static void connect_saved() {
	String s, p;
	get_saved(s, p);
	if (s.length())
		connect(TRY_SAVED, s, p);
	else
		enter_setup("No WiFi network configured yet");
}

static void on_online() {
	state = ONLINE;
	t_state = t_online = millis();
	last_error = "";
	Serial.printf("Connected to %s! IP: %s\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
	if (!mdns_started) {
		MDNS.begin(HOSTNAME);
		MDNS.addService("http", "tcp", 80);
		mdns_started = true;
	}
}

// ---------------------------------------------------------------------------

void wifi_begin() {
	WiFi.persistent(false);
	WiFi.setSleepMode(WIFI_NONE_SLEEP);  // mains powered: no modem sleep, the web pages answer faster
	WiFi.setAutoReconnect(true);
	WiFi.hostname(HOSTNAME);
	connect_saved();
}

void wifi_loop() {
	uint32_t now = millis();
	bool conn = WiFi.status() == WL_CONNECTED;

	if (ap)
		dns.processNextRequest();
	if (mdns_started)
		MDNS.update();

	if (pending_new && now - t_pending > DEFER_MS) {
		pending_new = false;
		new_from_setup = ap;
		connect(TRY_NEW, try_ssid, try_pw);
		return;
	}

	switch (state) {
	case TRY_SAVED:
	case TRY_NEW:
		if (conn) {
			if (state == TRY_NEW)
				save(try_ssid, try_pw);
			on_online();
		} else if (now - t_state > TRY_MS) {
			String err = "Could not connect to " + try_ssid;
			if (state == TRY_NEW) {
				err += ". Wrong password?";
				if (new_from_setup) {
					enter_setup(err);
				} else {
					last_error = err;
					Serial.printf("WiFi: %s, back to the old network\n", err.c_str());
					connect_saved();
				}
			} else {
				enter_setup(err);
			}
		}
		break;

	case ONLINE:
		if (conn) {
			t_state = now;
			if (ap && now - t_online > AP_LINGER_MS)
				stop_ap();
		} else if (now - t_state > LOST_MS) {
			enter_setup("Lost the connection to " + WiFi.SSID());
		}
		break;

	case SETUP:
		if (WiFi.softAPgetStationNum() > 0)
			t_state = now;  // someone is connected to the setup network, don't disturb
		else if (now > AP_WINDOW_MS)
			go_offline();
		else if (now - t_state > RETRY_MS)
			connect_saved();
		break;

	case OFFLINE:
		if (now - t_state > RETRY_MS)
			connect_saved();
		break;
	}
}

bool wifi_online() {
	return state == ONLINE && WiFi.status() == WL_CONNECTED;
}

bool wifi_ap_active() {
	return ap;
}

void wifi_try(const String &ssid, const String &password) {
	try_ssid = ssid;
	try_pw = password;
	pending_new = true;
	t_pending = millis();
	last_error = "";
}

static String json_str(const String &s) {
	String r = "\"";
	for (char c : s) {
		if (c == '"' || c == '\\') {
			r += '\\';
			r += c;
		} else if ((uint8_t)c < 0x20) {
			char b[8];
			snprintf(b, sizeof(b), "\\u%04x", c);
			r += b;
		} else {
			r += c;
		}
	}
	return r + "\"";
}

String wifi_status_json() {
	const char *st;
	if (pending_new || state <= TRY_NEW)
		st = "trying";
	else if (state == ONLINE)
		st = "online";
	else if (state == OFFLINE)
		st = "offline";
	else
		st = "setup";
	String s = "{\"state\":\"";
	s += st;
	s += "\",\"ssid\":" + json_str(state == ONLINE ? WiFi.SSID() : try_ssid);
	s += ",\"ip\":\"" + (state == ONLINE ? WiFi.localIP().toString() : String("")) + "\"";
	s += ",\"hostname\":\"" HOSTNAME "\"";
	s += ",\"ap\":" + String(ap ? "true" : "false");
	s += ",\"ap_name\":" + json_str(AP_NAME);
	s += ",\"ap_ip\":\"" + WiFi.softAPIP().toString() + "\"";
	s += ",\"error\":" + json_str(last_error) + "}";
	return s;
}
