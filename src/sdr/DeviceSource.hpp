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

class DeviceSource {
public:
  explicit DeviceSource(common::RingBuffer<std::complex<float>> &iqBuffer);
  ~DeviceSource();

  static std::vector<DeviceInfo> enumerate();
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
