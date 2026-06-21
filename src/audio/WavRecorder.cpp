#include "audio/WavRecorder.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <sstream>

namespace audio {

WavRecorder::~WavRecorder() {
  stop();
}

bool WavRecorder::start(const RecordingMetadata &metadata) {
  stop();
  std::lock_guard<std::mutex> lock(mutex_);
  metadata_ = metadata;
  path_ = makeBasePath(metadata) + ".wav";
  std::filesystem::create_directories("recordings");
  file_.open(path_, std::ios::binary);
  if (!file_) {
    return false;
  }
  writeHeader(0);
  samplesWritten_ = 0;
  pcmBuffer_.clear();
  snrSum_ = 0.0;
  snrCount_ = 0;
  while (!queue_.empty()) {
    queue_.pop();
  }
  accepting_ = true;
  running_ = true;
  worker_ = std::thread(&WavRecorder::workerLoop, this);
  return true;
}

void WavRecorder::write(const std::vector<float> &samples, float snrDb) {
  if (samples.empty()) {
    return;
  }

  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!accepting_) {
      return;
    }
    queue_.push(PendingBlock{samples, snrDb});
    while (queue_.size() > 128) {
      queue_.pop();
    }
  }
  cv_.notify_one();
}

void WavRecorder::stop() {
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!accepting_ && !running_ && !file_) {
      return;
    }
    accepting_ = false;
    running_ = false;
  }
  cv_.notify_one();
  if (worker_.joinable()) {
    worker_.join();
  }

  std::lock_guard<std::mutex> lock(mutex_);
  if (!file_) {
    return;
  }

  flushPcmBuffer();

  const std::uint32_t sampleRate = metadata_.sampleRate > 0.0 ? static_cast<std::uint32_t>(metadata_.sampleRate) : 24000;
  if (samplesWritten_ < sampleRate / 10) {
    file_.close();
    std::filesystem::remove(path_);
    return;
  }

  const std::uint32_t dataBytes = samplesWritten_ * sizeof(std::int16_t);
  file_.seekp(0);
  writeHeader(dataBytes);
  file_.close();

  metadata_.averageSnrDb = snrCount_ > 0 ? static_cast<float>(snrSum_ / snrCount_) : 0.0f;
  std::ofstream json(path_.substr(0, path_.size() - 4) + ".json");
  json << "{\n"
       << "  \"frequency_hz\": " << metadata_.frequencyHz << ",\n"
       << "  \"mode\": \"" << metadata_.mode << "\",\n"
       << "  \"sample_rate\": " << metadata_.sampleRate << ",\n"
       << "  \"device\": \"" << metadata_.device << "\",\n"
       << "  \"average_snr_db\": " << metadata_.averageSnrDb << "\n"
       << "}\n";
}

bool WavRecorder::recording() const {
  std::lock_guard<std::mutex> lock(mutex_);
  return accepting_;
}

void WavRecorder::workerLoop() {
  while (true) {
    PendingBlock block;
    {
      std::unique_lock<std::mutex> lock(mutex_);
      cv_.wait(lock, [&] { return !running_ || !queue_.empty(); });
      if (queue_.empty()) {
        if (!running_) {
          break;
        }
        continue;
      }
      block = std::move(queue_.front());
      queue_.pop();
    }
    writeBlock(block.samples, block.snrDb);
  }

  while (true) {
    PendingBlock block;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      if (queue_.empty()) {
        break;
      }
      block = std::move(queue_.front());
      queue_.pop();
    }
    writeBlock(block.samples, block.snrDb);
  }
}

void WavRecorder::writeBlock(const std::vector<float> &samples, float snrDb) {
  std::lock_guard<std::mutex> lock(mutex_);
  if (!file_ || samples.empty()) {
    return;
  }

  for (const float sample : samples) {
    pcmBuffer_.push_back(static_cast<std::int16_t>(std::clamp(sample, -1.0f, 1.0f) * 32767.0f));
  }
  if (pcmBuffer_.size() >= 4096) {
    flushPcmBuffer();
  }
  snrSum_ += snrDb;
  ++snrCount_;
}

void WavRecorder::flushPcmBuffer() {
  if (!file_ || pcmBuffer_.empty()) {
    return;
  }

  file_.write(reinterpret_cast<const char *>(pcmBuffer_.data()), static_cast<std::streamsize>(pcmBuffer_.size() * sizeof(std::int16_t)));
  samplesWritten_ += static_cast<std::uint32_t>(pcmBuffer_.size());
  pcmBuffer_.clear();
}

void WavRecorder::writeHeader(std::uint32_t dataBytes) {
  const std::uint32_t sampleRate = metadata_.sampleRate > 0.0 ? static_cast<std::uint32_t>(metadata_.sampleRate) : 24000;
  const std::uint16_t channels = 1;
  const std::uint16_t bitsPerSample = 16;
  const std::uint32_t byteRate = sampleRate * channels * bitsPerSample / 8;
  const std::uint16_t blockAlign = channels * bitsPerSample / 8;
  const std::uint32_t riffSize = 36 + dataBytes;

  file_.write("RIFF", 4);
  file_.write(reinterpret_cast<const char *>(&riffSize), 4);
  file_.write("WAVEfmt ", 8);
  const std::uint32_t fmtSize = 16;
  const std::uint16_t audioFormat = 1;
  file_.write(reinterpret_cast<const char *>(&fmtSize), 4);
  file_.write(reinterpret_cast<const char *>(&audioFormat), 2);
  file_.write(reinterpret_cast<const char *>(&channels), 2);
  file_.write(reinterpret_cast<const char *>(&sampleRate), 4);
  file_.write(reinterpret_cast<const char *>(&byteRate), 4);
  file_.write(reinterpret_cast<const char *>(&blockAlign), 2);
  file_.write(reinterpret_cast<const char *>(&bitsPerSample), 2);
  file_.write("data", 4);
  file_.write(reinterpret_cast<const char *>(&dataBytes), 4);
}

std::string WavRecorder::makeBasePath(const RecordingMetadata &metadata) const {
  const auto now = std::chrono::system_clock::now();
  const auto t = std::chrono::system_clock::to_time_t(now);
  std::tm tm{};
  localtime_r(&t, &tm);
  std::ostringstream out;
  out << "recordings/" << std::put_time(&tm, "%F_%H-%M-%S")
      << "_freq-" << std::fixed << std::setprecision(3) << (metadata.frequencyHz / 1.0e6)
      << "MHz_" << metadata.mode
      << "_snr-" << std::setprecision(1) << metadata.averageSnrDb << "dB";
  return out.str();
}

} // namespace audio
