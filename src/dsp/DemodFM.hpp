#pragma once

#include <complex>
#include <vector>

namespace dsp {

class DemodFM {
public:
  std::vector<float> demodulate(const std::vector<std::complex<float>> &iq, double sampleRate, double offsetHz, bool wide, double channelBandwidthHz);

private:
  std::complex<float> prev_{1.0f, 0.0f};
  std::complex<float> channel_{0.0f, 0.0f};
  double phase_ = 0.0;
  double resamplePhase_ = 0.0;
  float audioLowpass_ = 0.0f;
  float deemph_ = 0.0f;
};

} // namespace dsp
