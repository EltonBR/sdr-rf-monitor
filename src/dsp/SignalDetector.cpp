#include "dsp/SignalDetector.hpp"

#include <algorithm>
#include <cmath>

namespace dsp {

std::vector<Signal> SignalDetector::detect(const std::vector<float> &spectrumDb, double centerHz, double sampleRate, float thresholdDb) {
  if (spectrumDb.empty()) {
    return {};
  }

  std::vector<float> sorted = spectrumDb;
  std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
  const float noiseFloor = sorted[sorted.size() / 2];
  const float gate = noiseFloor + thresholdDb;

  std::vector<Signal> signals;
  const int n = static_cast<int>(spectrumDb.size());
  int i = 0;
  while (i < n) {
    if (spectrumDb[i] < gate) {
      ++i;
      continue;
    }

    const int start = i;
    float peak = spectrumDb[i];
    int peakBin = i;
    double weightedBins = 0.0;
    double weightSum = 0.0;
    while (i < n && spectrumDb[i] >= gate) {
      if (spectrumDb[i] > peak) {
        peak = spectrumDb[i];
        peakBin = i;
      }
      const double weight = std::max(0.0f, spectrumDb[i] - noiseFloor);
      weightedBins += i * weight;
      weightSum += weight;
      ++i;
    }
    const int end = i - 1;
    const double binHz = sampleRate / n;
    const double centerBin = weightSum > 0.0 ? weightedBins / weightSum : 0.5 * (start + end);
    Signal signal;
    signal.startBin = start;
    signal.endBin = end;
    signal.powerDb = peak;
    signal.snrDb = peak - noiseFloor;
    signal.frequencyHz = centerHz + (centerBin - n / 2) * binHz;
    signal.bandwidthHz = std::max(binHz, (end - start + 1) * binHz);
    signals.push_back(signal);
  }

  std::sort(signals.begin(), signals.end(), [](const Signal &a, const Signal &b) {
    return a.snrDb > b.snrDb;
  });
  return signals;
}

Signal SignalDetector::selectStable(const std::vector<Signal> &signals, bool *hasSignal) {
  *hasSignal = false;
  if (signals.empty()) {
    lockFrames_ = std::max(0, lockFrames_ - 1);
    return {};
  }

  const Signal *best = &signals.front();
  if (lockedFrequencyHz_ > 0.0 && lockFrames_ > 0) {
    for (const auto &signal : signals) {
      if (std::abs(signal.frequencyHz - lockedFrequencyHz_) < std::max(18000.0, signal.bandwidthHz * 1.5)) {
        best = &signal;
        break;
      }
    }
  }

  if (smoothedFrequencyHz_ <= 0.0 || lockFrames_ <= 0) {
    smoothedFrequencyHz_ = best->frequencyHz;
  } else {
    const double errorHz = best->frequencyHz - smoothedFrequencyHz_;
    const double maxStepHz = 800.0;
    const double limitedErrorHz = std::clamp(errorHz, -maxStepHz, maxStepHz);
    smoothedFrequencyHz_ += 0.25 * limitedErrorHz;
  }

  Signal tuned = *best;
  tuned.frequencyHz = smoothedFrequencyHz_;
  lockedFrequencyHz_ = tuned.frequencyHz;
  lockFrames_ = 20;
  *hasSignal = true;
  return tuned;
}

} // namespace dsp
