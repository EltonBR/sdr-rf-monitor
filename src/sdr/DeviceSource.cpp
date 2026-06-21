#include "sdr/DeviceSource.hpp"

#include "common/Logger.hpp"

#include <SoapySDR/Formats.hpp>
#include <SoapySDR/Errors.hpp>
#include <SoapySDR/Logger.hpp>
#include <SoapySDR/Types.hpp>
#include <algorithm>
#include <sstream>

namespace sdr {

namespace {

SoapySDR::Kwargs parseKwargs(const std::string &args) {
  SoapySDR::Kwargs kwargs;
  std::stringstream ss(args);
  std::string item;
  while (std::getline(ss, item, ',')) {
    const auto pos = item.find('=');
    if (pos != std::string::npos) {
      kwargs[item.substr(0, pos)] = item.substr(pos + 1);
    }
  }
  return kwargs;
}

} // namespace

DeviceSource::DeviceSource(common::RingBuffer<std::complex<float>> &iqBuffer) : iqBuffer_(iqBuffer) {}

DeviceSource::~DeviceSource() {
  stop();
}

std::vector<DeviceInfo> DeviceSource::enumerate() {
  std::vector<DeviceInfo> devices;
  const auto results = SoapySDR::Device::enumerate();
  for (const auto &kwargs : results) {
    std::ostringstream args;
    bool first = true;
    for (const auto &kv : kwargs) {
      if (!first) {
        args << ",";
      }
      first = false;
      args << kv.first << "=" << kv.second;
    }
    DeviceInfo info;
    info.args = args.str();
    auto label = kwargs.find("label");
    auto driver = kwargs.find("driver");
    info.label = label != kwargs.end() ? label->second : (driver != kwargs.end() ? driver->second : info.args);
    devices.push_back(info);
  }
  return devices;
}

DeviceCapabilities DeviceSource::probeCapabilities(const std::string &args) {
  DeviceCapabilities caps;
  std::unique_ptr<SoapySDR::Device> device;
  device.reset(SoapySDR::Device::make(parseKwargs(args)));
  if (!device) {
    return caps;
  }

  caps.sampleRates = device->listSampleRates(SOAPY_SDR_RX, 0);
  caps.bandwidths = device->listBandwidths(SOAPY_SDR_RX, 0);

  const auto sampleRanges = device->getSampleRateRange(SOAPY_SDR_RX, 0);
  if (!sampleRanges.empty()) {
    caps.minSampleRate = sampleRanges.front().minimum();
    caps.maxSampleRate = sampleRanges.front().maximum();
    for (const auto &range : sampleRanges) {
      caps.minSampleRate = std::min(caps.minSampleRate, range.minimum());
      caps.maxSampleRate = std::max(caps.maxSampleRate, range.maximum());
    }
  } else if (!caps.sampleRates.empty()) {
    caps.minSampleRate = *std::min_element(caps.sampleRates.begin(), caps.sampleRates.end());
    caps.maxSampleRate = *std::max_element(caps.sampleRates.begin(), caps.sampleRates.end());
  }

  const auto bandwidthRanges = device->getBandwidthRange(SOAPY_SDR_RX, 0);
  if (!bandwidthRanges.empty()) {
    caps.minBandwidth = bandwidthRanges.front().minimum();
    caps.maxBandwidth = bandwidthRanges.front().maximum();
    for (const auto &range : bandwidthRanges) {
      caps.minBandwidth = std::min(caps.minBandwidth, range.minimum());
      caps.maxBandwidth = std::max(caps.maxBandwidth, range.maximum());
    }
  } else if (!caps.bandwidths.empty()) {
    caps.minBandwidth = *std::min_element(caps.bandwidths.begin(), caps.bandwidths.end());
    caps.maxBandwidth = *std::max_element(caps.bandwidths.begin(), caps.bandwidths.end());
  }

  const auto gainRange = device->getGainRange(SOAPY_SDR_RX, 0);
  caps.minGain = gainRange.minimum();
  caps.maxGain = gainRange.maximum();
  caps.gainStep = gainRange.step() > 0.0 ? gainRange.step() : 1.0;
  caps.valid = true;
  SoapySDR::Device::unmake(device.release());
  return caps;
}

bool DeviceSource::start(const DeviceConfig &config) {
  stop();
  config_ = config;
  lastError_.clear();

  try {
    device_.reset(SoapySDR::Device::make(parseKwargs(config_.args)));
    if (!device_) {
      lastError_ = "SoapySDR nao conseguiu abrir o device.";
      return false;
    }

    device_->setSampleRate(SOAPY_SDR_RX, 0, config_.sampleRate);
    device_->setFrequency(SOAPY_SDR_RX, 0, config_.centerFrequency);
    if (config_.bandwidth > 0.0) {
      device_->setBandwidth(SOAPY_SDR_RX, 0, config_.bandwidth);
    }
    if (config_.gain >= 0.0) {
      device_->setGain(SOAPY_SDR_RX, 0, config_.gain);
    }

    stream_ = device_->setupStream(SOAPY_SDR_RX, SOAPY_SDR_CF32);
    device_->activateStream(stream_);
    running_ = true;
    thread_ = std::thread(&DeviceSource::captureLoop, this);
    return true;
  } catch (const std::exception &e) {
    lastError_ = e.what();
    common::Logger::error(lastError_);
    stop();
    return false;
  }
}

bool DeviceSource::updateConfig(const DeviceConfig &config) {
  if (!running_ || !device_) {
    config_ = config;
    return true;
  }

  try {
    std::lock_guard<std::mutex> lock(deviceMutex_);
    if (config.sampleRate > 0.0 && config.sampleRate != config_.sampleRate) {
      device_->setSampleRate(SOAPY_SDR_RX, 0, config.sampleRate);
      config_.sampleRate = config.sampleRate;
    }
    if (config.centerFrequency > 0.0 && config.centerFrequency != config_.centerFrequency) {
      device_->setFrequency(SOAPY_SDR_RX, 0, config.centerFrequency);
      config_.centerFrequency = config.centerFrequency;
    }
    if (config.bandwidth > 0.0 && config.bandwidth != config_.bandwidth) {
      device_->setBandwidth(SOAPY_SDR_RX, 0, config.bandwidth);
      config_.bandwidth = config.bandwidth;
    }
    if (config.gain >= 0.0 && config.gain != config_.gain) {
      device_->setGain(SOAPY_SDR_RX, 0, config.gain);
      config_.gain = config.gain;
    }
    return true;
  } catch (const std::exception &e) {
    lastError_ = e.what();
    common::Logger::error(lastError_);
    return false;
  }
}

void DeviceSource::stop() {
  running_ = false;
  if (thread_.joinable()) {
    thread_.join();
  }
  if (device_ && stream_) {
    try {
      device_->deactivateStream(stream_);
      device_->closeStream(stream_);
    } catch (...) {
    }
  }
  stream_ = nullptr;
  if (device_) {
    SoapySDR::Device::unmake(device_.release());
  }
}

void DeviceSource::captureLoop() {
  std::vector<std::complex<float>> buffer(8192);
  void *buffs[] = {buffer.data()};

  while (running_) {
    int flags = 0;
    long long timeNs = 0;
    const int ret = device_->readStream(stream_, buffs, buffer.size(), flags, timeNs, 100000);
    if (ret > 0) {
      iqBuffer_.push(buffer.data(), static_cast<std::size_t>(ret));
    } else if (ret == SOAPY_SDR_TIMEOUT) {
      continue;
    } else if (ret < 0) {
      lastError_ = SoapySDR::errToStr(ret);
      common::Logger::warn("readStream: " + lastError_);
    }
  }
}

} // namespace sdr
