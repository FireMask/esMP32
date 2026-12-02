#pragma once

#include <Arduino.h>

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
// (freezes on underrun), and counts DMA underruns. Tiny helper used only by AudioPlayer.
class CountingI2S : public AudioOutputI2S {
public:
  bool begin() override;  // base begin(), then hooks the underrun ISR callback
  bool ConsumeSample(int16_t sample[2]) override {
    if (!AudioOutputI2S::ConsumeSample(sample)) return false;
    if (!counting) return true;
    if (!samples) {
      firstSampleMs = millis();  // TTFA; DMA ran dry while connecting, so underruns start here
      underruns = 0;
    }
    samples++;
    return true;
  }
  bool SetRate(int hz) override {
    rate = hz;
    return AudioOutputI2S::SetRate(hz);
  }
  uint64_t samples = 0;
  bool counting = true;  // false while feeding pause silence
  int rate = 44100;
  volatile uint32_t underruns = 0;
  uint32_t firstSampleMs = 0;  // DMA ran dry and resent old data; bumped from an ISR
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
  // main.cpp reports each loop() iteration by its start millis(). Iterations that started a
  // track are skipped: that block is time to first audio, not loop latency.
  void recordLoop(uint32_t loopStartMs);
  void logStats(const char* tag) const;  // one line: the 5s tick, `i`, and the track summary
  uint32_t positionMs() const { return out.samples * 1000 / out.rate; }  // kept after stop

private:
  void smokeTest();
  void fail(StreamError e);  // log, count, stop
  void sampleStats();        // refresh the per-track metrics from the pipeline
  void endTrack();           // summary line, then stop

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
  uint32_t nextStatsMs = 0;
};
