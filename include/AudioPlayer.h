#pragma once

#include <Arduino.h>

#include <atomic>
#include <optional>

#include <AudioFileSourceBuffer.h>
#include <AudioFileSourceSD.h>
#include <AudioGeneratorMP3a.h>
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
  volatile uint32_t samples = 0;
  bool counting = true;  // false while feeding pause silence
  int rate = 44100;
  volatile uint32_t underruns = 0;
  uint32_t firstSampleMs = 0;  // DMA ran dry and resent old data; bumped from an ISR
};

// The library's begin() keeps the previous track's undecoded bytes and unplayed samples. After a
// mid-song switch those played first, then DMA ran dry while the new track buffered.
class CleanStartMp3 : public AudioGeneratorMP3a {
public:
  bool begin(AudioFileSource* source, AudioOutput* output) override {
    buffValid = 0;
    lastFrameEnd = 0;
    validSamples = 0;
    curSample = 0;
    return AudioGeneratorMP3a::begin(source, output);
  }
};

// Owns the stream source, RAM buffer, decoder and I2S output.
// kAudioTask = false: everything runs in the caller (main loop), play() blocks.
// kAudioTask = true: a FreeRTOS task above the Arduino loop owns the pipeline; play() and
// setPaused() post a command and return at once, getters read state the task publishes.
class AudioPlayer {
public:
  void begin();  // I2S init on kPinI2s*, smoke test if enabled, then the audio task if enabled
  // Stops any current track, opens the stream; false on failure (see error()). durationSec
  // tells a dropped connection (server closes early) from a normal end of track.
  // Task mode: always true, the outcome shows up later in isRunning()/error().
  bool play(const char* trackId, uint16_t durationSec);
  // Plays an MP3 from the mounted SD card ("/music/<id>"), same buffer, decoder and stats.
  // Baseline only: task mode logs an error and returns false.
  bool playFile(const char* path);
  // Decoder idles, I2S gets silence; connection stays open. Resuming after the server
  // dropped it restarts the track from 0:00 (blocks like play()).
  void setPaused(bool paused);
  void stop();  // drop the current track; baseline mode only (task mode: the task owns the pipeline)
  void loop();  // baseline mode: call from the main loop; no-op in task mode
  // false after track end, error or stop; true while a play command waits for the task
  bool isRunning() const { return running || pending; }
  StreamError error() const { return err; }    // None after a normal end
  const StreamStats& stats() const { return st; }
  // main.cpp reports each loop() iteration by its start millis(). Iterations that started a
  // track are skipped: that block is time to first audio, not loop latency.
  void recordLoop(uint32_t loopStartMs);
  void logStats(const char* tag) const;  // one line: the 5s tick, `i`, and the track summary
  uint32_t positionMs() const { return (uint64_t)out.samples * 1000 / out.rate; }  // kept after stop

private:
  static void taskMain(void* self);
  bool doPlay(const char* trackId, uint16_t durationSec);  // the pipeline side of play()
  void resetTrack();  // stop the current track, fresh stats and position
  bool startDecoder(AudioFileSource& from);  // opened source -> RAM buffer -> decoder -> I2S
  void applyPaused(bool paused);                           // the pipeline side of setPaused()
  void step();  // one pipeline iteration: stats, decode or pause silence, end-of-track check
  void smokeTest();
  void fail(StreamError e);  // log, count, stop
  void sampleStats();        // refresh the per-track metrics from the pipeline
  void endTrack();           // summary line, then stop

  NavidromeClient client;  // stateless: only builds the stream URL
  HttpsStreamSource src;
  AudioFileSourceSD file;
  AudioFileSource* source = &src;  // the one feeding the current track: src or file
  uint32_t sourceStart = 0;        // audio starts at this byte (after an ID3 tag), for the stats
  std::optional<AudioFileSourceBuffer> buffer;  // rebuilt per track (close() drops its buffer)
  CountingI2S out;
  CleanStartMp3 mp3;  // Helix; replaced libmad in SPEC 04
  std::atomic<bool> running{false};
  bool paused = false;  // as applied by the pipeline
  uint32_t expectedMs = 0;  // track duration from Navidrome, 0 = unknown
  char trackId[kIdLen] = "";  // current track, for restart after a pause drop
  std::atomic<StreamError> err{StreamError::None};
  StreamStats st;
  uint32_t nextStatsMs = 0;

  // Task mode: UI -> task commands. A new play overwrites one not yet taken.
  TaskHandle_t task = nullptr;
  portMUX_TYPE cmdLock = portMUX_INITIALIZER_UNLOCKED;
  char cmdId[kIdLen] = "";
  uint16_t cmdDurationSec = 0;
  std::atomic<bool> pending{false};       // a play command waits in cmdId
  std::atomic<bool> wantPaused{false};    // latest setPaused() from the UI
};
