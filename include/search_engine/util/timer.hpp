#pragma once

#include <chrono>

namespace search_engine {

class Timer {
public:
  Timer() : start_(std::chrono::steady_clock::now()) {}

  template <typename Duration = std::chrono::milliseconds> Duration elapsed() const {
    return std::chrono::duration_cast<Duration>(std::chrono::steady_clock::now() - start_);
  }

private:
  std::chrono::steady_clock::time_point start_;
};

} // namespace search_engine
