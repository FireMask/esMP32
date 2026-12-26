#include "WifiLink.h"

#include <WiFi.h>

#include "secrets.h"

void wifiOff() {
  WiFi.mode(WIFI_OFF);
  log_i("WiFi: off");
}

bool wifiConnect(uint32_t timeoutMs) {
  if (WiFi.status() == WL_CONNECTED) return true;
  static bool eventsHooked = false;
  if (!eventsHooked) {
    // Drops and auto-reconnects happen in the background; log them so a "No WiFi" is explainable
    WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t info) {
      log_w("WiFi: disconnected (reason %u), auto-reconnecting", info.wifi_sta_disconnected.reason);
    }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t) {
      log_i("WiFi: got IP %s", WiFi.localIP().toString().c_str());
    }, ARDUINO_EVENT_WIFI_STA_GOT_IP);
    eventsHooked = true;
  }
  WiFi.mode(WIFI_STA);
  // Power save (on by default) lost 13% of pings while streaming, vs 1% with it off. Costs battery;
  // SD playback turns the radio off anyway.
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.disconnect();  // clean state on retry
  WiFi.begin(kWifiSsid, kWifiPass);
  const uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - start >= timeoutMs) {
      log_w("WiFi: no connection after %lu ms", (unsigned long)timeoutMs);
      return false;
    }
    delay(100);  // only from the boot / retry status screen, nothing else runs yet
  }
  return true;
}
