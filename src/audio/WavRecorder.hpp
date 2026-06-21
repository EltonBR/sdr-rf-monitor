#pragma once

#include <cstdint>
#include <condition_variable>
#include <fstream>
#include <mutex>
#include <queue>
#include <string>
#include <thread>
#include <vector>

namespace audio {

struct RecordingMetadata {
  double frequencyHz = 0.0;
  std::string mode;
  double sampleRate = 0.0;
  std::string device;
  float averageSnrDb = 0.0f;
};

class WavRecorder {
public:
  ~WavRecorder();
  bool start(const RecordingMetadata &metadata);
  void write(const std::vector<float> &samples, float snrDb);
  void stop();
  bool recording() const;

private:
  struct PendingBlock {
    std::vector<float> samples;
    float snrDb = 0.0f;
  };

  void workerLoop();
  void writeBlock(const std::vector<float> &samples, float snrDb);
  void writeHeader(std::uint32_t dataBytes);
  void flushPcmBuffer();
  std::string makeBasePath(const RecordingMetadata &metadata) const;

  mutable std::mutex mutex_;
  std::condition_variable cv_;
  std::queue<PendingBlock> queue_;
  std::thread worker_;
  bool running_ = false;
  bool accepting_ = false;

  std::ofstream file_;
  RecordingMetadata metadata_;
  std::string path_;
  std::vector<std::int16_t> pcmBuffer_;
  std::uint32_t samplesWritten_ = 0;
  double snrSum_ = 0.0;
  int snrCount_ = 0;
};

} // namespace audio
