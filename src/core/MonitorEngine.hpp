#pragma once

#include "dsp/SignalDetector.hpp"
#include "sdr/DeviceSource.hpp"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace core {

enum class DemodMode {
  Am = 0,
  Nfm = 1,
  Wfm = 2,
  Auto = 3,
};

struct ProcessingConfig {
  double centerHz = 433.0e6;
  double sampleRate = 2.4e6;
  int fftSize = 2048;
  DemodMode mode = DemodMode::Nfm;
  bool autoTune = true;
  float detectorThresholdDb = 12.0f;
  float squelchLevelDb = -55.0f;
  double amBandwidthHz = 10000.0;
  double nfmBandwidthHz = 12500.0;
  double wfmBandwidthHz = 180000.0;
  bool collectSpectrum = true;
  bool collectSignals = true;
};

struct DemodConfig {
  int id = 0;
  bool enabled = true;
  double frequencyHz = 0.0;
  float squelchDb = -55.0f;
  float volume = 1.0f;
  int missedFrames = 0;
  bool manualFrequency = false;
};

struct DemodStatus {
  int id = 0;
  std::string mode;
  float snrDb = 0.0f;
  float powerDb = -120.0f;
  bool open = false;
};

struct MonitorSnapshot {
  std::uint64_t frame = 0;
  double centerHz = 0.0;
  double sampleRate = 0.0;
  double tunedHz = 0.0;
  bool recordingActive = false;
  std::vector<float> spectrum;
  std::vector<dsp::Signal> detectedSignals;
  std::vector<DemodStatus> demodStatuses;
};

class MonitorEngine {
public:
  MonitorEngine();
  ~MonitorEngine();

  MonitorEngine(const MonitorEngine &) = delete;
  MonitorEngine &operator=(const MonitorEngine &) = delete;

  static std::vector<sdr::DeviceInfo> enumerateDevices();

  void start();
  void stop();

  bool startSdr(const sdr::DeviceConfig &config, const std::string &deviceLabel);
  bool updateSdrConfig(const sdr::DeviceConfig &config);
  void stopSdr();
  bool sdrRunning() const;
  std::string lastSdrError() const;

  ProcessingConfig processingConfig() const;
  void setProcessingConfig(const ProcessingConfig &config);
  void setCenterAndSampleRate(double centerHz, double sampleRate);
  void setFftSize(int fftSize);
  void setMode(DemodMode mode);
  void setAutoTune(bool enabled);
  void setDetectorThreshold(float thresholdDb);
  void setSquelchLevel(float levelDb);
  void setDemodBandwidths(double amHz, double nfmHz, double wfmHz);
  void setSnapshotCollection(bool spectrum, bool signals);

  void setRecordingEnabled(bool enabled);
  bool recordingEnabled() const;

  std::vector<DemodConfig> demodConfigs() const;
  void replaceDemodConfigs(std::vector<DemodConfig> configs, int selectedDemodId);
  bool updateDemodConfig(const DemodConfig &config);
  int selectedDemodId() const;
  void selectDemod(int id);
  int tuneManualDemod(double frequencyHz);

  MonitorSnapshot snapshot() const;
  std::vector<DemodStatus> demodStatuses() const;

private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace core
