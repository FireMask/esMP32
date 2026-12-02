#include "WifiLink.h"

#include <WiFi.h>

#include "secrets.h"

bool wifiConnect(uint32_t timeoutMs) {
  if (WiFi.status() == WL_CONNECTED) return true;
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.disconnect();  // clean state on retry
  WiFi.begin(kWifiSsid, kWifiPass);
  const uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - start >= timeoutMs) {
      log_w("WiFi: no connection after %lu ms", (unsigned long)timeoutMs);
      return false;
    }
    delay(100);  // boot-time only, nothing else runs yet
  }
  log_i("WiFi: connected, IP %s", WiFi.localIP().toString().c_str());
  return true;
}
