#pragma once

#include <optional>

#include <AudioFileSourceBuffer.h>
#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>

#include "HttpsStreamSource.h"
#include "NavidromeClient.h"
#include "StorageLimits.h"
#include "StreamError.h"
#include "StreamStats.h"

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
  // Stops any current track, opens the stream; false on failure (see error()). durationSec
  // tells a dropped connection (server closes early) from a normal end of track.
  bool play(const char* trackId, uint16_t durationSec);
  void stop();
  // Decoder idles, I2S gets silence; connection stays open. Resuming after the server
  // dropped it restarts the track from 0:00 (blocks like play()).
  void setPaused(bool paused);
  void loop();                     // baseline mode: call from the main loop
  bool isRunning() const { return running; }  // false after track end, error or stop
  StreamError error() const { return err; }    // None after a normal end
  const StreamStats& stats() const { return st; }
  uint32_t positionMs() const { return out.samples * 1000 / out.rate; }  // kept after stop

private:
  void smokeTest();
  void fail(StreamError e);  // log, count, stop

  NavidromeClient client;  // stateless: only builds the stream URL
  HttpsStreamSource src;
  std::optional<AudioFileSourceBuffer> buffer;  // rebuilt per track (close() drops its buffer)
  CountingI2S out;
  AudioGeneratorMP3 mp3;
  bool running = false;
  bool paused = false;
  uint32_t expectedMs = 0;  // track duration from Navidrome, 0 = unknown
  char trackId[kIdLen] = "";  // current track, for restart after a pause drop
  StreamError err = StreamError::None;
  StreamStats st;
};
