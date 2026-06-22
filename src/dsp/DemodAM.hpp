#pragma once

#include <complex>
#include <vector>

namespace dsp {

class DemodAM {
public:
  std::vector<float> demodulate(const std::vector<std::complex<float>> &iq, double sampleRate, double offsetHz, double channelBandwidthHz);

private:
  float dc_ = 0.0f;
  float channel_ = 0.0f;
  double phase_ = 0.0;
  double resamplePhase_ = 0.0;
};

} // namespace dsp
