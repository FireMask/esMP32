#pragma once

#include <HTTPClient.h>
#include <NetworkClientSecure.h>

#include <AudioFileSource.h>

#include "StreamError.h"

// AudioFileSource over HTTPS with the core's root CA bundle (ESP8266Audio's
// AudioFileSourceHTTPStream uses a plain NetworkClient). HTTP/1.0, so the body is raw MP3
// (no chunk framing) and the server closing the connection marks end of track.
class HttpsStreamSource : public AudioFileSource {
public:
  bool open(const char* url) override;  // GET; false unless HTTP 200 (see error())
  uint32_t read(void* data, uint32_t len) override;  // waits for data; 0 = EOF or stalled
  uint32_t readNonBlock(void* data, uint32_t len) override;
  bool seek(int32_t pos, int dir) override { return false; }
  bool close() override;
  bool isOpen() override;
  uint32_t getSize() override { return 0; }  // unknown: transcoded streams have no length
  uint32_t getPos() override { return pos; }
  StreamError error() const { return err; }  // why open() failed, or Connect after a stall

private:
  NetworkClientSecure tls;
  HTTPClient http;
  uint32_t pos = 0;
  bool stalled = false;  // latched: once stalled, reads return 0 so the decoder ends
  StreamError err = StreamError::None;
};
