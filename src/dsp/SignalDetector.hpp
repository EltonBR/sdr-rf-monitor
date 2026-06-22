#pragma once

#include <vector>

namespace dsp {

struct Signal {
  double frequencyHz = 0.0;
  double bandwidthHz = 0.0;
  float snrDb = 0.0f;
  float powerDb = -120.0f;
  int startBin = 0;
  int endBin = 0;
};

class SignalDetector {
public:
  std::vector<Signal> detect(const std::vector<float> &spectrumDb, double centerHz, double sampleRate, float thresholdDb);
  std::vector<Signal> updateStable(const std::vector<Signal> &rawSignals, double centerHz, double sampleRate);
  Signal selectStable(const std::vector<Signal> &signals, bool *hasSignal);

private:
  struct SignalTrack {
    Signal signal;
    int hits = 0;
    int missed = 0;
  };

  std::vector<SignalTrack> tracks_;
  double lastCenterHz_ = 0.0;
  double lastSampleRate_ = 0.0;
  double lockedFrequencyHz_ = 0.0;
  double smoothedFrequencyHz_ = 0.0;
  int lockFrames_ = 0;
};

} // namespace dsp
