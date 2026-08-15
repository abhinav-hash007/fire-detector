#include "firedet/fire_detector.hpp"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <vector>

namespace firedet {

FireDetector::FireDetector(const Config& config) : config_(config) {}

Detection FireDetector::process(const cv::Mat& frame) {
  Detection result;

  if (frame.empty()) {
    return result;
  }

  cv::Mat source;

  if (frame.depth() != CV_8U) {
    frame.convertTo(source, CV_8U);
  } else {
    source = frame;
  }

  cv::Mat bgr;

  if (source.channels() == 1) {
    cv::cvtColor(source, bgr, cv::COLOR_GRAY2BGR);
  } else if (source.channels() == 3) {
    bgr = source;
  } else if (source.channels() == 4) {
    cv::cvtColor(source, bgr, cv::COLOR_BGRA2BGR);
  } else {
    return result;
  }

  double scale = 1.0;
  cv::Mat scaled;

  if (config_.max_processing_width > 0 &&
      bgr.cols > config_.max_processing_width) {
    scale = static_cast<double>(config_.max_processing_width) /
            static_cast<double>(bgr.cols);

    cv::resize(bgr, scaled, cv::Size(), scale, scale, cv::INTER_AREA);
  } else {
    scaled = bgr;
  }

  cv::Mat blurred;
  cv::medianBlur(scaled, blurred, 3);

  cv::Mat gray;
  cv::cvtColor(blurred, gray, cv::COLOR_BGR2GRAY);

  cv::Mat hsv;
  cv::cvtColor(blurred, hsv, cv::COLOR_BGR2HSV);

  cv::Mat mask_hsv_a;
  cv::Mat mask_hsv_b;
  cv::Mat mask_hsv;

  const cv::Scalar hsv_min_a(
      0,
      config_.hsv_saturation_min,
      config_.hsv_value_min);

  const cv::Scalar hsv_max_a(30, 255, 255);

  const cv::Scalar hsv_min_b(
      160,
      config_.hsv_saturation_min,
      config_.hsv_value_min);

  const cv::Scalar hsv_max_b(180, 255, 255);

  cv::inRange(hsv, hsv_min_a, hsv_max_a, mask_hsv_a);
  cv::inRange(hsv, hsv_min_b, hsv_max_b, mask_hsv_b);
  cv::bitwise_or(mask_hsv_a, mask_hsv_b, mask_hsv);

  cv::Mat ycrcb;
  cv::cvtColor(blurred, ycrcb, cv::COLOR_BGR2YCrCb);

  cv::Mat mask_ycrcb;
  cv::inRange(
      ycrcb,
      cv::Scalar(0, 140, 80),
      cv::Scalar(255, 200, 125),
      mask_ycrcb);

  cv::Mat color_mask;
  cv::bitwise_or(mask_hsv, mask_ycrcb, color_mask);

  cv::Mat mask;

  if (previous_gray_.empty() ||
      previous_gray_.size() != gray.size() ||
      previous_gray_.type() != gray.type()) {
    previous_gray_ = gray.clone();
    mask = color_mask;
  } else {
    cv::Mat diff;
    cv::absdiff(gray, previous_gray_, diff);

    previous_gray_ = gray.clone();

    cv::Mat motion_mask;
    cv::threshold(
        diff,
        motion_mask,
        config_.motion_threshold,
        255,
        cv::THRESH_BINARY);

    if (config_.require_motion) {
      cv::bitwise_and(color_mask, motion_mask, mask);
    } else {
      mask = color_mask;
    }
  }

  const cv::Mat kernel =
      cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(5, 5));

  cv::morphologyEx(mask, mask, cv::MORPH_OPEN, kernel);
  cv::morphologyEx(mask, mask, cv::MORPH_CLOSE, kernel);

  std::vector<std::vector<cv::Point>> contours;
  cv::findContours(
      mask,
      contours,
      cv::RETR_EXTERNAL,
      cv::CHAIN_APPROX_SIMPLE);

  double best_area = 0.0;
  cv::Rect best_box;

  for (const auto& contour : contours) {
    const double area = cv::contourArea(contour);

    if (area < static_cast<double>(config_.min_area) ||
        area > static_cast<double>(config_.max_area)) {
      continue;
    }

    const cv::Rect box = cv::boundingRect(contour);

    const double aspect_ratio =
        static_cast<double>(box.width) /
        static_cast<double>(std::max(1, box.height));

    if (aspect_ratio < 0.05 || aspect_ratio > 20.0) {
      continue;
    }

    if (area > best_area) {
      best_area = area;
      best_box = box;
    }
  }

  const bool candidate =
      best_area >= static_cast<double>(config_.min_area);

  const int required_frames = std::max(1, config_.required_frames);
  const int clear_tolerance = std::max(2, required_frames / 2);

  if (candidate) {
    ++consecutive_fire_frames_;
    consecutive_clear_frames_ = 0;
  } else {
    ++consecutive_clear_frames_;

    if (consecutive_clear_frames_ > clear_tolerance) {
      consecutive_fire_frames_ = 0;
    }
  }

  if (candidate && scale > 0.0) {
    const double inverse_scale = 1.0 / scale;

    result.box = cv::Rect(
        static_cast<int>(best_box.x * inverse_scale),
        static_cast<int>(best_box.y * inverse_scale),
        static_cast<int>(best_box.width * inverse_scale),
        static_cast<int>(best_box.height * inverse_scale));
  }

  result.fire = consecutive_fire_frames_ >= required_frames;
  result.area = best_area;

  const double score_denominator =
      std::max(1.0, static_cast<double>(config_.min_area) * 10.0);

  result.score = std::min(1.0, best_area / score_denominator);

  return result;
}

}  // namespace firedet
