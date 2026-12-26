#include "AudioPlayer.h"

#include <Arduino.h>
#include <WiFi.h>
#include <driver/i2s_common.h>
#include <esp_attr.h>

#include <AudioFileSourcePROGMEM.h>

#include "AudioConfig.h"
#include "SmokeMp3.h"
#include "pins.h"

namespace {
constexpr uint32_t kEarlyEndMarginMs = 5000;  // ended this much before durationSec = dropped
uint8_t streamBuffer[kStreamBufferBytes];  // static: allocated once, never on the heap

// ISR: the send queue overflowed = the decoder didn't refill DMA in time (underrun)
bool IRAM_ATTR onSendOverflow(i2s_chan_handle_t, i2s_event_data_t*, void* ctx) {
  static_cast<CountingI2S*>(ctx)->underruns++;
  return false;  // no higher-priority task woken
}

// Total size of an ID3v2 tag at the start of the file, 0 = none. Embedded cover art can hold
// bytes that look like MP3 frames, so the decoder must not see it. https://id3.org/id3v2.4.0-structure
uint32_t id3TagSize(AudioFileSource& f) {
  uint8_t h[10];
  if (f.read(h, sizeof(h)) != sizeof(h) || memcmp(h, "ID3", 3) != 0) return 0;
  const uint32_t body = (h[6] & 0x7FUL) << 21 | (h[7] & 0x7FUL) << 14 | (h[8] & 0x7FUL) << 7 |
                        (h[9] & 0x7FUL);
  return sizeof(h) + body + (h[5] & 0x10 ? 10 : 0);  // flag 0x10 = 10-byte footer
}
}  // namespace

bool CountingI2S::begin() {
  if (!AudioOutputI2S::begin()) return false;
  // Callbacks register only while the channel is stopped
  i2s_event_callbacks_t cbs = {};
  cbs.on_send_q_ovf = onSendOverflow;
  i2s_channel_disable(_tx_handle);
  if (i2s_channel_register_event_callback(_tx_handle, &cbs, this) != ESP_OK) {
    log_w("I2S: underrun callback not registered");
  }
  i2s_channel_enable(_tx_handle);
  return true;
}

void AudioPlayer::begin() {
  out.SetPinout(kPinI2sBck, kPinI2sLck, kPinI2sDin);
  if (kAudioSmokeTest) smokeTest();
  if (kAudioTask) {
    xTaskCreate(taskMain, "audio", kAudioTaskStack, this, kAudioTaskPriority, &task);
    log_i("audio task started (priority %u)", kAudioTaskPriority);
  }
}

void AudioPlayer::taskMain(void* self) {
  auto& p = *static_cast<AudioPlayer*>(self);
  char id[kIdLen];
  for (;;) {
    if (p.pending) {
      portENTER_CRITICAL(&p.cmdLock);
      strlcpy(id, p.cmdId, sizeof(id));
      const uint16_t durationSec = p.cmdDurationSec;
      portEXIT_CRITICAL(&p.cmdLock);
      p.wantPaused = false;  // a new track always starts playing
      p.doPlay(id, durationSec);
      p.pending = false;  // after running/err are set, so the UI never sees a gap
    }
    if (p.wantPaused != p.paused) p.applyPaused(p.wantPaused);
    p.step();
    // Yield so the UI runs: mp3.loop() returns once DMA (~65 ms) is full, so 1 ms is safe.
    // Idle: sleep until the next command.
    if (p.running) {
      vTaskDelay(1);
    } else {
      ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(50));
    }
  }
}

bool AudioPlayer::play(const char* trackId, uint16_t durationSec) {
  if (!kAudioTask) return doPlay(trackId, durationSec);
  portENTER_CRITICAL(&cmdLock);
  strlcpy(cmdId, trackId, sizeof(cmdId));
  cmdDurationSec = durationSec;
  portEXIT_CRITICAL(&cmdLock);
  err = StreamError::None;
  pending = true;
  xTaskNotifyGive(task);
  return true;
}

void AudioPlayer::setPaused(bool p) {
  if (kAudioTask) {
    wantPaused = p;
  } else {
    applyPaused(p);
  }
}

void AudioPlayer::loop() {
  if (!kAudioTask) step();
}

// Blocks ~2s at boot: decode the silent clip to I2S. Real-rate playback proves the
// I2S DMA clock runs (no DAC needed); expect ~2000ms elapsed.
void AudioPlayer::smokeTest() {
  AudioFileSourcePROGMEM src(kSmokeMp3.bytes, sizeof(kSmokeMp3.bytes));
  const uint32_t heapBefore = ESP.getFreeHeap();
  const uint32_t start = millis();
  if (!mp3.begin(&src, &out)) {
    log_e("Smoke test: MP3 decoder failed to start");
    return;
  }
  log_i("Smoke test: decoding %u bytes, heap %u -> %u", sizeof(kSmokeMp3.bytes), heapBefore,
        ESP.getFreeHeap());
  while (mp3.isRunning() && mp3.loop()) {}
  mp3.stop();
  out.stop();  // Helix stop() skips the output after a natural end; I2S must be freed for the next begin()
  log_i("Smoke test: done in %lu ms (expect ~2010)", millis() - start);
}

void AudioPlayer::resetTrack() {
  const uint16_t failures = st.failures;
  st = StreamStats{};  // per track; failures carry over
  st.failures = failures;
  st.startMs = millis();
  st.minFreeHeap = ESP.getFreeHeap();
  nextStatsMs = st.startMs + kStatsIntervalMs;
  const uint32_t stopStart = millis();
  stop();
  if (millis() - stopStart > 100) log_w("play: stopping previous track took %lu ms", millis() - stopStart);
  out.samples = 0;  // position reads 0:00 while connecting
  err = StreamError::None;
}

bool AudioPlayer::startDecoder(AudioFileSource& from) {
  source = &from;
  sourceStart = from.getPos();
  buffer.emplace(&from, streamBuffer, sizeof(streamBuffer));
  out.samples = 0;
  paused = false;
  if (!mp3.begin(&*buffer, &out)) {
    mp3.stop();
    fail(StreamError::Decode);
    return false;
  }
  running = true;
  return true;
}

bool AudioPlayer::playFile(const char* path) {
  if (kAudioTask) {
    log_e("playFile: not supported in task mode");
    return false;
  }
  resetTrack();
  expectedMs = 0;
  if (!file.open(path)) {
    fail(StreamError::File);
    return false;
  }
  const uint32_t tag = id3TagSize(file);
  if (!file.seek(tag, SEEK_SET)) {
    fail(StreamError::File);
    return false;
  }
  if (!startDecoder(file)) return false;
  log_i("play: %s, %lu bytes (ID3 tag %lu), heap %u", path, file.getSize(), tag, ESP.getFreeHeap());
  return true;
}

bool AudioPlayer::doPlay(const char* trackId, uint16_t durationSec) {
  resetTrack();
  expectedMs = durationSec * 1000UL;
  if (trackId != this->trackId) strlcpy(this->trackId, trackId, sizeof(this->trackId));
  char url[320];
  if (!client.streamUrl(trackId, kStreamMaxBitRate, url, sizeof(url))) {
    fail(StreamError::Connect);
    return false;
  }
  const uint32_t start = millis();
  if (!src.open(url)) {
    fail(src.error());
    return false;
  }
  if (!startDecoder(src)) return false;
  log_i("play: started in %lu ms, heap %u, RSSI %d dBm", millis() - start, ESP.getFreeHeap(),
        WiFi.RSSI());
  return true;
}

void AudioPlayer::stop() {
  if (running) mp3.stop();
  out.stop();  // Helix stop() is a no-op after a natural end, leaving the only I2S channel allocated
  src.close();
  file.close();
  buffer.reset();
  running = false;
}

void AudioPlayer::applyPaused(bool p) {
  if (!p && paused && running && source == &src && !src.isOpen()) {
    // ponytail: restarts from 0:00; resuming at the same spot needs Range/timeOffset (later spec)
    log_w("play: connection dropped while paused at %lu ms, restarting track", positionMs());
    doPlay(trackId, expectedMs / 1000);  // clears paused; a failure shows up as error()
    return;
  }
  paused = p;
}

void AudioPlayer::recordLoop(uint32_t loopStartMs) {
  if (!running || (int32_t)(st.startMs - loopStartMs) >= 0) return;
  const uint32_t ms = millis() - loopStartMs;
  if (ms > st.maxLoopMs) st.maxLoopMs = ms;
}

void AudioPlayer::sampleStats() {
  if (out.samples) st.firstAudioMs = out.firstSampleMs;
  st.underruns = out.underruns;
  st.bytesIn = source->getPos() - sourceStart;
  if (buffer) st.bufferFillPct = buffer->getFillLevel() * 100 / kStreamBufferBytes;
  const uint32_t heap = ESP.getFreeHeap();
  if (heap < st.minFreeHeap) st.minFreeHeap = heap;
}

void AudioPlayer::logStats(const char* tag) const {
  const uint32_t elapsed = millis() - st.startMs;
  // Average since play(), pauses included; bits/ms = kbit/s
  const uint32_t kbps = elapsed ? (uint64_t)st.bytesIn * 8 / elapsed : 0;
  const uint32_t posMs = positionMs();
  const uint32_t pos = posMs / 1000;
  const uint32_t decAvg = st.decodeCalls ? st.decodeUsTotal / st.decodeCalls : 0;
  // Decode time per second of audio out: >100% means the decoder can't keep up
  const uint32_t decPct = posMs ? st.decodeUsTotal / 10 / posMs : 0;
  log_i("%s: pos %lu:%02lu underruns %lu buf %u%% %lu kbps heap %u min %lu loop max %lu ms "
        "ttfa %ld ms dec avg/max %lu/%lu us cpu %lu%% fails %u",
        tag, pos / 60, pos % 60, st.underruns, st.bufferFillPct, kbps, ESP.getFreeHeap(),
        st.minFreeHeap, st.maxLoopMs, st.firstAudioMs ? (long)(st.firstAudioMs - st.startMs) : -1L,
        decAvg, st.decodeMaxUs, decPct, st.failures);
}

void AudioPlayer::endTrack() {
  sampleStats();
  logStats("summary");
  stop();
}

void AudioPlayer::step() {
  if (!running) return;
  sampleStats();
  if ((int32_t)(millis() - nextStatsMs) >= 0) {
    nextStatsMs += kStatsIntervalMs;
    logStats("stats");
  }
  if (paused) {
    // No auto-clear on the I2S channel: without fresh samples DMA would loop the last
    // buffers as a buzz, so keep it topped up with uncounted silence
    int16_t silence[2] = {0, 0};
    out.counting = false;
    while (out.ConsumeSample(silence)) {}
    out.counting = true;
    return;
  }
  const uint32_t t0 = micros();
  const bool more = mp3.loop();
  buffer->loop();  // Helix never calls file->loop() (libmad did), so top up the stream buffer here
  const uint32_t us = micros() - t0;
  st.decodeUsTotal += us;
  st.decodeCalls++;
  if (us > st.decodeMaxUs) st.decodeMaxUs = us;
  if (more) return;
  // Decoder finished. Normal end = server closed at the end of the track; anything else fails
  if (source == &file) {
    if (file.getPos() < file.getSize()) {
      fail(StreamError::File);  // reads stopped early: card removed or bad
    } else {
      log_i("play: file ended at byte %lu", file.getPos());
      endTrack();
    }
  } else if (src.error() != StreamError::None) {
    fail(src.error());  // stalled
  } else if (src.isOpen()) {
    fail(StreamError::Decode);  // data still coming but the decoder gave up
  } else if (expectedMs && positionMs() + kEarlyEndMarginMs < expectedMs) {
    log_w("play: ended at %lu of %lu ms", positionMs(), expectedMs);
    fail(StreamError::Connect);  // server/connection closed early
  } else {
    log_i("play: track ended at byte %lu", src.getPos());
    endTrack();
  }
}

void AudioPlayer::fail(StreamError e) {
  err = e;
  st.failures++;
  log_e("play: %s error at %lu ms (failures: %u)", streamErrorName(e), positionMs(),
        st.failures);
  if (running) {
    endTrack();  // summary for the failed track
  } else {
    stop();
  }
}
