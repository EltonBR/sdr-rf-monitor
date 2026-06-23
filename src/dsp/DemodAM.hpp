#pragma once

#include "dsp/ChannelFilter.hpp"

#include <complex>
#include <vector>

namespace dsp {

class DemodAM {
public:
  std::vector<float> demodulate(const std::vector<std::complex<float>> &iq, double sampleRate, double offsetHz, double channelBandwidthHz);

private:
  ChannelFilter channelFilter_;
  float dc_ = 0.0f;
  float channel_ = 0.0f;
  double resamplePhase_ = 0.0;
};

} // namespace dsp
