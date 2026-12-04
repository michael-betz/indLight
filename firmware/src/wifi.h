// WiFi connection with a setup access point as fallback
#pragma once
#include <Arduino.h>

void wifi_begin();
void wifi_loop();

bool wifi_online();     // connected to the normal network
bool wifi_ap_active();  // the setup access point is up

// Try new credentials. They are saved only if the connection works,
// otherwise the old ones are used again.
void wifi_try(const String &ssid, const String &password);

// Status for the web interface as JSON
String wifi_status_json();
