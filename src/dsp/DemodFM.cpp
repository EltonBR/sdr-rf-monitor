#include "dsp/DemodFM.hpp"

#include <algorithm>
#include <cmath>

namespace dsp {

std::vector<float> DemodFM::demodulate(const std::vector<std::complex<float>> &iq, double sampleRate, double offsetHz, bool wide, double channelBandwidthHz) {
  std::vector<float> audio;
  if (iq.empty()) {
    return audio;
  }
  constexpr double audioRate = 24000.0;
  if (sampleRate <= audioRate) {
    return audio;
  }
  audio.reserve(static_cast<std::size_t>(iq.size() * audioRate / sampleRate) + 4);
  const double step = -2.0 * M_PI * offsetHz / sampleRate;
  const float defaultBandwidth = wide ? 180000.0f : 12500.0f;
  const float bandwidth = static_cast<float>(channelBandwidthHz > 0.0 ? channelBandwidthHz : defaultBandwidth);
  const float channelCutoff = std::clamp(bandwidth * 0.5f, wide ? 40000.0f : 2500.0f, wide ? 180000.0f : 20000.0f);
  const float audioCutoff = wide ? std::min(15000.0f, channelCutoff * 0.45f) : std::clamp(channelCutoff * 0.45f, 1800.0f, 5000.0f);
  const float deviation = wide ? 75000.0f : 5000.0f;
  const float channelAlpha = 1.0f - std::exp(-2.0f * static_cast<float>(M_PI) * channelCutoff / static_cast<float>(sampleRate));
  const float audioAlpha = 1.0f - std::exp(-2.0f * static_cast<float>(M_PI) * audioCutoff / static_cast<float>(sampleRate));
  const float deemphTau = wide ? 75.0e-6f : 300.0e-6f;
  const float deemphAlpha = 1.0f - std::exp(-1.0f / (static_cast<float>(audioRate) * deemphTau));
  const double outputStep = audioRate / sampleRate;

  for (const auto &sample : iq) {
    const std::complex<float> rot(std::cos(phase_), std::sin(phase_));
    const std::complex<float> shifted = sample * rot;
    phase_ += step;
    if (phase_ > M_PI) {
      phase_ -= 2.0 * M_PI;
    } else if (phase_ < -M_PI) {
      phase_ += 2.0 * M_PI;
    }

    // Channel low-pass reduces adjacent-channel and wideband noise before FM discrimination.
    channel_ += channelAlpha * (shifted - channel_);
    const float mag = std::max(std::abs(channel_), 1.0e-4f);
    const std::complex<float> limited = channel_ / mag;
    const std::complex<float> d = limited * std::conj(prev_);
    prev_ = limited;

    float v = std::atan2(d.imag(), d.real()) * static_cast<float>(sampleRate) / (2.0f * static_cast<float>(M_PI) * deviation);
    audioLowpass_ += audioAlpha * (v - audioLowpass_);

    resamplePhase_ += outputStep;
    if (resamplePhase_ >= 1.0) {
      resamplePhase_ -= 1.0;
      deemph_ += deemphAlpha * (audioLowpass_ - deemph_);
      audio.push_back(std::clamp(deemph_ * 0.8f, -1.0f, 1.0f));
    }
  }
  return audio;
}

} // namespace dsp
