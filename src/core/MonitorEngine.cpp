#include "core/MonitorEngine.hpp"

#include "audio/AudioOutput.hpp"
#include "audio/WavRecorder.hpp"
#include "common/RingBuffer.hpp"
#include "dsp/DemodAM.hpp"
#include "dsp/DemodFM.hpp"
#include "dsp/FFTProcessor.hpp"
#include "dsp/Squelch.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace core {

namespace {

constexpr int kMaxDemods = 8;
constexpr double kDemodDeadzoneHz = 10000.0;
constexpr int kDemodRemoveAfterMissedFrames = 50;

struct RuntimeDemod {
  struct Job {
    std::uint64_t sequence = 0;
    std::shared_ptr<const std::vector<std::complex<float>>> iq;
    double sampleRate = 0.0;
    double offsetHz = 0.0;
    double bandwidthHz = 0.0;
    bool am = false;
    bool wide = false;
  };

  RuntimeDemod() : worker(&RuntimeDemod::workerLoop, this) {}
  RuntimeDemod(const RuntimeDemod &) = delete;
  RuntimeDemod &operator=(const RuntimeDemod &) = delete;
  ~RuntimeDemod() { stopWorker(); }

  void submit(Job nextJob) {
    {
      std::lock_guard<std::mutex> lock(mutex);
      resultReady = false;
      job = std::move(nextJob);
      jobReady = true;
    }
    cv.notify_all();
  }

  std::vector<float> waitResult(std::uint64_t sequence) {
    std::unique_lock<std::mutex> lock(mutex);
    cv.wait(lock, [&] { return stopping || (resultReady && resultSequence == sequence); });
    if (!resultReady || resultSequence != sequence) {
      return {};
    }
    resultReady = false;
    return std::move(resultAudio);
  }

  int id = 0;
  dsp::Squelch squelch;
  audio::WavRecorder recorder;

private:
  void stopWorker() {
    {
      std::lock_guard<std::mutex> lock(mutex);
      stopping = true;
      jobReady = false;
    }
    cv.notify_all();
    if (worker.joinable()) {
      worker.join();
    }
  }

  void workerLoop() {
    while (true) {
      Job current;
      {
        std::unique_lock<std::mutex> lock(mutex);
        cv.wait(lock, [&] { return stopping || jobReady; });
        if (stopping) {
          return;
        }
        current = std::move(job);
        jobReady = false;
      }

      std::vector<float> audio;
      if (current.iq && !current.iq->empty()) {
        if (current.am) {
          audio = demodAm.demodulate(*current.iq, current.sampleRate, current.offsetHz, current.bandwidthHz);
        } else {
          audio = demodFm.demodulate(*current.iq, current.sampleRate, current.offsetHz, current.wide, current.bandwidthHz);
        }
      }

      {
        std::lock_guard<std::mutex> lock(mutex);
        resultSequence = current.sequence;
        resultAudio = std::move(audio);
        resultReady = true;
      }
      cv.notify_all();
    }
  }

  dsp::DemodAM demodAm;
  dsp::DemodFM demodFm;
  std::mutex mutex;
  std::condition_variable cv;
  std::thread worker;
  Job job;
  std::vector<float> resultAudio;
  std::uint64_t resultSequence = 0;
  bool jobReady = false;
  bool resultReady = false;
  bool stopping = false;
};

} // namespace

class MonitorEngine::Impl {
public:
  Impl() : source(iqBuffer) {}

  ~Impl() {
    stop();
  }

  void start() {
    if (running.exchange(true)) {
      return;
    }
    audio.start();
    dspThread = std::thread(&Impl::dspLoop, this);
  }

  void stop() {
    source.stop();
    if (running.exchange(false) && dspThread.joinable()) {
      dspThread.join();
    } else if (dspThread.joinable()) {
      dspThread.join();
    }
    audio.stop();
  }

  ProcessingConfig config() const {
    ProcessingConfig result;
    result.centerHz = centerHz.load();
    result.sampleRate = sampleRate.load();
    result.fftSize = fftSize.load();
    result.mode = static_cast<DemodMode>(mode.load());
    result.autoTune = autoTune.load();
    result.detectorThresholdDb = detectorThresholdDb.load();
    result.squelchLevelDb = squelchLevelDb.load();
    result.amBandwidthHz = amBandwidthHz.load();
    result.nfmBandwidthHz = nfmBandwidthHz.load();
    result.wfmBandwidthHz = wfmBandwidthHz.load();
    result.collectSpectrum = collectSpectrum.load();
    result.collectSignals = collectSignals.load();
    return result;
  }

  void applyConfig(const ProcessingConfig &value) {
    centerHz = value.centerHz;
    sampleRate = value.sampleRate;
    fftSize = value.fftSize;
    mode = static_cast<int>(value.mode);
    autoTune = value.autoTune;
    detectorThresholdDb = value.detectorThresholdDb;
    squelchLevelDb = value.squelchLevelDb;
    amBandwidthHz = value.amBandwidthHz;
    nfmBandwidthHz = value.nfmBandwidthHz;
    wfmBandwidthHz = value.wfmBandwidthHz;
    collectSpectrum = value.collectSpectrum;
    collectSignals = value.collectSignals;
  }

  void syncDemods(const std::vector<dsp::Signal> &signals) {
    std::lock_guard<std::mutex> lock(demodMutex);
    std::vector<dsp::Signal> candidates;
    for (const auto &signal : signals) {
      if (signal.powerDb >= squelchLevelDb.load() && signal.snrDb >= detectorThresholdDb.load()) {
        candidates.push_back(signal);
      }
    }

    for (auto &demod : demods) {
      ++demod.missedFrames;
    }
    for (const auto &signal : candidates) {
      auto existing = std::min_element(demods.begin(), demods.end(), [&](const DemodConfig &a, const DemodConfig &b) {
        return std::abs(a.frequencyHz - signal.frequencyHz) < std::abs(b.frequencyHz - signal.frequencyHz);
      });
      if (existing != demods.end() && std::abs(existing->frequencyHz - signal.frequencyHz) <= kDemodDeadzoneHz) {
        if (!existing->manualFrequency) {
          existing->frequencyHz = 0.95 * existing->frequencyHz + 0.05 * signal.frequencyHz;
        }
        existing->missedFrames = 0;
      } else if (static_cast<int>(demods.size()) < kMaxDemods) {
        DemodConfig demod;
        demod.id = nextDemodId++;
        demod.frequencyHz = signal.frequencyHz;
        demod.squelchDb = squelchLevelDb.load();
        demods.push_back(demod);
        if (selectedDemodId.load() == 0 && demods.size() == 1) {
          selectedDemodId = demod.id;
        }
      }
    }

    demods.erase(std::remove_if(demods.begin(), demods.end(), [](const DemodConfig &demod) {
      return !demod.manualFrequency && demod.missedFrames > kDemodRemoveAfterMissedFrames;
    }), demods.end());
    const int selected = selectedDemodId.load();
    if (selected != 0 && std::none_of(demods.begin(), demods.end(), [&](const DemodConfig &demod) {
      return demod.id == selected;
    })) {
      selectedDemodId = demods.empty() ? 0 : demods.front().id;
    }
  }

  std::string modeForSignal(const dsp::Signal *signal) const {
    const auto currentMode = static_cast<DemodMode>(mode.load());
    if (currentMode == DemodMode::Am) {
      return "AM";
    }
    if (currentMode == DemodMode::Wfm ||
        (currentMode == DemodMode::Auto && signal && signal->bandwidthHz > 120000.0)) {
      return "WFM";
    }
    return "NFM";
  }

  double bandwidthForMode(const std::string &demodMode) const {
    if (demodMode == "AM") {
      return amBandwidthHz.load();
    }
    if (demodMode == "WFM") {
      return wfmBandwidthHz.load();
    }
    return nfmBandwidthHz.load();
  }

  void dspLoop() {
    dsp::FFTProcessor fft(fftSize.load());
    dsp::SignalDetector detector;
    std::vector<std::unique_ptr<RuntimeDemod>> runtimes;
    std::vector<std::complex<float>> iq;
    bool audioWasOpen = false;
    std::uint64_t sequence = 0;

    while (running.load()) {
      const int currentFftSize = fftSize.load();
      if (fft.size() != currentFftSize) {
        fft.setSize(currentFftSize);
      }
      const double currentSampleRate = sampleRate.load();
      const auto targetSize = static_cast<std::size_t>(std::clamp(currentSampleRate / 400.0, 4096.0, 32768.0));
      const auto blockSize = std::max(static_cast<std::size_t>(currentFftSize), targetSize);
      if (iqBuffer.waitPop(iq, blockSize, 100) < static_cast<std::size_t>(currentFftSize)) {
        if (!recordEnabled.load()) {
          for (auto &runtime : runtimes) {
            runtime->recorder.stop();
          }
        }
        continue;
      }

      auto spectrum = fft.process(iq);
      if (!spectrum.empty()) {
        auto sorted = spectrum;
        std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
        const float noiseFloor = sorted[sorted.size() / 2];
        const int centerBin = static_cast<int>(spectrum.size() / 2);
        const double binHz = currentSampleRate / static_cast<double>(spectrum.size());
        const int notchBins = std::clamp(static_cast<int>(std::ceil(8000.0 / std::max(1.0, binHz))), 2, 16);
        for (int bin = std::max(0, centerBin - notchBins);
             bin <= std::min(static_cast<int>(spectrum.size()) - 1, centerBin + notchBins); ++bin) {
          spectrum[bin] = noiseFloor;
        }
      }

      const auto rawSignals = detector.detect(spectrum, centerHz.load(), currentSampleRate, detectorThresholdDb.load());
      const auto stableSignals = detector.updateStable(rawSignals, centerHz.load(), currentSampleRate);
      syncDemods(stableSignals);
      bool hasSignal = false;
      const auto selectedSignal = detector.selectStable(stableSignals, &hasSignal);
      if (autoTune.load() && hasSignal) {
        tunedHz = selectedSignal.frequencyHz;
      }

      std::vector<DemodConfig> configs;
      {
        std::lock_guard<std::mutex> lock(demodMutex);
        configs = demods;
      }
      for (auto &runtime : runtimes) {
        if (std::none_of(configs.begin(), configs.end(), [&](const DemodConfig &cfg) { return cfg.id == runtime->id; })) {
          runtime->recorder.stop();
        }
      }
      runtimes.erase(std::remove_if(runtimes.begin(), runtimes.end(), [&](const auto &runtime) {
        return std::none_of(configs.begin(), configs.end(), [&](const DemodConfig &cfg) { return cfg.id == runtime->id; });
      }), runtimes.end());

      struct PendingJob {
        RuntimeDemod *runtime = nullptr;
        DemodConfig config;
        std::string mode;
        float snrDb = 0.0f;
        bool selected = false;
      };
      std::vector<PendingJob> pendingJobs;
      std::vector<DemodStatus> statuses;
      const auto iqBlock = std::make_shared<const std::vector<std::complex<float>>>(std::move(iq));
      const auto frameSequence = ++sequence;
      const int selected = selectedDemodId.load();
      const bool record = recordEnabled.load();
      bool monitorOpen = false;

      for (const auto &cfg : configs) {
        auto runtimeIt = std::find_if(runtimes.begin(), runtimes.end(), [&](const auto &runtime) {
          return runtime->id == cfg.id;
        });
        if (runtimeIt == runtimes.end()) {
          auto runtime = std::make_unique<RuntimeDemod>();
          runtime->id = cfg.id;
          runtimes.push_back(std::move(runtime));
          runtimeIt = std::prev(runtimes.end());
        }
        auto &runtime = **runtimeIt;
        auto signalIt = std::min_element(stableSignals.begin(), stableSignals.end(), [&](const dsp::Signal &a, const dsp::Signal &b) {
          return std::abs(a.frequencyHz - cfg.frequencyHz) < std::abs(b.frequencyHz - cfg.frequencyHz);
        });
        const dsp::Signal *signal = signalIt != stableSignals.end() ? &*signalIt : nullptr;
        const std::string channelMode = modeForSignal(signal);
        const double matchWindow = std::max(24000.0, bandwidthForMode(channelMode) * 1.5);
        const bool matched = signal && std::abs(signal->frequencyHz - cfg.frequencyHz) < matchWindow;
        const float power = matched ? signal->powerDb : -120.0f;
        const float snr = matched ? signal->snrDb : 0.0f;
        runtime.squelch.configure(cfg.squelchDb, 2, 8, 80);
        const bool channelOpen = runtime.squelch.update(power, 0.0f);
        const bool isSelected = cfg.id == selected;

        if (channelOpen && (isSelected || record)) {
          RuntimeDemod::Job job;
          job.sequence = frameSequence;
          job.iq = iqBlock;
          job.sampleRate = currentSampleRate;
          job.offsetHz = cfg.frequencyHz - centerHz.load();
          job.bandwidthHz = bandwidthForMode(channelMode);
          job.am = channelMode == "AM";
          job.wide = channelMode == "WFM";
          runtime.submit(std::move(job));
          pendingJobs.push_back({&runtime, cfg, channelMode, snr, isSelected});
        } else if (runtime.recorder.recording()) {
          runtime.recorder.stop();
        }
        monitorOpen = monitorOpen || (channelOpen && isSelected);
        statuses.push_back({cfg.id, channelMode, snr, power, channelOpen});
      }

      std::vector<float> monitorAudio;
      bool anyRecording = false;
      for (const auto &pending : pendingJobs) {
        auto channelAudio = pending.runtime->waitResult(frameSequence);
        if (channelAudio.empty()) {
          pending.runtime->recorder.stop();
          continue;
        }
        if (pending.selected) {
          monitorAudio = channelAudio;
          for (float &sample : monitorAudio) {
            sample = std::clamp(sample * pending.config.volume, -1.0f, 1.0f);
          }
        }
        if (record) {
          if (!pending.runtime->recorder.recording()) {
            audio::RecordingMetadata metadata;
            metadata.frequencyHz = pending.config.frequencyHz;
            metadata.mode = pending.mode;
            metadata.sampleRate = 24000.0;
            {
              std::lock_guard<std::mutex> lock(deviceLabelMutex);
              metadata.device = currentDeviceLabel;
            }
            metadata.averageSnrDb = pending.snrDb;
            pending.runtime->recorder.start(metadata);
          }
          pending.runtime->recorder.write(channelAudio, pending.snrDb);
          anyRecording = true;
        } else {
          pending.runtime->recorder.stop();
        }
      }

      if (monitorOpen && !monitorAudio.empty()) {
        audio.push(monitorAudio);
      } else if (audioWasOpen) {
        audio.clear();
      }
      audioWasOpen = monitorOpen;
      {
        std::lock_guard<std::mutex> lock(snapshotMutex);
        if (collectSpectrum.load()) {
          latest.spectrum = std::move(spectrum);
        }
        if (collectSignals.load()) {
          latest.detectedSignals = stableSignals;
        }
        latest.demodStatuses = std::move(statuses);
        latest.centerHz = centerHz.load();
        latest.sampleRate = currentSampleRate;
        latest.tunedHz = tunedHz.load();
        latest.recordingActive = anyRecording;
        ++latest.frame;
      }
    }
  }

  common::RingBuffer<std::complex<float>> iqBuffer{8 * 1024 * 1024};
  sdr::DeviceSource source;
  audio::AudioOutput audio;
  std::thread dspThread;
  std::atomic<bool> running{false};
  std::atomic<double> centerHz{433.0e6};
  std::atomic<double> sampleRate{2.4e6};
  std::atomic<double> tunedHz{433.0e6};
  std::atomic<float> detectorThresholdDb{12.0f};
  std::atomic<float> squelchLevelDb{-55.0f};
  std::atomic<double> amBandwidthHz{10000.0};
  std::atomic<double> nfmBandwidthHz{12500.0};
  std::atomic<double> wfmBandwidthHz{180000.0};
  std::atomic<int> fftSize{2048};
  std::atomic<int> mode{static_cast<int>(DemodMode::Nfm)};
  std::atomic<bool> autoTune{true};
  std::atomic<bool> recordEnabled{false};
  std::atomic<bool> collectSpectrum{true};
  std::atomic<bool> collectSignals{true};
  std::atomic<int> selectedDemodId{0};
  mutable std::mutex demodMutex;
  std::vector<DemodConfig> demods;
  int nextDemodId = 1;
  mutable std::mutex snapshotMutex;
  MonitorSnapshot latest;
  mutable std::mutex deviceLabelMutex;
  std::string currentDeviceLabel;
};

MonitorEngine::MonitorEngine() : impl_(std::make_unique<Impl>()) {}
MonitorEngine::~MonitorEngine() = default;

std::vector<sdr::DeviceInfo> MonitorEngine::enumerateDevices() {
  return sdr::DeviceSource::enumerate();
}

void MonitorEngine::start() { impl_->start(); }
void MonitorEngine::stop() { impl_->stop(); }

bool MonitorEngine::startSdr(const sdr::DeviceConfig &config, const std::string &deviceLabel) {
  impl_->centerHz = config.centerFrequency;
  impl_->sampleRate = config.sampleRate;
  impl_->tunedHz = config.centerFrequency;
  {
    std::lock_guard<std::mutex> lock(impl_->deviceLabelMutex);
    impl_->currentDeviceLabel = deviceLabel;
  }
  return impl_->source.start(config);
}

bool MonitorEngine::updateSdrConfig(const sdr::DeviceConfig &config) {
  impl_->centerHz = config.centerFrequency;
  impl_->sampleRate = config.sampleRate;
  if (!impl_->source.running()) {
    return true;
  }
  if (!impl_->source.updateConfig(config)) {
    return false;
  }
  impl_->iqBuffer.clear();
  return true;
}

void MonitorEngine::stopSdr() { impl_->source.stop(); }
bool MonitorEngine::sdrRunning() const { return impl_->source.running(); }
std::string MonitorEngine::lastSdrError() const { return impl_->source.lastError(); }

ProcessingConfig MonitorEngine::processingConfig() const { return impl_->config(); }
void MonitorEngine::setProcessingConfig(const ProcessingConfig &config) { impl_->applyConfig(config); }
void MonitorEngine::setCenterAndSampleRate(double centerHz, double sampleRate) {
  impl_->centerHz = centerHz;
  impl_->sampleRate = sampleRate;
}
void MonitorEngine::setFftSize(int value) { impl_->fftSize = value; }
void MonitorEngine::setMode(DemodMode value) { impl_->mode = static_cast<int>(value); }
void MonitorEngine::setAutoTune(bool enabled) { impl_->autoTune = enabled; }
void MonitorEngine::setDetectorThreshold(float value) { impl_->detectorThresholdDb = value; }
void MonitorEngine::setSquelchLevel(float value) { impl_->squelchLevelDb = value; }
void MonitorEngine::setDemodBandwidths(double amHz, double nfmHz, double wfmHz) {
  impl_->amBandwidthHz = amHz;
  impl_->nfmBandwidthHz = nfmHz;
  impl_->wfmBandwidthHz = wfmHz;
}
void MonitorEngine::setSnapshotCollection(bool spectrum, bool signals) {
  impl_->collectSpectrum = spectrum;
  impl_->collectSignals = signals;
}

void MonitorEngine::setRecordingEnabled(bool enabled) {
  impl_->recordEnabled = enabled;
  if (!enabled) {
    std::lock_guard<std::mutex> lock(impl_->snapshotMutex);
    impl_->latest.recordingActive = false;
    ++impl_->latest.frame;
  }
}
bool MonitorEngine::recordingEnabled() const { return impl_->recordEnabled.load(); }

std::vector<DemodConfig> MonitorEngine::demodConfigs() const {
  std::lock_guard<std::mutex> lock(impl_->demodMutex);
  return impl_->demods;
}

void MonitorEngine::replaceDemodConfigs(std::vector<DemodConfig> configs, int selectedDemodId) {
  std::lock_guard<std::mutex> lock(impl_->demodMutex);
  int maxId = 0;
  for (const auto &config : configs) {
    maxId = std::max(maxId, config.id);
  }
  impl_->demods = std::move(configs);
  impl_->nextDemodId = std::max(impl_->nextDemodId, maxId + 1);
  impl_->selectedDemodId = selectedDemodId;
}

bool MonitorEngine::updateDemodConfig(const DemodConfig &config) {
  std::lock_guard<std::mutex> lock(impl_->demodMutex);
  auto it = std::find_if(impl_->demods.begin(), impl_->demods.end(), [&](const DemodConfig &item) {
    return item.id == config.id;
  });
  if (it == impl_->demods.end()) {
    return false;
  }
  *it = config;
  return true;
}

int MonitorEngine::selectedDemodId() const { return impl_->selectedDemodId.load(); }
void MonitorEngine::selectDemod(int id) { impl_->selectedDemodId = id; }

int MonitorEngine::tuneManualDemod(double frequencyHz) {
  frequencyHz = std::clamp(frequencyHz, impl_->centerHz.load() - impl_->sampleRate.load() * 0.5,
                           impl_->centerHz.load() + impl_->sampleRate.load() * 0.5);
  impl_->tunedHz = frequencyHz;
  impl_->autoTune = false;
  std::lock_guard<std::mutex> lock(impl_->demodMutex);
  auto selected = std::find_if(impl_->demods.begin(), impl_->demods.end(), [&](const DemodConfig &config) {
    return config.id == impl_->selectedDemodId.load();
  });
  if (selected != impl_->demods.end()) {
    selected->frequencyHz = frequencyHz;
    selected->manualFrequency = true;
    selected->missedFrames = 0;
    return selected->id;
  }
  DemodConfig config;
  config.id = impl_->nextDemodId++;
  config.frequencyHz = frequencyHz;
  config.squelchDb = impl_->squelchLevelDb.load();
  config.manualFrequency = true;
  impl_->demods.push_back(config);
  impl_->selectedDemodId = config.id;
  return config.id;
}

MonitorSnapshot MonitorEngine::snapshot() const {
  std::lock_guard<std::mutex> lock(impl_->snapshotMutex);
  return impl_->latest;
}

std::vector<DemodStatus> MonitorEngine::demodStatuses() const {
  std::lock_guard<std::mutex> lock(impl_->snapshotMutex);
  return impl_->latest.demodStatuses;
}

} // namespace core
