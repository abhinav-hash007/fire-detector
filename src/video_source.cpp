#include "firedet/video_source.hpp"

#include <spdlog/spdlog.h>

#include <exception>
#include <string>

namespace firedet {

VideoSource::VideoSource(const Config& config) : config_(config) {}

VideoSource::~VideoSource() {
  release();
}

bool VideoSource::open() {
  release();

  if (config_.video_source.empty()) {
    spdlog::error("Video source is empty");
    return false;
  }

  try {
    const bool numeric =
        config_.video_source.find_first_not_of("0123456789") ==
        std::string::npos;

    if (numeric) {
      const int index = std::stoi(config_.video_source);

      capture_.open(index, cv::CAP_V4L2);

      if (!capture_.isOpened()) {
        capture_.open(index);
      }
    } else {
      capture_.open(config_.video_source);
    }
  } catch (const std::exception& exception) {
    spdlog::error(
        "Failed to parse video source '{}': {}",
        config_.video_source,
        exception.what());
    return false;
  }

  if (!capture_.isOpened()) {
    spdlog::error("Failed to open video source '{}'", config_.video_source);
    return false;
  }

  capture_.set(cv::CAP_PROP_FRAME_WIDTH, config_.width);
  capture_.set(cv::CAP_PROP_FRAME_HEIGHT, config_.height);
  capture_.set(cv::CAP_PROP_FPS, config_.fps);

  return true;
}

bool VideoSource::read(cv::Mat& frame) {
  if (!capture_.isOpened()) {
    return false;
  }

  if (!capture_.read(frame) || frame.empty()) {
    return false;
  }

  return true;
}

void VideoSource::release() {
  if (capture_.isOpened()) {
    capture_.release();
  }
}

}  // namespace firedet
