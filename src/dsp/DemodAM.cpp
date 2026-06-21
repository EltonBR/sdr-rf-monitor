#include "dsp/DemodAM.hpp"

#include <algorithm>
#include <cmath>

namespace dsp {

std::vector<float> DemodAM::demodulate(const std::vector<std::complex<float>> &iq, double sampleRate, double offsetHz, double channelBandwidthHz) {
  std::vector<float> audio;
  if (iq.empty()) {
    return audio;
  }
  const int decim = std::max(1, static_cast<int>(sampleRate / 48000.0));
  audio.reserve(iq.size() / decim);
  const double step = -2.0 * M_PI * offsetHz / sampleRate;
  const float bandwidth = static_cast<float>(channelBandwidthHz > 0.0 ? channelBandwidthHz : 10000.0);
  const float audioCutoff = std::clamp(bandwidth * 0.45f, 1000.0f, 8000.0f);
  const float audioAlpha = 1.0f - std::exp(-2.0f * static_cast<float>(M_PI) * audioCutoff / static_cast<float>(sampleRate));
  float acc = 0.0f;
  int accCount = 0;
  for (const auto &sample : iq) {
    const std::complex<float> rot(std::cos(phase_), std::sin(phase_));
    const float mag = std::abs(sample * rot);
    dc_ = 0.999f * dc_ + 0.001f * mag;
    channel_ += audioAlpha * ((mag - dc_) - channel_);
    acc += channel_;
    phase_ += step;
    if (phase_ > M_PI) {
      phase_ -= 2.0 * M_PI;
    } else if (phase_ < -M_PI) {
      phase_ += 2.0 * M_PI;
    }
    if (++accCount == decim) {
      audio.push_back(std::clamp(acc / decim * 4.0f, -1.0f, 1.0f));
      acc = 0.0f;
      accCount = 0;
    }
  }
  return audio;
}

} // namespace dsp
