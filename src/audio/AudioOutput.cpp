#include "audio/AudioOutput.hpp"

#include <algorithm>
#include <cstring>

namespace audio {

AudioOutput::AudioOutput() {
  Pa_Initialize();
}

AudioOutput::~AudioOutput() {
  stop();
  Pa_Terminate();
}

bool AudioOutput::start(int sampleRate) {
  if (stream_) {
    return true;
  }
  sampleRate_ = sampleRate;
  const PaError err = Pa_OpenDefaultStream(&stream_, 0, 2, paFloat32, sampleRate, 512, &AudioOutput::callback, this);
  if (err != paNoError) {
    stream_ = nullptr;
    return false;
  }
  return Pa_StartStream(stream_) == paNoError;
}

void AudioOutput::stop() {
  if (!stream_) {
    return;
  }
  Pa_StopStream(stream_);
  Pa_CloseStream(stream_);
  stream_ = nullptr;
}

void AudioOutput::push(const std::vector<float> &samples) {
  if (samples.empty()) {
    return;
  }
  std::lock_guard<std::mutex> lock(mutex_);
  for (float sample : samples) {
    queue_.push_back(sample);
    queue_.push_back(sample);
  }
  const std::size_t maxSamples = static_cast<std::size_t>(sampleRate_) * 2 * 2;
  if (queue_.size() > maxSamples) {
    queue_.erase(queue_.begin(), queue_.begin() + (queue_.size() - static_cast<std::size_t>(sampleRate_) * 2));
  }
}

void AudioOutput::pushStereo(const std::vector<float> &left, const std::vector<float> &right) {
  const std::size_t count = std::max(left.size(), right.size());
  if (count == 0) {
    return;
  }

  std::lock_guard<std::mutex> lock(mutex_);
  for (std::size_t i = 0; i < count; ++i) {
    queue_.push_back(i < left.size() ? left[i] : 0.0f);
    queue_.push_back(i < right.size() ? right[i] : 0.0f);
  }
  const std::size_t maxSamples = static_cast<std::size_t>(sampleRate_) * 2 * 2;
  if (queue_.size() > maxSamples) {
    queue_.erase(queue_.begin(), queue_.begin() + (queue_.size() - static_cast<std::size_t>(sampleRate_) * 2));
  }
}

void AudioOutput::clear() {
  std::lock_guard<std::mutex> lock(mutex_);
  queue_.clear();
}

int AudioOutput::callback(const void *, void *output, unsigned long frameCount,
                          const PaStreamCallbackTimeInfo *, PaStreamCallbackFlags, void *userData) {
  auto *self = static_cast<AudioOutput *>(userData);
  auto *out = static_cast<float *>(output);
  const auto sampleCount = static_cast<std::size_t>(frameCount) * 2;
  std::fill(out, out + sampleCount, 0.0f);

  std::lock_guard<std::mutex> lock(self->mutex_);
  const auto count = std::min<std::size_t>(sampleCount, self->queue_.size());
  if (count > 0) {
    std::memcpy(out, self->queue_.data(), count * sizeof(float));
    self->queue_.erase(self->queue_.begin(), self->queue_.begin() + count);
  }
  return paContinue;
}

} // namespace audio
