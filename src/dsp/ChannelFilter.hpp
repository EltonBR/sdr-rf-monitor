#pragma once

#include <complex>
#include <vector>

namespace dsp {

class ChannelFilter {
public:
  struct Output {
    std::vector<std::complex<float>> samples;
    double sampleRate = 0.0;
  };

  Output process(const std::vector<std::complex<float>> &iq, double sampleRate,
                 double offsetHz, double channelBandwidthHz, double minimumOutputRate);
  void reset();

private:
  class Decimator2 {
  public:
    std::vector<std::complex<float>> process(const std::vector<std::complex<float>> &input);
    void reset();

  private:
    std::vector<std::complex<float>> delay_;
    std::size_t writeIndex_ = 0;
    bool emit_ = false;
  };

  void configure(double sampleRate, double channelBandwidthHz, double minimumOutputRate);
  std::vector<std::complex<float>> applyChannelFir(const std::vector<std::complex<float>> &input);

  std::vector<Decimator2> decimators_;
  std::vector<float> channelTaps_;
  std::vector<std::complex<float>> channelDelay_;
  std::size_t channelWriteIndex_ = 0;
  double inputSampleRate_ = 0.0;
  double outputSampleRate_ = 0.0;
  double channelBandwidthHz_ = 0.0;
  double minimumOutputRate_ = 0.0;
  std::complex<float> oscillator_{1.0f, 0.0f};
  unsigned oscillatorSamples_ = 0;
};

} // namespace dsp
