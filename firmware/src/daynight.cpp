// Day / night schedule: local time by NTP, office hours from g.sched
//
// The ESP8266 has no real time clock: the time comes from NTP once WiFi is
// up and then keeps running on the system clock, also when WiFi goes away.
// Until the first NTP answer the tree stays in day mode.
#include <Arduino.h>
#include <time.h>
#include "daynight.h"

void daynight_begin() {
	configTime(TIMEZONES[g.sched.tz][1], "pool.ntp.org", "time.nist.gov");
}

void daynight_set_tz() {
	setenv("TZ", TIMEZONES[g.sched.tz][1], 1);
	tzset();
}

int local_minutes(int &wday) {
	time_t now = time(nullptr);
	if (now < 1700000000)  // not synced yet
		return -1;
	struct tm t;
	localtime_r(&now, &t);
	wday = (t.tm_wday + 6) % 7;  // tm_wday: 0 = Sunday
	return t.tm_hour * 60 + t.tm_min;
}

bool night_now() {
	const Schedule &s = g.sched;
	if (!s.enabled)
		return false;
	int wday;
	int m = local_minutes(wday);
	if (m < 0)
		return false;
	bool office_day = s.days & (1 << wday);
	bool office_hours = s.day_start <= s.day_end
		? m >= s.day_start && m < s.day_end
		: m >= s.day_start || m < s.day_end;  // window across midnight
	return !(office_day && office_hours);
}
