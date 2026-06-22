#include "dsp/DemodAM.hpp"

#include <algorithm>
#include <cmath>

namespace dsp {

std::vector<float> DemodAM::demodulate(const std::vector<std::complex<float>> &iq, double sampleRate, double offsetHz, double channelBandwidthHz) {
  std::vector<float> audio;
  constexpr double audioRate = 24000.0;
  if (iq.empty() || sampleRate <= audioRate) {
    return audio;
  }
  audio.reserve(static_cast<std::size_t>(iq.size() * audioRate / sampleRate) + 4);
  const double step = -2.0 * M_PI * offsetHz / sampleRate;
  const double outputStep = audioRate / sampleRate;
  const float bandwidth = static_cast<float>(channelBandwidthHz > 0.0 ? channelBandwidthHz : 10000.0);
  const float audioCutoff = std::clamp(bandwidth * 0.45f, 1000.0f, 8000.0f);
  const float audioAlpha = 1.0f - std::exp(-2.0f * static_cast<float>(M_PI) * audioCutoff / static_cast<float>(sampleRate));
  const float dcAlpha = 1.0f - std::exp(-2.0f * static_cast<float>(M_PI) * 20.0f / static_cast<float>(sampleRate));
  for (const auto &sample : iq) {
    const std::complex<float> rot(std::cos(phase_), std::sin(phase_));
    const float mag = std::abs(sample * rot);
    dc_ += dcAlpha * (mag - dc_);
    channel_ += audioAlpha * ((mag - dc_) - channel_);
    phase_ += step;
    if (phase_ > M_PI) {
      phase_ -= 2.0 * M_PI;
    } else if (phase_ < -M_PI) {
      phase_ += 2.0 * M_PI;
    }

    resamplePhase_ += outputStep;
    if (resamplePhase_ >= 1.0) {
      resamplePhase_ -= 1.0;
      audio.push_back(std::clamp(channel_ * 4.0f, -1.0f, 1.0f));
    }
  }
  return audio;
}

} // namespace dsp
