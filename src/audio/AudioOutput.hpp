#pragma once

#include <portaudio.h>
#include <mutex>
#include <vector>

namespace audio {

class AudioOutput {
public:
  AudioOutput();
  ~AudioOutput();

  bool start(int sampleRate = 24000);
  void stop();
  void push(const std::vector<float> &samples);
  void pushStereo(const std::vector<float> &left, const std::vector<float> &right);
  void clear();
  bool running() const { return stream_ != nullptr; }

private:
  static int callback(const void *, void *output, unsigned long frameCount,
                      const PaStreamCallbackTimeInfo *, PaStreamCallbackFlags, void *userData);

  PaStream *stream_ = nullptr;
  int sampleRate_ = 24000;
  std::vector<float> queue_;
  std::mutex mutex_;
};

} // namespace audio
