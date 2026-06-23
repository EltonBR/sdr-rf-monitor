#pragma once

#include "core/MonitorEngine.hpp"

#include <QMainWindow>
#include <QString>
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
  void updateUi();
  void tuneManualDemod(double frequencyHz);
  void updateDemodTable();
  void handleDemodTableChanged(int row, int column);
  void loadSettings();
  void saveSettings();
  void log(const QString &message);
  QString modeText() const;

  core::MonitorEngine engine_;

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

  std::uint64_t renderedFrame_ = 0;
  bool updatingDemodTable_ = false;
  std::vector<double> allowedSampleRates_;
  std::vector<double> allowedBandwidths_;
  bool applyingRfPreset_ = false;
  double gainStepDb_ = 1.0;
};

} // namespace ui
