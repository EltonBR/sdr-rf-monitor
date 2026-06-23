#pragma once

#include "dsp/ChannelFilter.hpp"

#include <complex>
#include <vector>

namespace dsp {

class DemodFM {
public:
  std::vector<float> demodulate(const std::vector<std::complex<float>> &iq, double sampleRate, double offsetHz, bool wide, double channelBandwidthHz);

private:
  ChannelFilter channelFilter_;
  std::complex<float> prev_{1.0f, 0.0f};
  double resamplePhase_ = 0.0;
  float audioLowpass_ = 0.0f;
  float deemph_ = 0.0f;
};

} // namespace dsp
