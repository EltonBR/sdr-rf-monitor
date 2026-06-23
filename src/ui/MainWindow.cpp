#include "ui/MainWindow.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QImage>
#include <QLabel>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QLocale>
#include <QSettings>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <QAbstractItemView>

#include <algorithm>
#include <cmath>
#include <functional>

namespace ui {

namespace {

constexpr int kDemodColEnabled = 0;
constexpr int kDemodColFrequency = 1;
constexpr int kDemodColSquelch = 2;
constexpr int kDemodColVolume = 3;
constexpr int kDemodColMode = 4;
constexpr int kDemodColSnr = 5;
constexpr int kDemodColPower = 6;
constexpr int kDemodColOpen = 7;
double nearestPreset(double value, const std::vector<double> &presets) {
  if (presets.empty()) {
    return value;
  }
  return *std::min_element(presets.begin(), presets.end(), [&](double a, double b) {
    return std::abs(a - value) < std::abs(b - value);
  });
}

void setCDecimalLocale(QDoubleSpinBox *spin) {
  spin->setLocale(QLocale::c());
}

double comboValue(const QComboBox *combo, double fallback = 0.0) {
  return combo && combo->currentIndex() >= 0 ? combo->currentData().toDouble() : fallback;
}

void setComboByValue(QComboBox *combo, double value) {
  if (!combo || combo->count() == 0) {
    return;
  }
  int best = 0;
  double bestError = std::abs(combo->itemData(0).toDouble() - value);
  for (int i = 1; i < combo->count(); ++i) {
    const double error = std::abs(combo->itemData(i).toDouble() - value);
    if (error < bestError) {
      best = i;
      bestError = error;
    }
  }
  combo->setCurrentIndex(best);
}

void fillCombo(QComboBox *combo, const std::vector<double> &values, double scale, const QString &suffix, int decimals, double preferred) {
  QSignalBlocker blocker(combo);
  combo->clear();
  for (double value : values) {
    combo->addItem(QString("%1 %2").arg(value / scale, 0, 'f', decimals).arg(suffix), value);
  }
  setComboByValue(combo, preferred);
}

} // namespace

class SpectrumWaterfallWidget : public QWidget {
public:
  std::function<void(double)> onFrequencyClicked;

  void setDisplayOptions(bool showFft, bool showWaterfall) {
    showFft_ = showFft;
    showWaterfall_ = showWaterfall;
    if (!showWaterfall_) {
      waterfallImage_ = QImage();
    }
    update();
  }

  void setData(std::vector<float> spectrum, double centerHz, double sampleRate) {
    spectrum_ = std::move(spectrum);
    centerHz_ = centerHz;
    sampleRate_ = sampleRate;
    appendWaterfallLine();
    update();
  }

protected:
  void paintEvent(QPaintEvent *) override {
    QPainter p(this);
    p.fillRect(rect(), QColor(12, 14, 18));
    if (!showFft_ && !showWaterfall_) {
      return;
    }

    const int fftH = showFft_ && showWaterfall_ ? height() / 3 : (showFft_ ? height() : 0);
    const QRect fftRect(0, 0, width(), fftH);
    const QRect wfRect(0, fftH, width(), height() - fftH);
    const QRect plotRect = fftPlotRect(fftRect);

    if (showFft_) {
      p.fillRect(fftRect, QColor(18, 22, 28));
    }
    if (showWaterfall_ && !waterfallImage_.isNull()) {
      p.drawImage(wfRect, waterfallImage_);
    }

    if (showFft_) {
      drawFftGrid(p, fftRect);
    }
    if (showFft_ && spectrum_.size() > 1) {
      QPainterPath path;
      for (int x = plotRect.left(); x <= plotRect.right(); ++x) {
        const int relX = x - plotRect.left();
        const int bin = std::clamp<int>(relX * spectrum_.size() / std::max(1, plotRect.width()), 0, spectrum_.size() - 1);
        const float db = std::clamp(spectrum_[bin], -120.0f, 0.0f);
        const float norm = (db + 120.0f) / 120.0f;
        const float y = plotRect.bottom() - norm * plotRect.height();
        if (x == plotRect.left()) {
          path.moveTo(x, y);
        } else {
          path.lineTo(x, y);
        }
      }
      p.setRenderHint(QPainter::Antialiasing, true);
      p.setPen(QPen(QColor(80, 210, 170), 2));
      p.drawPath(path);
    }

    p.setPen(QColor(190, 195, 205));
    p.drawText(8, 18, QString("%1 MHz").arg(centerHz_ / 1.0e6, 0, 'f', 6));
  }

  void mousePressEvent(QMouseEvent *event) override {
    if (!onFrequencyClicked) {
      return;
    }
    const int plotHeight = showFft_ ? (showWaterfall_ ? height() / 3 : height()) : height();
    const QRect plotRect = showFft_ ? fftPlotRect(QRect(0, 0, width(), plotHeight)) : rect();
    const double ratio = std::clamp((event->position().x() - plotRect.left()) / std::max(1.0, static_cast<double>(plotRect.width())), 0.0, 1.0);
    onFrequencyClicked(centerHz_ + (ratio - 0.5) * sampleRate_);
  }

private:
  QRect fftPlotRect(const QRect &fftRect) const {
    return fftRect.adjusted(52, 8, -8, -34);
  }

  void drawFftGrid(QPainter &p, const QRect &fftRect) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing, false);

    QFont labelFont = p.font();
    labelFont.setPointSize(8);
    p.setFont(labelFont);

    const QColor gridColor(56, 64, 76);
    const QColor labelColor(176, 184, 196);
    const QRect plotRect = fftPlotRect(fftRect);

    p.setPen(QPen(gridColor, 1));
    p.drawRect(plotRect);

    for (int db = 0; db >= -120; db -= 20) {
      const float norm = (db + 120.0f) / 120.0f;
      const int y = plotRect.bottom() - static_cast<int>(norm * plotRect.height());
      p.setPen(QPen(gridColor, 1));
      p.drawLine(plotRect.left(), y, plotRect.right(), y);
      p.setPen(labelColor);
      p.drawText(4, y + 4, QString("%1").arg(db));
    }

    const int tickCount = width() >= 1100 ? 11 : 9;
    for (int i = 0; i < tickCount; ++i) {
      const double ratio = tickCount == 1 ? 0.0 : static_cast<double>(i) / (tickCount - 1);
      const int x = plotRect.left() + static_cast<int>(ratio * plotRect.width());
      const double hz = centerHz_ + (ratio - 0.5) * sampleRate_;
      p.setPen(QPen(gridColor, 1));
      p.drawLine(x, plotRect.top(), x, plotRect.bottom());
      p.setPen(labelColor);
      const QString label = QString::number(hz / 1.0e6, 'f', 3);
      p.drawText(x - 34, plotRect.bottom() + 8, 68, 14, Qt::AlignCenter, label);
    }

    p.setPen(labelColor);
    p.drawText(4, plotRect.top() - 2, "dBFS");
    p.drawText(plotRect.right() - 48, plotRect.bottom() + 22, 48, 12, Qt::AlignRight | Qt::AlignVCenter, "MHz");
    p.restore();
  }

  void appendWaterfallLine() {
    if (!showWaterfall_ || spectrum_.empty()) {
      return;
    }

    constexpr int waterfallRows = 320;
    const int imageWidth = static_cast<int>(spectrum_.size());
    if (waterfallImage_.width() != imageWidth || waterfallImage_.height() != waterfallRows) {
      waterfallImage_ = QImage(imageWidth, waterfallRows, QImage::Format_RGB32);
      waterfallImage_.fill(QColor(8, 10, 14));
    } else {
      const QImage previous = waterfallImage_.copy(0, 0, imageWidth, waterfallRows - 1);
      QPainter imagePainter(&waterfallImage_);
      imagePainter.drawImage(0, 1, previous);
    }

    for (int x = 0; x < imageWidth; ++x) {
      const float norm = std::clamp((spectrum_[x] + 110.0f) / 80.0f, 0.0f, 1.0f);
      QColor c;
      c.setHsvF(0.67 - norm * 0.67, 0.95, 0.15 + norm * 0.85);
      waterfallImage_.setPixelColor(x, 0, c);
    }
  }

  std::vector<float> spectrum_;
  QImage waterfallImage_;
  double centerHz_ = 0.0;
  double sampleRate_ = 1.0;
  bool showFft_ = true;
  bool showWaterfall_ = true;
};

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
  buildUi();
  refreshDevices();
  loadSettings();
  engine_.start();

  uiTimer_ = new QTimer(this);
  connect(uiTimer_, &QTimer::timeout, this, [this] { updateUi(); });
  uiTimer_->start(refreshRateSpin_->value());
}

MainWindow::~MainWindow() {
  saveSettings();
  engine_.stop();
}

void MainWindow::buildUi() {
  auto *central = new QWidget(this);
  auto *root = new QHBoxLayout(central);
  auto *controls = new QVBoxLayout();
  auto *tabs = new QTabWidget();
  auto *operationTab = new QWidget();
  auto *operationLayout = new QVBoxLayout(operationTab);
  auto *settingsTab = new QWidget();
  auto *settingsLayout = new QVBoxLayout(settingsTab);
  auto *form = new QFormLayout();
  auto *settingsForm = new QFormLayout();
  auto makeSliderControl = [](QDoubleSpinBox *spin, QSlider **sliderOut) {
    auto *container = new QWidget();
    auto *layout = new QHBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *slider = new QSlider(Qt::Horizontal);
    slider->setRange(static_cast<int>(std::round(spin->minimum() * 10.0)), static_cast<int>(std::round(spin->maximum() * 10.0)));
    slider->setSingleStep(1);
    slider->setPageStep(10);
    slider->setValue(static_cast<int>(std::round(spin->value() * 10.0)));
    layout->addWidget(slider, 1);
    layout->addWidget(spin, 0);
    QObject::connect(slider, &QSlider::valueChanged, spin, [spin](int value) {
      spin->setValue(value / 10.0);
    });
    QObject::connect(spin, qOverload<double>(&QDoubleSpinBox::valueChanged), slider, [slider](double value) {
      QSignalBlocker blocker(slider);
      slider->setValue(static_cast<int>(std::round(value * 10.0)));
    });
    *sliderOut = slider;
    return container;
  };
  auto makeGainSliderControl = [](QDoubleSpinBox *spin, QSlider **sliderOut) {
    auto *container = new QWidget();
    auto *layout = new QHBoxLayout(container);
    layout->setContentsMargins(0, 0, 0, 0);
    auto *slider = new QSlider(Qt::Horizontal);
    layout->addWidget(slider, 1);
    layout->addWidget(spin, 0);
    QObject::connect(slider, &QSlider::valueChanged, spin, [spin](int value) {
      spin->setValue(value);
    });
    QObject::connect(spin, qOverload<double>(&QDoubleSpinBox::valueChanged), slider, [slider](double value) {
      QSignalBlocker blocker(slider);
      slider->setValue(static_cast<int>(std::round(value)));
    });
    *sliderOut = slider;
    return container;
  };

  deviceCombo_ = new QComboBox();
  frequencySpin_ = new QDoubleSpinBox();
  setCDecimalLocale(frequencySpin_);
  frequencySpin_->setRange(0.1, 6000.0);
  frequencySpin_->setValue(433.0);
  frequencySpin_->setDecimals(6);
  frequencySpin_->setSuffix(" MHz");

  sampleRateCombo_ = new QComboBox();
  bandwidthCombo_ = new QComboBox();
  gainSpin_ = new QDoubleSpinBox();
  setCDecimalLocale(gainSpin_);
  gainSpin_->setRange(0.0, 80.0);
  gainSpin_->setValue(35.0);
  gainSpin_->setDecimals(1);
  gainSpin_->setSuffix(" dB");

  fftSizeCombo_ = new QComboBox();
  for (int size : {1024, 2048, 4096, 8192}) {
    fftSizeCombo_->addItem(QString::number(size), size);
  }
  fftSizeCombo_->setCurrentText("2048");

  modeCombo_ = new QComboBox();
  modeCombo_->addItems({"AM", "NFM", "WFM", "Auto"});
  modeCombo_->setCurrentText("NFM");

  autoTuneCheck_ = new QCheckBox();
  autoTuneCheck_->setChecked(true);

  detectorThresholdSpin_ = new QDoubleSpinBox();
  setCDecimalLocale(detectorThresholdSpin_);
  detectorThresholdSpin_->setRange(1.0, 60.0);
  detectorThresholdSpin_->setValue(12.0);
  detectorThresholdSpin_->setSuffix(" dB");

  squelchSpin_ = new QDoubleSpinBox();
  setCDecimalLocale(squelchSpin_);
  squelchSpin_->setRange(-120.0, 0.0);
  squelchSpin_->setValue(-55.0);
  squelchSpin_->setSingleStep(0.1);
  squelchSpin_->setDecimals(1);
  squelchSpin_->setSuffix(" dBFS");

  amBandwidthSpin_ = new QDoubleSpinBox();
  setCDecimalLocale(amBandwidthSpin_);
  amBandwidthSpin_->setRange(1.0, 50.0);
  amBandwidthSpin_->setValue(10.0);
  amBandwidthSpin_->setDecimals(1);
  amBandwidthSpin_->setSingleStep(0.1);
  amBandwidthSpin_->setSuffix(" kHz");

  nfmBandwidthSpin_ = new QDoubleSpinBox();
  setCDecimalLocale(nfmBandwidthSpin_);
  nfmBandwidthSpin_->setRange(3.0, 50.0);
  nfmBandwidthSpin_->setValue(12.5);
  nfmBandwidthSpin_->setDecimals(1);
  nfmBandwidthSpin_->setSingleStep(0.1);
  nfmBandwidthSpin_->setSuffix(" kHz");

  wfmBandwidthSpin_ = new QDoubleSpinBox();
  setCDecimalLocale(wfmBandwidthSpin_);
  wfmBandwidthSpin_->setRange(50.0, 300.0);
  wfmBandwidthSpin_->setValue(180.0);
  wfmBandwidthSpin_->setDecimals(1);
  wfmBandwidthSpin_->setSingleStep(0.1);
  wfmBandwidthSpin_->setSuffix(" kHz");

  signalListUpdatesCheck_ = new QCheckBox();
  signalListUpdatesCheck_->setChecked(true);
  showFftCheck_ = new QCheckBox();
  showFftCheck_->setChecked(true);
  showWaterfallCheck_ = new QCheckBox();
  showWaterfallCheck_->setChecked(true);
  refreshRateSpin_ = new QSpinBox();
  refreshRateSpin_->setRange(50, 2000);
  refreshRateSpin_->setSingleStep(50);
  refreshRateSpin_->setValue(100);
  refreshRateSpin_->setSuffix(" ms");

  form->addRow("SDR", deviceCombo_);
  form->addRow("Frequencia central", frequencySpin_);
  form->addRow("Sample rate", sampleRateCombo_);
  form->addRow("Bandwidth", bandwidthCombo_);
  form->addRow("Gain", makeGainSliderControl(gainSpin_, &gainSlider_));
  form->addRow("FFT size", fftSizeCombo_);
  form->addRow("Modo", modeCombo_);
  form->addRow("Auto Tune", autoTuneCheck_);
  form->addRow("Detector", detectorThresholdSpin_);
  form->addRow("Squelch", makeSliderControl(squelchSpin_, &squelchSlider_));
  operationLayout->addLayout(form);

  settingsForm->addRow("BW AM", makeSliderControl(amBandwidthSpin_, &amBandwidthSlider_));
  settingsForm->addRow("BW NFM", makeSliderControl(nfmBandwidthSpin_, &nfmBandwidthSlider_));
  settingsForm->addRow("BW WFM", makeSliderControl(wfmBandwidthSpin_, &wfmBandwidthSlider_));
  settingsForm->addRow("Refresh UI", refreshRateSpin_);
  settingsForm->addRow("Atualizar sinais", signalListUpdatesCheck_);
  settingsForm->addRow("Mostrar FFT", showFftCheck_);
  settingsForm->addRow("Mostrar waterfall", showWaterfallCheck_);
  settingsLayout->addLayout(settingsForm);
  settingsLayout->addStretch(1);

  startButton_ = new QPushButton("Iniciar SDR");
  recordButton_ = new QPushButton("Iniciar gravacao");
  recLabel_ = new QLabel("REC");
  recLabel_->setStyleSheet("QLabel { color: #666; font-weight: 700; }");
  auto *buttons = new QHBoxLayout();
  buttons->addWidget(startButton_);
  buttons->addWidget(recordButton_);
  buttons->addWidget(recLabel_);
  operationLayout->addLayout(buttons);

  signalsList_ = new QListWidget();
  operationLayout->addWidget(new QLabel("Sinais detectados"));
  operationLayout->addWidget(signalsList_, 1);

  demodTable_ = new QTableWidget();
  demodTable_->setColumnCount(8);
  demodTable_->setHorizontalHeaderLabels({"Listen", "MHz", "Sq dBFS", "Vol", "Mode", "SNR", "Pwr", "Open"});
  demodTable_->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
  demodTable_->horizontalHeader()->setStretchLastSection(true);
  demodTable_->verticalHeader()->setVisible(false);
  demodTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
  demodTable_->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed | QAbstractItemView::AnyKeyPressed);
  operationLayout->addWidget(new QLabel("Demoduladores"));
  operationLayout->addWidget(demodTable_, 1);

  logView_ = new QPlainTextEdit();
  logView_->setReadOnly(true);
  operationLayout->addWidget(new QLabel("Log"));
  operationLayout->addWidget(logView_, 1);

  tabs->addTab(operationTab, "Operacao");
  tabs->addTab(settingsTab, "Configuracoes");
  controls->addWidget(tabs, 1);

  spectrumWidget_ = new SpectrumWaterfallWidget();
  spectrumWidget_->setMinimumSize(760, 520);
  spectrumWidget_->onFrequencyClicked = [this](double hz) {
    tuneManualDemod(hz);
  };

  root->addLayout(controls, 0);
  root->addWidget(spectrumWidget_, 1);
  setCentralWidget(central);
  resize(1180, 720);
  setWindowTitle("SDR RF Monitor");

  connect(startButton_, &QPushButton::clicked, this, [this] {
    if (engine_.sdrRunning()) {
      stopSdr();
    } else {
      startSdr();
    }
  });
  connect(deviceCombo_, &QComboBox::currentIndexChanged, this, [this] {
    applyDeviceCapabilities();
    saveSettings();
  });
  connect(recordButton_, &QPushButton::clicked, this, [this] {
    engine_.setRecordingEnabled(!engine_.recordingEnabled());
    recordButton_->setText(engine_.recordingEnabled() ? "Parar gravacao" : "Iniciar gravacao");
    saveSettings();
  });
  connect(frequencySpin_, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double mhz) {
    const auto config = engine_.processingConfig();
    engine_.setCenterAndSampleRate(mhz * 1.0e6, config.sampleRate);
    applyLiveConfig();
    saveSettings();
  });
  connect(sampleRateCombo_, &QComboBox::currentIndexChanged, this, [this] {
    engine_.setCenterAndSampleRate(frequencySpin_->value() * 1.0e6,
                                   comboValue(sampleRateCombo_, engine_.processingConfig().sampleRate));
    applyLiveConfig();
    saveSettings();
  });
  connect(bandwidthCombo_, &QComboBox::currentIndexChanged, this, [this] { applyLiveConfig(); saveSettings(); });
  connect(gainSpin_, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double value) {
    const double snapped = std::round(value / gainStepDb_) * gainStepDb_;
    if (std::abs(snapped - value) > 1.0e-6) {
      QSignalBlocker blocker(gainSpin_);
      gainSpin_->setValue(snapped);
    }
    applyLiveConfig();
    saveSettings();
  });
  connect(fftSizeCombo_, &QComboBox::currentIndexChanged, this, [this] {
    engine_.setFftSize(fftSizeCombo_->currentData().toInt());
    saveSettings();
  });
  connect(modeCombo_, &QComboBox::currentIndexChanged, this, [this] {
    engine_.setMode(static_cast<core::DemodMode>(modeCombo_->currentIndex()));
    updateDemodTable();
    saveSettings();
  });
  connect(autoTuneCheck_, &QCheckBox::toggled, this, [this](bool on) { engine_.setAutoTune(on); saveSettings(); });
  connect(detectorThresholdSpin_, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double v) {
    engine_.setDetectorThreshold(static_cast<float>(v));
    saveSettings();
  });
  connect(squelchSpin_, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this](double v) {
    engine_.setSquelchLevel(static_cast<float>(v));
    saveSettings();
  });
  auto updateDemodBandwidths = [this] {
    engine_.setDemodBandwidths(amBandwidthSpin_->value() * 1000.0,
                               nfmBandwidthSpin_->value() * 1000.0,
                               wfmBandwidthSpin_->value() * 1000.0);
    saveSettings();
  };
  connect(amBandwidthSpin_, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [updateDemodBandwidths](double) { updateDemodBandwidths(); });
  connect(nfmBandwidthSpin_, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [updateDemodBandwidths](double) { updateDemodBandwidths(); });
  connect(wfmBandwidthSpin_, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [updateDemodBandwidths](double) { updateDemodBandwidths(); });
  connect(refreshRateSpin_, qOverload<int>(&QSpinBox::valueChanged), this, [this](int intervalMs) {
    if (uiTimer_) {
      uiTimer_->setInterval(intervalMs);
    }
    saveSettings();
  });
  connect(signalListUpdatesCheck_, &QCheckBox::toggled, this, [this](bool enabled) {
    engine_.setSnapshotCollection(showFftCheck_->isChecked() || showWaterfallCheck_->isChecked(), enabled);
    if (!enabled) {
      signalsList_->clear();
    }
    saveSettings();
  });
  auto updateSpectrumOptions = [this] {
    const bool showFft = showFftCheck_->isChecked();
    const bool showWaterfall = showWaterfallCheck_->isChecked();
    engine_.setSnapshotCollection(showFft || showWaterfall, signalListUpdatesCheck_->isChecked());
    spectrumWidget_->setDisplayOptions(showFft, showWaterfall);
    saveSettings();
  };
  connect(showFftCheck_, &QCheckBox::toggled, this, [updateSpectrumOptions](bool) { updateSpectrumOptions(); });
  connect(showWaterfallCheck_, &QCheckBox::toggled, this, [updateSpectrumOptions](bool) { updateSpectrumOptions(); });
  connect(demodTable_, &QTableWidget::cellChanged, this, [this](int row, int column) { handleDemodTableChanged(row, column); });
}

void MainWindow::refreshDevices() {
  deviceCombo_->clear();
  const auto devices = core::MonitorEngine::enumerateDevices();
  for (const auto &device : devices) {
    deviceCombo_->addItem(QString::fromStdString(device.label), QString::fromStdString(device.args));
  }
  if (devices.empty()) {
    log("Nenhum SDR encontrado via SoapySDR.");
  } else {
    log(QString("%1 SDR(s) detectado(s).").arg(devices.size()));
  }
  applyDeviceCapabilities();
}

void MainWindow::applyDeviceCapabilities() {
  if (deviceCombo_->currentIndex() < 0) {
    return;
  }

  const QString args = deviceCombo_->currentData().toString().toLower();
  const QString label = deviceCombo_->currentText().toLower();
  const QString key = args + " " + label;

  const double currentRate = comboValue(sampleRateCombo_, engine_.processingConfig().sampleRate);
  const double currentBw = comboValue(bandwidthCombo_, currentRate);
  const double currentGain = gainSpin_->value();

  std::vector<double> rates;
  std::vector<double> bandwidths;
  double minFrequencyMHz = 24.0;
  double maxFrequencyMHz = 1766.0;
  double defaultSampleRate = 2.4e6;
  double minGain = 0.0;
  double maxGain = 80.0;
  double defaultGain = 35.0;

  if (key.contains("hackrf")) {
    minFrequencyMHz = 1.0;
    maxFrequencyMHz = 6000.0;
    defaultSampleRate = 10.0e6;
    rates = {2.0e6, 2.5e6, 4.0e6, 5.0e6, 8.0e6, 10.0e6, 12.5e6, 16.0e6, 20.0e6};
    minGain = 0.0;
    maxGain = 76.0;
    defaultGain = 32.0;
    gainStepDb_ = 2.0;
  } else if (key.contains("miri")) {
    minFrequencyMHz = 0.15;
    maxFrequencyMHz = 1900.0;
    defaultSampleRate = 2.4e6;
    rates = {2.048e6, 2.4e6, 3.2e6, 4.0e6, 6.0e6, 8.0e6, 10.0e6};
    minGain = 0.0;
    maxGain = 50.0;
    defaultGain = 35.0;
    gainStepDb_ = 1.0;
  } else if (key.contains("rtl")) {
    minFrequencyMHz = 24.0;
    maxFrequencyMHz = 1766.0;
    defaultSampleRate = 2.4e6;
    rates = {1.024e6, 1.8e6, 2.048e6, 2.4e6, 2.56e6, 2.88e6, 3.2e6};
    minGain = 0.0;
    maxGain = 50.0;
    defaultGain = 35.0;
    gainStepDb_ = 1.0;
  } else {
    minFrequencyMHz = 24.0;
    maxFrequencyMHz = 1766.0;
    defaultSampleRate = 2.4e6;
    rates = {0.25e6, 0.5e6, 1.0e6, 1.024e6, 1.8e6, 2.0e6, 2.048e6, 2.4e6, 2.5e6, 2.56e6, 2.88e6, 3.2e6, 4.0e6, 5.0e6, 6.0e6, 8.0e6, 10.0e6, 12.5e6, 16.0e6, 20.0e6};
    minGain = 0.0;
    maxGain = 80.0;
    defaultGain = 35.0;
    gainStepDb_ = 1.0;
  }

  bandwidths = rates;

  allowedSampleRates_ = rates;
  allowedBandwidths_ = bandwidths;

  {
    QSignalBlocker blocker(frequencySpin_);
    frequencySpin_->setRange(minFrequencyMHz, maxFrequencyMHz);
    if (frequencySpin_->value() < minFrequencyMHz || frequencySpin_->value() > maxFrequencyMHz) {
      frequencySpin_->setValue(std::clamp(433.0, minFrequencyMHz, maxFrequencyMHz));
    }
  }

  fillCombo(sampleRateCombo_, rates, 1.0e6, "MS/s", 3, currentRate > 0.0 ? currentRate : defaultSampleRate);
  fillCombo(bandwidthCombo_, bandwidths, 1.0e6, "MHz", 3, currentBw > 0.0 ? currentBw : defaultSampleRate);
  {
    QSignalBlocker spinBlock(gainSpin_);
    QSignalBlocker sliderBlock(gainSlider_);
    gainSpin_->setRange(minGain, maxGain);
    gainSpin_->setSingleStep(gainStepDb_);
    const double value = currentGain >= minGain && currentGain <= maxGain ? currentGain : defaultGain;
    const double snapped = std::clamp(std::round(value / gainStepDb_) * gainStepDb_, minGain, maxGain);
    gainSpin_->setValue(snapped);
    gainSlider_->setRange(static_cast<int>(std::round(minGain)), static_cast<int>(std::round(maxGain)));
    gainSlider_->setSingleStep(static_cast<int>(std::round(gainStepDb_)));
    gainSlider_->setPageStep(static_cast<int>(std::round(gainStepDb_ * 5.0)));
    gainSlider_->setValue(static_cast<int>(std::round(snapped)));
  }
}

void MainWindow::snapRfControlsToCapabilities() {
  const auto config = engine_.processingConfig();
  setComboByValue(sampleRateCombo_, comboValue(sampleRateCombo_, config.sampleRate));
  setComboByValue(bandwidthCombo_, comboValue(bandwidthCombo_, config.sampleRate));
  gainSpin_->setValue(std::clamp(std::round(gainSpin_->value() / gainStepDb_) * gainStepDb_, gainSpin_->minimum(), gainSpin_->maximum()));
}

void MainWindow::startSdr() {
  if (deviceCombo_->currentIndex() < 0) {
    log("Nenhum device selecionado.");
    return;
  }
  applyDeviceCapabilities();
  snapRfControlsToCapabilities();

  sdr::DeviceConfig cfg;
  cfg.args = deviceCombo_->currentData().toString().toStdString();
  cfg.centerFrequency = frequencySpin_->value() * 1.0e6;
  cfg.sampleRate = comboValue(sampleRateCombo_, engine_.processingConfig().sampleRate);
  cfg.bandwidth = comboValue(bandwidthCombo_, cfg.sampleRate);
  cfg.gain = gainSpin_->value();

  if (engine_.startSdr(cfg, deviceCombo_->currentText().toStdString())) {
    startButton_->setText("Parar SDR");
    log("Captura SDR iniciada.");
  } else {
    log(QString("Falha ao iniciar SDR: %1").arg(QString::fromStdString(engine_.lastSdrError())));
  }
}

void MainWindow::stopSdr() {
  engine_.stopSdr();
  startButton_->setText("Iniciar SDR");
  log("Captura SDR parada.");
}

void MainWindow::applyLiveConfig() {
  snapRfControlsToCapabilities();
  const double center = frequencySpin_->value() * 1.0e6;
  const double rate = comboValue(sampleRateCombo_, engine_.processingConfig().sampleRate);
  const double bandwidth = comboValue(bandwidthCombo_, rate);

  sdr::DeviceConfig cfg;
  cfg.args = deviceCombo_->currentData().toString().toStdString();
  cfg.centerFrequency = center;
  cfg.sampleRate = rate;
  cfg.bandwidth = bandwidth;
  cfg.gain = gainSpin_->value();

  if (!engine_.updateSdrConfig(cfg)) {
    log(QString("Falha ao atualizar SDR: %1").arg(QString::fromStdString(engine_.lastSdrError())));
  }
}

void MainWindow::tuneManualDemod(double frequencyHz) {
  const auto config = engine_.processingConfig();
  frequencyHz = std::clamp(frequencyHz, config.centerHz - config.sampleRate * 0.5,
                           config.centerHz + config.sampleRate * 0.5);
  engine_.tuneManualDemod(frequencyHz);
  autoTuneCheck_->setChecked(false);

  updateDemodTable();
  saveSettings();
  log(QString("Sintonia manual: %1 MHz").arg(frequencyHz / 1.0e6, 0, 'f', 6));
}

void MainWindow::handleDemodTableChanged(int row, int column) {
  if (updatingDemodTable_ || row < 0) {
    return;
  }

  auto *idItem = demodTable_->item(row, kDemodColFrequency);
  if (!idItem) {
    return;
  }
  const int id = idItem->data(Qt::UserRole).toInt();

  auto configs = engine_.demodConfigs();
  auto it = std::find_if(configs.begin(), configs.end(), [&](const core::DemodConfig &cfg) {
    return cfg.id == id;
  });
  if (it == configs.end()) {
    return;
  }
  if (column == kDemodColEnabled) {
    auto *item = demodTable_->item(row, column);
    engine_.selectDemod(item && item->checkState() == Qt::Checked ? it->id : 0);
  } else if (column == kDemodColFrequency) {
    it->frequencyHz = demodTable_->item(row, column)->text().toDouble() * 1.0e6;
    it->manualFrequency = true;
    engine_.updateDemodConfig(*it);
  } else if (column == kDemodColSquelch) {
    it->squelchDb = static_cast<float>(demodTable_->item(row, column)->text().toDouble());
    engine_.updateDemodConfig(*it);
  } else if (column == kDemodColVolume) {
    it->volume = std::clamp(static_cast<float>(demodTable_->item(row, column)->text().toDouble()), 0.0f, 4.0f);
    engine_.updateDemodConfig(*it);
  }
  saveSettings();
}

void MainWindow::loadSettings() {
  QSettings settings("sdr-rf-monitor", "sdr-rf-monitor");

  frequencySpin_->setValue(settings.value("rf/frequency_mhz", frequencySpin_->value()).toDouble());
  setComboByValue(sampleRateCombo_, settings.value("rf/sample_rate_hz", comboValue(sampleRateCombo_, 2.4e6)).toDouble());
  setComboByValue(bandwidthCombo_, settings.value("rf/bandwidth_hz", comboValue(bandwidthCombo_, 2.4e6)).toDouble());
  gainSpin_->setValue(settings.value("rf/gain_db", gainSpin_->value()).toDouble());

  const int fftIndex = fftSizeCombo_->findData(settings.value("dsp/fft_size", fftSizeCombo_->currentData()).toInt());
  if (fftIndex >= 0) {
    fftSizeCombo_->setCurrentIndex(fftIndex);
  }
  modeCombo_->setCurrentIndex(std::clamp(settings.value("dsp/mode", modeCombo_->currentIndex()).toInt(), 0, modeCombo_->count() - 1));
  autoTuneCheck_->setChecked(settings.value("dsp/autotune", autoTuneCheck_->isChecked()).toBool());
  detectorThresholdSpin_->setValue(settings.value("dsp/detector_threshold_db", detectorThresholdSpin_->value()).toDouble());
  squelchSpin_->setValue(settings.value("dsp/squelch_dbfs", squelchSpin_->value()).toDouble());
  amBandwidthSpin_->setValue(settings.value("dsp/am_bw_khz", amBandwidthSpin_->value()).toDouble());
  nfmBandwidthSpin_->setValue(settings.value("dsp/nfm_bw_khz", nfmBandwidthSpin_->value()).toDouble());
  wfmBandwidthSpin_->setValue(settings.value("dsp/wfm_bw_khz", wfmBandwidthSpin_->value()).toDouble());
  refreshRateSpin_->setValue(settings.value("ui/refresh_ms", refreshRateSpin_->value()).toInt());
  signalListUpdatesCheck_->setChecked(settings.value("ui/update_signal_list", true).toBool());
  showFftCheck_->setChecked(settings.value("ui/show_fft", true).toBool());
  showWaterfallCheck_->setChecked(settings.value("ui/show_waterfall", true).toBool());
  spectrumWidget_->setDisplayOptions(showFftCheck_->isChecked(), showWaterfallCheck_->isChecked());

  core::ProcessingConfig processing;
  processing.centerHz = frequencySpin_->value() * 1.0e6;
  processing.sampleRate = comboValue(sampleRateCombo_, 2.4e6);
  processing.fftSize = fftSizeCombo_->currentData().toInt();
  processing.mode = static_cast<core::DemodMode>(modeCombo_->currentIndex());
  processing.autoTune = autoTuneCheck_->isChecked();
  processing.detectorThresholdDb = static_cast<float>(detectorThresholdSpin_->value());
  processing.squelchLevelDb = static_cast<float>(squelchSpin_->value());
  processing.amBandwidthHz = amBandwidthSpin_->value() * 1000.0;
  processing.nfmBandwidthHz = nfmBandwidthSpin_->value() * 1000.0;
  processing.wfmBandwidthHz = wfmBandwidthSpin_->value() * 1000.0;
  processing.collectSpectrum = showFftCheck_->isChecked() || showWaterfallCheck_->isChecked();
  processing.collectSignals = signalListUpdatesCheck_->isChecked();
  engine_.setProcessingConfig(processing);

  std::vector<core::DemodConfig> demods;
  const int count = settings.beginReadArray("demods");
  for (int i = 0; i < count; ++i) {
    settings.setArrayIndex(i);
    core::DemodConfig cfg;
    cfg.id = settings.value("id", i + 1).toInt();
    cfg.enabled = true;
    cfg.frequencyHz = settings.value("frequency_hz", 0.0).toDouble();
    cfg.squelchDb = settings.value("squelch_db", processing.squelchLevelDb).toFloat();
    cfg.volume = settings.value("volume", 1.0).toFloat();
    cfg.manualFrequency = settings.value("manual_frequency", true).toBool();
    if (cfg.frequencyHz > 0.0) {
      demods.push_back(cfg);
    }
  }
  settings.endArray();
  engine_.replaceDemodConfigs(std::move(demods), settings.value("demods/selected_listen_id", 0).toInt());
}

void MainWindow::saveSettings() {
  if (!frequencySpin_) {
    return;
  }

  QSettings settings("sdr-rf-monitor", "sdr-rf-monitor");
  const auto processing = engine_.processingConfig();
  settings.setValue("rf/frequency_mhz", frequencySpin_->value());
  settings.setValue("rf/sample_rate_hz", comboValue(sampleRateCombo_, processing.sampleRate));
  settings.setValue("rf/bandwidth_hz", comboValue(bandwidthCombo_, processing.sampleRate));
  settings.setValue("rf/gain_db", gainSpin_->value());
  settings.setValue("dsp/fft_size", fftSizeCombo_->currentData().toInt());
  settings.setValue("dsp/mode", modeCombo_->currentIndex());
  settings.setValue("dsp/autotune", autoTuneCheck_->isChecked());
  settings.setValue("dsp/detector_threshold_db", detectorThresholdSpin_->value());
  settings.setValue("dsp/squelch_dbfs", squelchSpin_->value());
  settings.setValue("dsp/am_bw_khz", amBandwidthSpin_->value());
  settings.setValue("dsp/nfm_bw_khz", nfmBandwidthSpin_->value());
  settings.setValue("dsp/wfm_bw_khz", wfmBandwidthSpin_->value());
  settings.setValue("ui/refresh_ms", refreshRateSpin_->value());
  settings.setValue("ui/update_signal_list", signalListUpdatesCheck_->isChecked());
  settings.setValue("ui/show_fft", showFftCheck_->isChecked());
  settings.setValue("ui/show_waterfall", showWaterfallCheck_->isChecked());
  settings.setValue("demods/selected_listen_id", engine_.selectedDemodId());

  const auto configs = engine_.demodConfigs();
  settings.beginWriteArray("demods");
  for (int i = 0; i < static_cast<int>(configs.size()); ++i) {
    settings.setArrayIndex(i);
    settings.setValue("id", configs[i].id);
    settings.setValue("enabled", true);
    settings.setValue("frequency_hz", configs[i].frequencyHz);
    settings.setValue("squelch_db", configs[i].squelchDb);
    settings.setValue("volume", configs[i].volume);
    settings.setValue("manual_frequency", configs[i].manualFrequency);
  }
  settings.endArray();
}

void MainWindow::updateDemodTable() {
  const auto configs = engine_.demodConfigs();
  const auto statuses = engine_.demodStatuses();

  updatingDemodTable_ = true;
  QSignalBlocker blocker(demodTable_);
  demodTable_->setRowCount(static_cast<int>(configs.size()));
  for (int row = 0; row < static_cast<int>(configs.size()); ++row) {
    const auto &cfg = configs[row];
    auto statusIt = std::find_if(statuses.begin(), statuses.end(), [&](const core::DemodStatus &status) {
      return status.id == cfg.id;
    });

    auto setItem = [&](int column, const QString &text, bool editable) {
      auto *item = demodTable_->item(row, column);
      const bool isNew = item == nullptr;
      if (!item) {
        item = new QTableWidgetItem();
        demodTable_->setItem(row, column, item);
      }
      item->setData(Qt::UserRole, cfg.id);
      const bool userMayBeEditing = demodTable_->hasFocus() && demodTable_->currentRow() == row;
      if (isNew || !editable || !userMayBeEditing) {
        item->setText(text);
      }
      Qt::ItemFlags flags = Qt::ItemIsSelectable | Qt::ItemIsEnabled;
      if (editable) {
        flags |= Qt::ItemIsEditable;
      }
      item->setFlags(flags);
      return item;
    };

    auto *enabled = setItem(kDemodColEnabled, "", false);
    enabled->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
    enabled->setCheckState(engine_.selectedDemodId() == cfg.id ? Qt::Checked : Qt::Unchecked);

    setItem(kDemodColFrequency, QString::number(cfg.frequencyHz / 1.0e6, 'f', 6), true);
    setItem(kDemodColSquelch, QString::number(cfg.squelchDb, 'f', 1), true);
    setItem(kDemodColVolume, QString::number(cfg.volume, 'f', 2), true);
    setItem(kDemodColMode, statusIt != statuses.end() ? QString::fromStdString(statusIt->mode) : modeCombo_->currentText(), false);
    setItem(kDemodColSnr, statusIt != statuses.end() ? QString::number(statusIt->snrDb, 'f', 1) : "-", false);
    setItem(kDemodColPower, statusIt != statuses.end() ? QString::number(statusIt->powerDb, 'f', 1) : "-", false);
    setItem(kDemodColOpen, statusIt != statuses.end() && statusIt->open ? "OPEN" : "", false);
  }
  updatingDemodTable_ = false;
}

void MainWindow::updateUi() {
  auto snapshot = engine_.snapshot();
  const bool updateSpectrum = showFftCheck_->isChecked() || showWaterfallCheck_->isChecked();
  const bool updateSignals = signalListUpdatesCheck_->isChecked();
  const QString recStyle = snapshot.recordingActive
    ? "QLabel { color: #d01818; font-weight: 900; }"
    : "QLabel { color: #666; font-weight: 700; }";
  if (snapshot.frame == renderedFrame_) {
    recLabel_->setStyleSheet(recStyle);
    return;
  }
  renderedFrame_ = snapshot.frame;

  if (updateSpectrum) {
    spectrumWidget_->setData(std::move(snapshot.spectrum), snapshot.centerHz, snapshot.sampleRate);
  }
  if (updateSignals) {
    signalsList_->clear();
    for (const auto &signal : snapshot.detectedSignals) {
      signalsList_->addItem(QString("%1 MHz | BW %2 kHz | SNR %3 dB | PWR %4 dBFS")
        .arg(signal.frequencyHz / 1.0e6, 0, 'f', 6)
        .arg(signal.bandwidthHz / 1.0e3, 0, 'f', 1)
        .arg(signal.snrDb, 0, 'f', 1)
        .arg(signal.powerDb, 0, 'f', 1));
    }
  }
  updateDemodTable();
  recLabel_->setStyleSheet(recStyle);
}

void MainWindow::log(const QString &message) {
  logView_->appendPlainText(message);
}

QString MainWindow::modeText() const {
  return modeCombo_->currentText();
}

} // namespace ui
