#include "dsp/ChannelFilter.hpp"

#include <algorithm>
#include <cmath>

namespace dsp {

namespace {

constexpr int kHalfbandTapCount = 31;
constexpr int kChannelTapCount = 129;

std::vector<float> makeLowpass(int tapCount, double cutoffCyclesPerSample) {
  std::vector<float> taps(static_cast<std::size_t>(tapCount));
  const int middle = tapCount / 2;
  double sum = 0.0;
  for (int i = 0; i < tapCount; ++i) {
    const int n = i - middle;
    const double sinc = n == 0
      ? 2.0 * cutoffCyclesPerSample
      : std::sin(2.0 * M_PI * cutoffCyclesPerSample * n) / (M_PI * n);
    const double window = 0.42
      - 0.5 * std::cos(2.0 * M_PI * i / (tapCount - 1))
      + 0.08 * std::cos(4.0 * M_PI * i / (tapCount - 1));
    taps[static_cast<std::size_t>(i)] = static_cast<float>(sinc * window);
    sum += taps[static_cast<std::size_t>(i)];
  }
  if (std::abs(sum) > 1.0e-12) {
    for (float &tap : taps) {
      tap = static_cast<float>(tap / sum);
    }
  }
  return taps;
}

const std::vector<float> &halfbandTaps() {
  static const std::vector<float> taps = makeLowpass(kHalfbandTapCount, 0.25);
  return taps;
}

} // namespace

std::vector<std::complex<float>> ChannelFilter::Decimator2::process(
    const std::vector<std::complex<float>> &input) {
  const auto &taps = halfbandTaps();
  const std::size_t tapCount = taps.size();
  if (delay_.size() != tapCount * 2) {
    delay_.assign(tapCount * 2, {});
    writeIndex_ = 0;
    emit_ = false;
  }

  std::vector<std::complex<float>> output;
  output.reserve(input.size() / 2 + 1);
  for (const auto &sample : input) {
    delay_[writeIndex_] = sample;
    delay_[writeIndex_ + tapCount] = sample;
    writeIndex_ = (writeIndex_ + 1) % tapCount;
    emit_ = !emit_;
    if (!emit_) {
      continue;
    }

    const std::size_t latest = writeIndex_ + tapCount - 1;
    const std::size_t middle = tapCount / 2;
    std::complex<float> filtered = delay_[latest - middle] * taps[middle];
    for (std::size_t tap = 0; tap < middle; ++tap) {
      if (std::abs(taps[tap]) < 1.0e-8f) {
        continue;
      }
      filtered += (delay_[latest - tap] + delay_[latest - (tapCount - 1 - tap)]) * taps[tap];
    }
    output.push_back(filtered);
  }
  return output;
}

void ChannelFilter::Decimator2::reset() {
  delay_.clear();
  writeIndex_ = 0;
  emit_ = false;
}

void ChannelFilter::configure(double sampleRate, double channelBandwidthHz,
                              double minimumOutputRate) {
  const bool unchanged = std::abs(sampleRate - inputSampleRate_) < 1.0 &&
    std::abs(channelBandwidthHz - channelBandwidthHz_) < 1.0 &&
    std::abs(minimumOutputRate - minimumOutputRate_) < 1.0;
  if (unchanged) {
    return;
  }

  reset();
  inputSampleRate_ = sampleRate;
  channelBandwidthHz_ = channelBandwidthHz;
  minimumOutputRate_ = minimumOutputRate;
  outputSampleRate_ = sampleRate;
  while (outputSampleRate_ * 0.5 >= minimumOutputRate) {
    decimators_.emplace_back();
    outputSampleRate_ *= 0.5;
  }

  const double cutoffHz = std::clamp(channelBandwidthHz * 0.5,
                                     1000.0, outputSampleRate_ * 0.40);
  channelTaps_ = makeLowpass(kChannelTapCount, cutoffHz / outputSampleRate_);
  channelDelay_.assign(channelTaps_.size() * 2, {});
}

ChannelFilter::Output ChannelFilter::process(
    const std::vector<std::complex<float>> &iq, double sampleRate,
    double offsetHz, double channelBandwidthHz, double minimumOutputRate) {
  Output output;
  if (iq.empty() || sampleRate <= 0.0 || channelBandwidthHz <= 0.0) {
    return output;
  }

  configure(sampleRate, channelBandwidthHz, minimumOutputRate);
  std::vector<std::complex<float>> shifted;
  shifted.reserve(iq.size());
  const double phaseStep = -2.0 * M_PI * offsetHz / sampleRate;
  const std::complex<float> oscillatorStep(
    static_cast<float>(std::cos(phaseStep)), static_cast<float>(std::sin(phaseStep)));
  for (const auto &sample : iq) {
    shifted.push_back(sample * oscillator_);
    oscillator_ *= oscillatorStep;
    if (++oscillatorSamples_ == 4096) {
      const float magnitude = std::max(std::abs(oscillator_), 1.0e-12f);
      oscillator_ /= magnitude;
      oscillatorSamples_ = 0;
    }
  }

  for (auto &decimator : decimators_) {
    shifted = decimator.process(shifted);
  }
  output.samples = applyChannelFir(shifted);
  output.sampleRate = outputSampleRate_;
  return output;
}

std::vector<std::complex<float>> ChannelFilter::applyChannelFir(
    const std::vector<std::complex<float>> &input) {
  std::vector<std::complex<float>> output;
  output.reserve(input.size());
  const std::size_t tapCount = channelTaps_.size();
  for (const auto &sample : input) {
    channelDelay_[channelWriteIndex_] = sample;
    channelDelay_[channelWriteIndex_ + tapCount] = sample;
    channelWriteIndex_ = (channelWriteIndex_ + 1) % tapCount;

    const std::size_t latest = channelWriteIndex_ + tapCount - 1;
    const std::size_t middle = tapCount / 2;
    std::complex<float> filtered = channelDelay_[latest - middle] * channelTaps_[middle];
    for (std::size_t tap = 0; tap < middle; ++tap) {
      filtered += (channelDelay_[latest - tap] +
                   channelDelay_[latest - (tapCount - 1 - tap)]) * channelTaps_[tap];
    }
    output.push_back(filtered);
  }
  return output;
}

void ChannelFilter::reset() {
  for (auto &decimator : decimators_) {
    decimator.reset();
  }
  decimators_.clear();
  channelTaps_.clear();
  channelDelay_.clear();
  channelWriteIndex_ = 0;
  inputSampleRate_ = 0.0;
  outputSampleRate_ = 0.0;
  channelBandwidthHz_ = 0.0;
  minimumOutputRate_ = 0.0;
  oscillator_ = {1.0f, 0.0f};
  oscillatorSamples_ = 0;
}

} // namespace dsp
