#include "dsp/ChannelFilter.hpp"
#include "dsp/DemodFM.hpp"
#include "dsp/FFTProcessor.hpp"
#include "dsp/SignalDetector.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdlib>
#include <iostream>
#include <random>
#include <vector>

namespace {

constexpr double kPi = 3.14159265358979323846;

std::vector<std::complex<float>> makeTone(double sampleRate, double durationSeconds,
                                          double frequencyHz, float amplitude) {
  const auto count = static_cast<std::size_t>(sampleRate * durationSeconds);
  std::vector<std::complex<float>> samples;
  samples.reserve(count);
  double phase = 0.0;
  const double step = 2.0 * kPi * frequencyHz / sampleRate;
  for (std::size_t i = 0; i < count; ++i) {
    samples.emplace_back(amplitude * std::cos(phase), amplitude * std::sin(phase));
    phase += step;
    if (phase > kPi) {
      phase -= 2.0 * kPi;
    }
  }
  return samples;
}

std::vector<std::complex<float>> makeTwoFmSignals(double sampleRate, double durationSeconds,
                                                   double firstOffsetHz, double secondOffsetHz,
                                                   float firstAmplitude, float secondAmplitude) {
  const auto count = static_cast<std::size_t>(sampleRate * durationSeconds);
  std::vector<std::complex<float>> samples;
  samples.reserve(count);
  double firstPhase = 0.0;
  double secondPhase = 0.0;
  for (std::size_t i = 0; i < count; ++i) {
    const double time = static_cast<double>(i) / sampleRate;
    const double firstInstantHz = firstOffsetHz + 2500.0 * std::sin(2.0 * kPi * 1000.0 * time);
    const double secondInstantHz = secondOffsetHz + 2500.0 * std::sin(2.0 * kPi * 2200.0 * time);
    firstPhase += 2.0 * kPi * firstInstantHz / sampleRate;
    secondPhase += 2.0 * kPi * secondInstantHz / sampleRate;
    samples.emplace_back(
      firstAmplitude * std::complex<float>(std::cos(firstPhase), std::sin(firstPhase)) +
      secondAmplitude * std::complex<float>(std::cos(secondPhase), std::sin(secondPhase)));
  }
  return samples;
}

float rmsAfter(const std::vector<std::complex<float>> &samples, std::size_t skip) {
  if (samples.size() <= skip) {
    return 0.0f;
  }
  double energy = 0.0;
  for (std::size_t i = skip; i < samples.size(); ++i) {
    energy += std::norm(samples[i]);
  }
  return static_cast<float>(std::sqrt(energy / (samples.size() - skip)));
}

float toneAmplitude(const std::vector<float> &samples, double sampleRate,
                    double frequencyHz, std::size_t skip) {
  if (samples.size() <= skip) {
    return 0.0f;
  }
  double real = 0.0;
  double imag = 0.0;
  for (std::size_t i = skip; i < samples.size(); ++i) {
    const double phase = 2.0 * kPi * frequencyHz * (i - skip) / sampleRate;
    real += samples[i] * std::cos(phase);
    imag -= samples[i] * std::sin(phase);
  }
  return static_cast<float>(2.0 * std::hypot(real, imag) / (samples.size() - skip));
}

bool testRfIsolation() {
  constexpr double sampleRate = 1.2e6;
  constexpr double duration = 0.5;
  auto desiredInput = makeTone(sampleRate, duration, 0.0, 1.0f);
  auto adjacentInput = makeTone(sampleRate, duration, 25000.0, 1.0f);
  dsp::ChannelFilter desiredFilter;
  dsp::ChannelFilter adjacentFilter;

  auto run = [&](dsp::ChannelFilter &filter, const std::vector<std::complex<float>> &input) {
    std::vector<std::complex<float>> output;
    for (std::size_t start = 0; start < input.size(); start += 12000) {
      const auto end = std::min(input.size(), start + 12000);
      std::vector<std::complex<float>> block(input.begin() + start, input.begin() + end);
      auto current = filter.process(block, sampleRate, 0.0, 12500.0, 96000.0);
      output.insert(output.end(), current.samples.begin(), current.samples.end());
    }
    return output;
  };

  const auto desired = run(desiredFilter, desiredInput);
  const auto adjacent = run(adjacentFilter, adjacentInput);
  const std::size_t skip = 2000;
  const float desiredRms = rmsAfter(desired, skip);
  const float adjacentRms = rmsAfter(adjacent, skip);
  const double rejectionDb = 20.0 * std::log10(std::max(1.0e-12f, desiredRms) /
                                                std::max(1.0e-12f, adjacentRms));
  std::cout << "RF adjacent rejection: " << rejectionDb << " dB\n";
  return rejectionDb >= 35.0;
}

bool testFmSeparation() {
  constexpr double sampleRate = 1.2e6;
  constexpr double duration = 1.0;
  constexpr double firstOffset = -12500.0;
  constexpr double secondOffset = 12500.0;
  const auto input = makeTwoFmSignals(sampleRate, duration, firstOffset, secondOffset, 1.0f, 4.0f);
  dsp::DemodFM first;
  dsp::DemodFM second;

  auto run = [&](dsp::DemodFM &demod, double offset) {
    std::vector<float> output;
    for (std::size_t start = 0; start < input.size(); start += 12000) {
      const auto end = std::min(input.size(), start + 12000);
      std::vector<std::complex<float>> block(input.begin() + start, input.begin() + end);
      auto current = demod.demodulate(block, sampleRate, offset, false, 12500.0);
      output.insert(output.end(), current.begin(), current.end());
    }
    return output;
  };

  const auto firstAudio = run(first, firstOffset);
  const auto secondAudio = run(second, secondOffset);
  constexpr double audioRate = 24000.0;
  const std::size_t skip = 4800;
  const float firstWanted = toneAmplitude(firstAudio, audioRate, 1000.0, skip);
  const float firstLeak = toneAmplitude(firstAudio, audioRate, 2200.0, skip);
  const float secondWanted = toneAmplitude(secondAudio, audioRate, 2200.0, skip);
  const float secondLeak = toneAmplitude(secondAudio, audioRate, 1000.0, skip);
  const double firstIsolationDb = 20.0 * std::log10(std::max(1.0e-9f, firstWanted) /
                                                     std::max(1.0e-9f, firstLeak));
  const double secondIsolationDb = 20.0 * std::log10(std::max(1.0e-9f, secondWanted) /
                                                      std::max(1.0e-9f, secondLeak));
  std::cout << "FM channel 1 audio isolation: " << firstIsolationDb << " dB\n";
  std::cout << "FM channel 2 audio isolation: " << secondIsolationDb << " dB\n";
  return firstWanted > 0.05f && secondWanted > 0.05f &&
         firstIsolationDb >= 20.0 && secondIsolationDb >= 20.0;
}

bool testAdjacentDetection() {
  constexpr double sampleRate = 2.4e6;
  constexpr int fftSize = 2048;
  constexpr double centerHz = 462.6e6;
  constexpr double firstOffset = -12500.0;
  constexpr double secondOffset = 12500.0;
  auto input = makeTwoFmSignals(sampleRate, 0.05, firstOffset, secondOffset, 1.0f, 4.0f);
  std::mt19937 random(12345);
  std::normal_distribution<float> noise(0.0f, 0.03f);
  for (auto &sample : input) {
    sample += std::complex<float>(noise(random), noise(random));
  }

  dsp::FFTProcessor fft(fftSize);
  dsp::SignalDetector detector;
  std::vector<dsp::Signal> stable;
  for (std::size_t start = 0; start + fftSize <= input.size(); start += fftSize) {
    std::vector<std::complex<float>> block(input.begin() + start, input.begin() + start + fftSize);
    const auto spectrum = fft.process(block);
    const auto raw = detector.detect(spectrum, centerHz, sampleRate, 12.0f);
    stable = detector.updateStable(raw, centerHz, sampleRate);
  }

  const auto hasSignalNear = [&](double expectedHz) {
    return std::any_of(stable.begin(), stable.end(), [&](const dsp::Signal &signal) {
      return std::abs(signal.frequencyHz - expectedHz) <= 8000.0;
    });
  };
  const bool firstFound = hasSignalNear(centerHz + firstOffset);
  const bool secondFound = hasSignalNear(centerHz + secondOffset);
  std::cout << "Stable adjacent signals detected: " << stable.size() << '\n';
  return firstFound && secondFound;
}

} // namespace

int main() {
  const bool rfIsolation = testRfIsolation();
  const bool fmSeparation = testFmSeparation();
  const bool adjacentDetection = testAdjacentDetection();
  if (!rfIsolation || !fmSeparation || !adjacentDetection) {
    std::cerr << "Adjacent-channel isolation test failed\n";
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}
