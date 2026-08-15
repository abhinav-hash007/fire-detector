#pragma once

#include <string>

namespace firedet {

struct Config {
  std::string video_source = "0";

  int width = 640;
  int height = 480;
  int fps = 30;

  int max_processing_width = 640;

  int min_area = 250;
  int max_area = 1000000;

  int required_frames = 5;

  bool require_motion = true;

  int hsv_saturation_min = 120;
  int hsv_value_min = 120;

  int motion_threshold = 12;

  bool headless = false;

  std::string alarm_on_command;
  std::string alarm_off_command;

  int alarm_repeat_ms = 2000;

  bool silent = false;
};

}  // namespace firedet
