#include "WaitingTlsClient.h"

#include <Arduino.h>

namespace {
constexpr uint32_t kTimeoutMs = 10000;  // without any data
}  // namespace

size_t WaitingTlsClient::readBytes(char* buffer, size_t length) {
  size_t got = 0;
  uint32_t lastData = millis();
  while (got < length) {
    const int n = read(reinterpret_cast<uint8_t*>(buffer) + got, length - got);
    if (n > 0) {
      got += n;
      lastData = millis();
      continue;
    }
    // connected() stays true while unread bytes remain
    if (!connected() || millis() - lastData > kTimeoutMs) break;
    delay(1);
  }
  return got;
}
