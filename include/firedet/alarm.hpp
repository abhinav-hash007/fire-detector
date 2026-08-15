#pragma once

#include <chrono>

#include "config.hpp"

namespace firedet {

class Alarm {
 public:
  explicit Alarm(const Config& config);

  void update(bool fire);

 private:
  void trigger();
  void stop();

  Config config_;

  bool active_ = false;

  std::chrono::steady_clock::time_point last_trigger_{};
};

}  // namespace firedet
