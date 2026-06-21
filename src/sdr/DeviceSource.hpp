#pragma once

#include "common/RingBuffer.hpp"

#include <SoapySDR/Device.hpp>
#include <atomic>
#include <complex>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace sdr {

struct DeviceInfo {
  std::string label;
  std::string args;
};

struct DeviceConfig {
  std::string args;
  double centerFrequency = 433.0e6;
  double sampleRate = 2.4e6;
  double bandwidth = 2.4e6;
  double gain = 20.0;
};

struct DeviceCapabilities {
  std::vector<double> sampleRates;
  std::vector<double> bandwidths;
  double minSampleRate = 0.048e6;
  double maxSampleRate = 20.0e6;
  double minBandwidth = 0.048e6;
  double maxBandwidth = 20.0e6;
  double minGain = 0.0;
  double maxGain = 80.0;
  double gainStep = 1.0;
  bool valid = false;
};

class DeviceSource {
public:
  explicit DeviceSource(common::RingBuffer<std::complex<float>> &iqBuffer);
  ~DeviceSource();

  static std::vector<DeviceInfo> enumerate();
  static DeviceCapabilities probeCapabilities(const std::string &args);
  bool start(const DeviceConfig &config);
  bool updateConfig(const DeviceConfig &config);
  void stop();
  bool running() const { return running_; }
  std::string lastError() const { return lastError_; }

private:
  void captureLoop();

  common::RingBuffer<std::complex<float>> &iqBuffer_;
  DeviceConfig config_;
  std::unique_ptr<SoapySDR::Device> device_;
  SoapySDR::Stream *stream_ = nullptr;
  std::thread thread_;
  std::atomic<bool> running_{false};
  std::mutex deviceMutex_;
  std::string lastError_;
};

} // namespace sdr
