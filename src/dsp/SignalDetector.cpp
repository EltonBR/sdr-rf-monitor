#include "dsp/SignalDetector.hpp"

#include <algorithm>
#include <cmath>

namespace dsp {

namespace {

constexpr int kMinStableHits = 3;
constexpr int kStableMaxMissed = 2;
constexpr int kTrackDropMissed = 10;

double matchWindowHz(const Signal &a, const Signal &b) {
  return std::max(12000.0, std::max(a.bandwidthHz, b.bandwidthHz) * 2.0);
}

} // namespace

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

std::vector<Signal> SignalDetector::updateStable(const std::vector<Signal> &rawSignals, double centerHz, double sampleRate) {
  if (std::abs(centerHz - lastCenterHz_) > 1.0 || std::abs(sampleRate - lastSampleRate_) > 1.0) {
    tracks_.clear();
    lockedFrequencyHz_ = 0.0;
    smoothedFrequencyHz_ = 0.0;
    lockFrames_ = 0;
    lastCenterHz_ = centerHz;
    lastSampleRate_ = sampleRate;
  }

  for (auto &track : tracks_) {
    ++track.missed;
  }

  std::vector<bool> trackUsed(tracks_.size(), false);
  for (const auto &raw : rawSignals) {
    int bestTrack = -1;
    double bestErrorHz = 0.0;
    for (std::size_t i = 0; i < tracks_.size(); ++i) {
      if (trackUsed[i]) {
        continue;
      }
      const double errorHz = std::abs(tracks_[i].signal.frequencyHz - raw.frequencyHz);
      if (errorHz > matchWindowHz(tracks_[i].signal, raw)) {
        continue;
      }
      if (bestTrack < 0 || errorHz < bestErrorHz) {
        bestTrack = static_cast<int>(i);
        bestErrorHz = errorHz;
      }
    }

    if (bestTrack >= 0) {
      auto &track = tracks_[bestTrack];
      constexpr double alpha = 0.25;
      track.signal.frequencyHz = (1.0 - alpha) * track.signal.frequencyHz + alpha * raw.frequencyHz;
      track.signal.bandwidthHz = (1.0 - alpha) * track.signal.bandwidthHz + alpha * raw.bandwidthHz;
      track.signal.snrDb = static_cast<float>((1.0 - alpha) * track.signal.snrDb + alpha * raw.snrDb);
      track.signal.powerDb = static_cast<float>((1.0 - alpha) * track.signal.powerDb + alpha * raw.powerDb);
      track.signal.startBin = raw.startBin;
      track.signal.endBin = raw.endBin;
      track.hits = std::min(track.hits + 1, 1000);
      track.missed = 0;
      trackUsed[bestTrack] = true;
    } else {
      SignalTrack track;
      track.signal = raw;
      track.hits = 1;
      track.missed = 0;
      tracks_.push_back(track);
      trackUsed.push_back(true);
    }
  }

  tracks_.erase(std::remove_if(tracks_.begin(), tracks_.end(), [](const SignalTrack &track) {
    return track.missed > kTrackDropMissed;
  }), tracks_.end());

  std::vector<Signal> stable;
  for (const auto &track : tracks_) {
    if (track.hits >= kMinStableHits && track.missed <= kStableMaxMissed) {
      stable.push_back(track.signal);
    }
  }

  std::sort(stable.begin(), stable.end(), [](const Signal &a, const Signal &b) {
    return a.snrDb > b.snrDb;
  });
  return stable;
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
