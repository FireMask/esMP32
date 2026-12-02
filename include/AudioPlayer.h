#pragma once

#include <optional>

#include <AudioFileSourceBuffer.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>

#include "HttpsStreamSource.h"
#include "NavidromeClient.h"

// I2S output that counts samples accepted into DMA, so position follows real audio
// (freezes on underrun). Tiny helper used only by AudioPlayer.
class CountingI2S : public AudioOutputI2S {
public:
  bool ConsumeSample(int16_t sample[2]) override {
    if (!AudioOutputI2S::ConsumeSample(sample)) return false;
    if (counting) samples++;
    return true;
  }
  bool SetRate(int hz) override {
    rate = hz;
    return AudioOutputI2S::SetRate(hz);
  }
  uint64_t samples = 0;
  bool counting = true;  // false while feeding pause silence
  int rate = 44100;
};

// Owns the stream source, RAM buffer, decoder and I2S output
class AudioPlayer {
public:
  void begin();                    // I2S init on kPinI2s*, then the boot smoke test if enabled
  bool play(const char* trackId);  // stops any current track, opens the stream; false on failure
  void stop();
  void setPaused(bool paused);     // decoder idles, I2S gets silence; connection stays open
  void loop();                     // baseline mode: call from the main loop
  bool isRunning() const { return running; }  // false after track end or stop
  uint32_t positionMs() const { return out.samples * 1000 / out.rate; }  // kept after stop

private:
  void smokeTest();

  NavidromeClient client;  // stateless: only builds the stream URL
  HttpsStreamSource src;
  std::optional<AudioFileSourceBuffer> buffer;  // rebuilt per track (close() drops its buffer)
  CountingI2S out;
  AudioGeneratorMP3 mp3;
  bool running = false;
  bool paused = false;
};
