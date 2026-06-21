#pragma once

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <vector>

namespace common {

template <typename T>
class RingBuffer {
public:
  explicit RingBuffer(std::size_t capacity) : data_(capacity) {}

  void push(const T *items, std::size_t count) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (std::size_t i = 0; i < count; ++i) {
      data_[write_] = items[i];
      write_ = (write_ + 1) % data_.size();
      if (size_ == data_.size()) {
        read_ = (read_ + 1) % data_.size();
      } else {
        ++size_;
      }
    }
    cv_.notify_all();
  }

  std::size_t pop(std::vector<T> &out, std::size_t maxCount) {
    std::lock_guard<std::mutex> lock(mutex_);
    const std::size_t count = std::min(maxCount, size_);
    out.resize(count);
    for (std::size_t i = 0; i < count; ++i) {
      out[i] = data_[read_];
      read_ = (read_ + 1) % data_.size();
    }
    size_ -= count;
    return count;
  }

  std::size_t waitPop(std::vector<T> &out, std::size_t maxCount, int timeoutMs) {
    std::unique_lock<std::mutex> lock(mutex_);
    cv_.wait_for(lock, std::chrono::milliseconds(timeoutMs), [&] { return size_ > 0; });
    const std::size_t count = std::min(maxCount, size_);
    out.resize(count);
    for (std::size_t i = 0; i < count; ++i) {
      out[i] = data_[read_];
      read_ = (read_ + 1) % data_.size();
    }
    size_ -= count;
    return count;
  }

  std::size_t size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return size_;
  }

  void clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    read_ = 0;
    write_ = 0;
    size_ = 0;
  }

private:
  std::vector<T> data_;
  mutable std::mutex mutex_;
  std::condition_variable cv_;
  std::size_t read_ = 0;
  std::size_t write_ = 0;
  std::size_t size_ = 0;
};

} // namespace common
