// Settings kept in flash (EEPROM sector)
#pragma once
#include "state.h"

// Load the saved LED setup and schedule into g. Keeps the defaults if
// nothing (valid) was saved.
void settings_load();

// Save the current LED setup (g.led). Returns false if writing failed.
bool settings_save_led();

// Save the schedule (g.sched), together with the last saved LED setup:
// an LED setup that is only being tried out is not saved by this.
bool settings_save_schedule();

bool led_setup_valid(const LedSetup &s);
bool schedule_valid(const Schedule &s);
