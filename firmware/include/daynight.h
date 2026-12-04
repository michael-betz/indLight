// Day / night schedule: local time by NTP, office hours from g.sched
#pragma once
#include "state.h"

void daynight_begin();   // start NTP with the time zone from g.sched
void daynight_set_tz();  // after g.sched.tz changed

// Local time: minutes after midnight, or -1 while the time is unknown
// (no NTP answer yet). wday: 0 = Monday .. 6 = Sunday.
int local_minutes(int &wday);

// Should night mode be on right now? Day mode while the time is unknown.
bool night_now();
