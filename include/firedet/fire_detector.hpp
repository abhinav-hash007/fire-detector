#pragma once

#include <opencv2/core.hpp>

#include "firedet/config.hpp"

namespace firedet {

struct Detection {
  bool fire = false;
  double area = 0.0;
  cv::Rect box;
  double score = 0.0;
};

class FireDetector {
 public:
  explicit FireDetector(const Config& config);

  Detection process(const cv::Mat& frame);

 private:
  Config config_;

  cv::Mat previous_gray_;

  int consecutive_fire_frames_ = 0;
  int consecutive_clear_frames_ = 0;
};

}  // namespace firedet
