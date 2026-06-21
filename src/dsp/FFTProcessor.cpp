#include "dsp/FFTProcessor.hpp"

#include <algorithm>
#include <cmath>

namespace dsp {

FFTProcessor::FFTProcessor(int size) : size_(size) {
  rebuild();
}

FFTProcessor::~FFTProcessor() {
  if (plan_) {
    fftwf_destroy_plan(plan_);
  }
  fftwf_free(in_);
  fftwf_free(out_);
}

void FFTProcessor::setSize(int size) {
  if (size == size_) {
    return;
  }
  size_ = size;
  rebuild();
}

void FFTProcessor::rebuild() {
  if (plan_) {
    fftwf_destroy_plan(plan_);
    plan_ = nullptr;
  }
  window_.resize(size_);
  fftwf_free(in_);
  fftwf_free(out_);
  in_ = static_cast<fftwf_complex *>(fftwf_malloc(sizeof(fftwf_complex) * size_));
  out_ = static_cast<fftwf_complex *>(fftwf_malloc(sizeof(fftwf_complex) * size_));
  for (int i = 0; i < size_; ++i) {
    window_[i] = 0.5f * (1.0f - std::cos(2.0f * static_cast<float>(M_PI) * i / (size_ - 1)));
  }
  plan_ = fftwf_plan_dft_1d(size_, in_, out_, FFTW_FORWARD, FFTW_ESTIMATE);
}

std::vector<float> FFTProcessor::process(const std::vector<std::complex<float>> &iq) {
  const int n = std::min<int>(size_, iq.size());
  for (int i = 0; i < size_; ++i) {
    const std::complex<float> v = i < n ? iq[i] : std::complex<float>{0.0f, 0.0f};
    in_[i][0] = v.real() * window_[i];
    in_[i][1] = v.imag() * window_[i];
  }

  fftwf_execute(plan_);

  std::vector<float> db(size_);
  for (int i = 0; i < size_; ++i) {
    const int shifted = (i + size_ / 2) % size_;
    const float re = out_[shifted][0];
    const float im = out_[shifted][1];
    const float mag = std::sqrt(re * re + im * im) / size_;
    db[i] = 20.0f * std::log10(std::max(mag, 1.0e-9f));
  }
  return db;
}

} // namespace dsp
