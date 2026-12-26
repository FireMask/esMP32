#pragma once

#include <NetworkClientSecure.h>

// NetworkClientSecure whose readBytes() waits for late data instead of failing. In core 3.3.13,
// read() returns -1 for "nothing yet" and NetworkClient::readBytes() takes that as an error, so
// ArduinoJson and HTTPClient::writeToStream() fail on any gap between packets.
class WaitingTlsClient : public NetworkClientSecure {
public:
  using NetworkClientSecure::readBytes;
  size_t readBytes(char* buffer, size_t length) override;  // short only on close or timeout
};
