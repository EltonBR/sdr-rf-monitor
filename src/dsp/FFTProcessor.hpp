#pragma once

#include <complex>
#include <fftw3.h>
#include <vector>

namespace dsp {

class FFTProcessor {
public:
  explicit FFTProcessor(int size = 2048);
  ~FFTProcessor();

  void setSize(int size);
  int size() const { return size_; }
  std::vector<float> process(const std::vector<std::complex<float>> &iq);

private:
  void rebuild();

  int size_ = 2048;
  std::vector<float> window_;
  fftwf_complex *in_ = nullptr;
  fftwf_complex *out_ = nullptr;
  fftwf_plan plan_ = nullptr;
};

} // namespace dsp
