#pragma once

#include <AudioGeneratorMP3.h>
#include <AudioOutputI2S.h>

// Owns the decoder and I2S output. Streaming lands in later SPEC 03 steps.
class AudioPlayer {
public:
  void begin();  // I2S init on kPinI2s*, then the boot smoke test if enabled

private:
  void smokeTest();

  AudioOutputI2S out;
  AudioGeneratorMP3 mp3;
};
