#include "AudioPlayer.h"

#include <Arduino.h>

#include <AudioFileSourcePROGMEM.h>

#include "AudioConfig.h"
#include "SmokeMp3.h"
#include "pins.h"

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
