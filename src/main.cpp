#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <exception>
#include <string>
#include <thread>

#include <CLI/CLI.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>
#include <spdlog/spdlog.h>

#include "firedet/alarm.hpp"
#include "firedet/config.hpp"
#include "firedet/fire_detector.hpp"
#include "firedet/video_source.hpp"

static std::atomic<bool> g_running{true};

extern "C" void firedet_signal_handler(int) {
  g_running.store(false);
}

int main(int argc, char** argv) {
  try {
    firedet::Config config;

    CLI::App app{"Industrial Linux fire detector using a normal camera"};

    app.set_config("--config", "", "INI configuration file");

    app.add_option(
           "-s,--source",
           config.video_source,
           "Camera index, /dev/videoN path, RTSP URL, or video file")
        ->capture_default_str();

    app.add_option("--width", config.width, "Requested capture width")
        ->check(CLI::PositiveNumber)
        ->capture_default_str();

    app.add_option("--height", config.height, "Requested capture height")
        ->check(CLI::PositiveNumber)
        ->capture_default_str();

    app.add_option("--fps", config.fps, "Requested capture frame rate")
        ->check(CLI::PositiveNumber)
        ->capture_default_str();

    app.add_option(
           "--max-processing-width",
           config.max_processing_width,
           "Processing width; frames wider than this are downscaled")
        ->check(CLI::PositiveNumber)
        ->capture_default_str();

    app.add_option(
           "--min-area",
           config.min_area,
           "Minimum fire contour area in pixels")
        ->check(CLI::NonNegativeNumber)
        ->capture_default_str();

    app.add_option(
           "--max-area",
           config.max_area,
           "Maximum fire contour area in pixels")
        ->check(CLI::PositiveNumber)
        ->capture_default_str();

    app.add_option(
           "--required-frames",
           config.required_frames,
           "Consecutive positive frames before fire state is set")
        ->check(CLI::PositiveNumber)
        ->capture_default_str();

    app.add_option(
           "--hsv-saturation-min",
           config.hsv_saturation_min,
           "Minimum HSV saturation for fire color")
        ->check(CLI::Range(0, 255))
        ->capture_default_str();

    app.add_option(
           "--hsv-value-min",
           config.hsv_value_min,
           "Minimum HSV value/brightness for fire color")
        ->check(CLI::Range(0, 255))
        ->capture_default_str();

    app.add_option(
           "--motion-threshold",
           config.motion_threshold,
           "Frame-difference threshold for flicker/motion")
        ->check(CLI::Range(0, 255))
        ->capture_default_str();

    int require_motion = config.require_motion ? 1 : 0;

    app.add_option(
           "--require-motion",
           require_motion,
           "Require motion/flicker: 1=enabled, 0=disabled")
        ->check(CLI::Range(0, 1))
        ->capture_default_str();

    bool no_require_motion = false;
    app.add_flag(
        "--no-require-motion",
        no_require_motion,
        "Shortcut for --require-motion 0");

    app.add_flag("--headless", config.headless, "Run without GUI");

    app.add_flag("--silent", config.silent, "Disable the built-in default alarm sound");

    app.add_option(
        "--alarm-on",
        config.alarm_on_command,
        "Shell command executed when alarm activates");

    app.add_option(
        "--alarm-off",
        config.alarm_off_command,
        "Shell command executed when alarm clears");

    app.add_option(
           "--alarm-repeat-ms",
           config.alarm_repeat_ms,
           "Repeat alarm command interval in milliseconds; 0 means do not repeat")
        ->check(CLI::NonNegativeNumber)
        ->capture_default_str();

    CLI11_PARSE(app, argc, argv);

    if (no_require_motion) {
      require_motion = 0;
    }

    config.require_motion = require_motion != 0;

    if (config.min_area >= config.max_area) {
      spdlog::critical("min-area must be less than max-area");
      return 1;
    }

    spdlog::set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] %v");
    spdlog::set_level(spdlog::level::info);

    const char* display_env = std::getenv("DISPLAY");
    const char* wayland_env = std::getenv("WAYLAND_DISPLAY");

    const bool has_graphical_session =
        (display_env != nullptr && !std::string(display_env).empty()) ||
        (wayland_env != nullptr && !std::string(wayland_env).empty());

    if (!config.headless && !has_graphical_session) {
      spdlog::warn("No graphical session detected; forcing headless mode");
      config.headless = true;
    }

    std::signal(SIGINT, firedet_signal_handler);
    std::signal(SIGTERM, firedet_signal_handler);

    firedet::VideoSource source(config);

    if (!source.open()) {
      spdlog::critical(
          "Unable to open camera/video source '{}'",
          config.video_source);
      return 1;
    }

    firedet::FireDetector detector(config);
    firedet::Alarm alarm(config);

    spdlog::info(
        "Fire detector started: source={}, headless={}, require_motion={}",
        config.video_source,
        config.headless,
        config.require_motion);

    bool previous_fire_state = false;
    int read_failures = 0;

    while (g_running.load()) {
      cv::Mat frame;

      if (!source.read(frame)) {
        ++read_failures;

        if (read_failures == 1 || read_failures % 10 == 0) {
          spdlog::warn(
              "Failed to read frame from '{}' (failure count={})",
              config.video_source,
              read_failures);
        }

        source.release();

        std::this_thread::sleep_for(std::chrono::milliseconds(500));

        if (!source.open()) {
          if (read_failures >= 20) {
            spdlog::critical("Video source is unavailable; exiting");
            return 2;
          }
        } else {
          read_failures = 0;
        }

        continue;
      }

      read_failures = 0;

      const firedet::Detection detection = detector.process(frame);

      alarm.update(detection.fire);

      if (detection.fire && !previous_fire_state) {
        spdlog::critical(
            "Fire detected: area={:.1f}, score={:.2f}",
            detection.area,
            detection.score);
      } else if (!detection.fire && previous_fire_state) {
        spdlog::info("Fire cleared");
      }

      previous_fire_state = detection.fire;

      if (!config.headless) {
        cv::Mat display = frame.clone();

        const cv::Scalar color =
            detection.fire ? cv::Scalar(0, 0, 255) : cv::Scalar(0, 200, 0);

        const std::string status = detection.fire ? "FIRE" : "OK";

        if (detection.area > 0.0) {
          const cv::Rect bounds(0, 0, display.cols, display.rows);
          const cv::Rect safe_box = detection.box & bounds;

          if (safe_box.width > 0 && safe_box.height > 0) {
            cv::rectangle(display, safe_box, color, 2);
          }
        }

        cv::putText(
            display,
            status,
            cv::Point(12, 30),
            cv::FONT_HERSHEY_SIMPLEX,
            0.9,
            color,
            2);

        cv::imshow("fire_detector", display);

        const int key = cv::waitKey(1) & 0xFF;

        if (key == 27 || key == 'q') {
          g_running.store(false);
        }
      } else {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
      }
    }

    alarm.update(false);
    source.release();

    if (!config.headless) {
      cv::destroyAllWindows();
    }

    return 0;
  } catch (const std::exception& exception) {
    spdlog::critical("Fatal error: {}", exception.what());
    return 1;
  }
}
