#include "HttpsStreamSource.h"

#include <Arduino.h>
#include <WiFi.h>

namespace {
constexpr uint32_t kTimeoutMs = 10000;  // connect and first byte
constexpr uint32_t kStallMs = 5000;     // no data this long mid-stream = give up
}  // namespace

bool HttpsStreamSource::open(const char* url) {
  pos = 0;
  stalled = false;
  err = StreamError::None;
  tls.useBuiltinCACertBundle();  // same real validation as NavidromeClient
  http.useHTTP10(true);
  http.setConnectTimeout(kTimeoutMs);
  http.setTimeout(kTimeoutMs);
  if (!http.begin(tls, url)) {
    err = StreamError::Connect;
    return false;
  }
  const char* keys[] = {"Content-Type"};
  http.collectHeaders(keys, 1);
  const int status = http.GET();
  if (status != 200) {
    char tlsMsg[64] = "";
    const int tlsErr = status < 0 ? tls.lastError(tlsMsg, sizeof(tlsMsg)) : 0;
    err = status > 0 ? StreamError::Http : tlsErr ? StreamError::Tls : StreamError::Connect;
    log_w("stream: HTTP %d (%s) %s", status, status < 0 ? http.errorToString(status).c_str() : "",
          tlsMsg);
    http.end();
    return false;
  }
  const String type = http.header("Content-Type");  // raw (non-MP3) stream = transcoding off
  if (type.length() && type != "audio/mpeg") log_w("stream: Content-Type %s", type.c_str());
  return true;
}

uint32_t HttpsStreamSource::read(void* data, uint32_t len) {
  // The decoder treats 0 as end of track, so wait for data while the connection lives.
  // A stall is latched: the decoder retries reads inside one loop() call, and blocking
  // kStallMs on every retry would freeze the main loop for good.
  if (stalled) return 0;
  const uint32_t start = millis();
  while (http.connected() && !http.getStreamPtr()->available()) {
    if (millis() - start > kStallMs) {
      log_w("stream: stalled %lu ms at byte %lu, WiFi status %d, RSSI %d dBm", kStallMs, pos,
            WiFi.status(), WiFi.RSSI());
      stalled = true;
      err = StreamError::Connect;
      return 0;
    }
    yield();
  }
  return readNonBlock(data, len);
}

uint32_t HttpsStreamSource::readNonBlock(void* data, uint32_t len) {
  if (stalled) return 0;
  if (!http.connected()) return 0;  // getStreamPtr() warns on every call once closed
  NetworkClient* stream = http.getStreamPtr();
  if (!stream) return 0;
  const int avail = stream->available();
  if (avail <= 0) return 0;
  const int n = stream->read(static_cast<uint8_t*>(data), min<uint32_t>(len, avail));
  if (n <= 0) return 0;
  pos += n;
  return n;
}

bool HttpsStreamSource::close() {
  http.end();
  return true;
}

bool HttpsStreamSource::isOpen() {
  return http.connected();  // true while connected or unread bytes remain
}
