#pragma once

#include <optional>

#include <AudioFileSourceBuffer.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>

#include "HttpsStreamSource.h"
#include "NavidromeClient.h"

// Owns the stream source, RAM buffer, decoder and I2S output
class AudioPlayer {
public:
  void begin();                    // I2S init on kPinI2s*, then the boot smoke test if enabled
  bool play(const char* trackId);  // stops any current track, opens the stream; false on failure
  void stop();
  void loop();                     // baseline mode: call from the main loop
  bool isRunning() const { return running; }  // false after track end or stop

private:
  void smokeTest();

  NavidromeClient client;  // stateless: only builds the stream URL
  HttpsStreamSource src;
  std::optional<AudioFileSourceBuffer> buffer;  // rebuilt per track (close() drops its buffer)
  AudioOutputI2S out;
  AudioGeneratorMP3 mp3;
  bool running = false;
};
