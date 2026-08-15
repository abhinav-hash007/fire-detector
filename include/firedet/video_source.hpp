#pragma once

#include <opencv2/videoio.hpp>

#include "firedet/config.hpp"

namespace firedet {

class VideoSource {
 public:
  explicit VideoSource(const Config& config);
  ~VideoSource();

  VideoSource(const VideoSource&) = delete;
  VideoSource& operator=(const VideoSource&) = delete;

  bool open();
  bool read(cv::Mat& frame);
  void release();

 private:
  Config config_;
  cv::VideoCapture capture_;
};

}  // namespace firedet
