#include "AudioPlayer.h"

#include <Arduino.h>
#include <WiFi.h>

#include <AudioFileSourcePROGMEM.h>

#include "AudioConfig.h"
#include "SmokeMp3.h"
#include "pins.h"

namespace {
uint8_t streamBuffer[kStreamBufferBytes];  // static: allocated once, never on the heap
}  // namespace

void AudioPlayer::begin() {
  out.SetPinout(kPinI2sBck, kPinI2sLck, kPinI2sDin);
  if (kAudioSmokeTest) smokeTest();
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
  log_i("Smoke test: done in %lu ms (expect ~2010)", millis() - start);
}

bool AudioPlayer::play(const char* trackId) {
  const uint32_t stopStart = millis();
  stop();
  if (millis() - stopStart > 100) log_w("play: stopping previous track took %lu ms", millis() - stopStart);
  out.samples = 0;  // position reads 0:00 while connecting
  char url[320];
  if (!client.streamUrl(trackId, url, sizeof(url))) return false;
  const uint32_t start = millis();
  if (!src.open(url)) return false;
  buffer.emplace(&src, streamBuffer, sizeof(streamBuffer));
  out.samples = 0;
  paused = false;
  if (!mp3.begin(&*buffer, &out)) {
    log_e("play: MP3 decoder failed to start");
    mp3.stop();
    stop();
    return false;
  }
  running = true;
  log_i("play: started in %lu ms, heap %u, RSSI %d dBm", millis() - start, ESP.getFreeHeap(),
        WiFi.RSSI());
  return true;
}

void AudioPlayer::stop() {
  if (running) mp3.stop();  // frees decoder buffers even after a natural end (isRunning() is false then)
  src.close();
  buffer.reset();
  running = false;
}

void AudioPlayer::setPaused(bool p) {
  paused = p;
}

void AudioPlayer::loop() {
  if (!running) return;
  if (paused) {
    // No auto-clear on the I2S channel: without fresh samples DMA would loop the last
    // buffers as a buzz, so keep it topped up with uncounted silence
    int16_t silence[2] = {0, 0};
    out.counting = false;
    while (out.ConsumeSample(silence)) {}
    out.counting = true;
    return;
  }
  if (mp3.loop()) return;
  log_i("play: track ended at byte %lu, heap %u", src.getPos(), ESP.getFreeHeap());
  stop();
}
