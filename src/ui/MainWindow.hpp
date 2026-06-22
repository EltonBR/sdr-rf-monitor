#pragma once

#include "audio/AudioOutput.hpp"
#include "audio/WavRecorder.hpp"
#include "common/RingBuffer.hpp"
#include "dsp/DemodAM.hpp"
#include "dsp/DemodFM.hpp"
#include "dsp/FFTProcessor.hpp"
#include "dsp/SignalDetector.hpp"
#include "dsp/Squelch.hpp"
#include "sdr/DeviceSource.hpp"

#include <QMainWindow>
#include <QString>
#include <atomic>
#include <complex>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSlider;
class QSpinBox;
class QTableWidget;
class QTimer;

namespace ui {

class SpectrumWaterfallWidget;

class MainWindow : public QMainWindow {
  Q_OBJECT

public:
  explicit MainWindow(QWidget *parent = nullptr);
  ~MainWindow() override;

private:
  void buildUi();
  void refreshDevices();
  void startSdr();
  void stopSdr();
  void applyLiveConfig();
  void applyDeviceCapabilities();
  void snapRfControlsToCapabilities();
  void startDsp();
  void stopDsp();
  void dspLoop();
  void updateUi();
  void syncDemodConfigsWithSignals(const std::vector<dsp::Signal> &detectedSignals);
  void tuneManualDemod(double frequencyHz);
  void updateDemodTable();
  void handleDemodTableChanged(int row, int column);
  void loadSettings();
  void saveSettings();
  void log(const QString &message);
  QString modeText() const;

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
    QString mode;
    float snrDb = 0.0f;
    float powerDb = -120.0f;
    bool open = false;
  };

  common::RingBuffer<std::complex<float>> iqBuffer_{8 * 1024 * 1024};
  sdr::DeviceSource source_{iqBuffer_};
  audio::AudioOutput audio_;
  audio::WavRecorder recorder_;

  QComboBox *deviceCombo_ = nullptr;
  QDoubleSpinBox *frequencySpin_ = nullptr;
  QComboBox *sampleRateCombo_ = nullptr;
  QComboBox *bandwidthCombo_ = nullptr;
  QDoubleSpinBox *gainSpin_ = nullptr;
  QSlider *gainSlider_ = nullptr;
  QComboBox *fftSizeCombo_ = nullptr;
  QComboBox *modeCombo_ = nullptr;
  QCheckBox *autoTuneCheck_ = nullptr;
  QCheckBox *signalListUpdatesCheck_ = nullptr;
  QCheckBox *showFftCheck_ = nullptr;
  QCheckBox *showWaterfallCheck_ = nullptr;
  QDoubleSpinBox *detectorThresholdSpin_ = nullptr;
  QDoubleSpinBox *squelchSpin_ = nullptr;
  QDoubleSpinBox *amBandwidthSpin_ = nullptr;
  QDoubleSpinBox *nfmBandwidthSpin_ = nullptr;
  QDoubleSpinBox *wfmBandwidthSpin_ = nullptr;
  QSlider *squelchSlider_ = nullptr;
  QSlider *amBandwidthSlider_ = nullptr;
  QSlider *nfmBandwidthSlider_ = nullptr;
  QSlider *wfmBandwidthSlider_ = nullptr;
  QSpinBox *refreshRateSpin_ = nullptr;
  QPushButton *startButton_ = nullptr;
  QPushButton *stopButton_ = nullptr;
  QPushButton *recordButton_ = nullptr;
  QLabel *recLabel_ = nullptr;
  QListWidget *signalsList_ = nullptr;
  QTableWidget *demodTable_ = nullptr;
  SpectrumWaterfallWidget *spectrumWidget_ = nullptr;
  QPlainTextEdit *logView_ = nullptr;
  QTimer *uiTimer_ = nullptr;

  std::thread dspThread_;
  std::atomic<bool> dspRunning_{false};
  std::atomic<double> centerHz_{433.0e6};
  std::atomic<double> sampleRate_{2.4e6};
  std::atomic<double> tunedHz_{433.0e6};
  std::atomic<float> detectorThresholdDb_{12.0f};
  std::atomic<float> squelchLevelDb_{-55.0f};
  std::atomic<double> amBandwidthHz_{10000.0};
  std::atomic<double> nfmBandwidthHz_{12500.0};
  std::atomic<double> wfmBandwidthHz_{180000.0};
  std::atomic<int> fftSize_{2048};
  std::atomic<int> mode_{1};
  std::atomic<bool> autoTune_{true};
  std::atomic<bool> recActive_{false};
  std::atomic<bool> recordingEnabled_{false};
  std::atomic<bool> spectrumUiEnabled_{true};
  std::atomic<bool> signalListUiEnabled_{true};
  std::atomic<int> selectedDemodId_{0};

  std::mutex uiMutex_;
  std::vector<float> latestSpectrum_;
  std::vector<dsp::Signal> latestSignals_;
  std::vector<DemodStatus> latestDemodStatuses_;
  std::uint64_t latestFrame_ = 0;
  std::uint64_t renderedFrame_ = 0;
  std::mutex demodConfigMutex_;
  std::vector<DemodConfig> demodConfigs_;
  int nextDemodId_ = 1;
  bool updatingDemodTable_ = false;
  std::mutex configMutex_;
  std::string currentDeviceLabel_;
  std::vector<double> allowedSampleRates_;
  std::vector<double> allowedBandwidths_;
  bool applyingRfPreset_ = false;
  double gainStepDb_ = 1.0;
};

} // namespace ui
