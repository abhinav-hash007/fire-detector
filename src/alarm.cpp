#include "firedet/alarm.hpp"

#include <spdlog/spdlog.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

namespace firedet {

namespace {

// Built-in two-tone siren generated as a small WAV at startup so the
// alarm makes sound out of the box with zero configuration.
constexpr char kDefaultAlarmWavPath[] = "/tmp/firedet_alarm.wav";
constexpr double kPi = 3.14159265358979323846;

bool WriteDefaultAlarmWav(const std::string& path) {
  const std::int32_t sample_rate = 22050;
  const double seconds = 1.2;
  const std::int32_t total_samples =
      static_cast<std::int32_t>(static_cast<double>(sample_rate) * seconds);

  std::vector<std::int16_t> samples;
  samples.reserve(static_cast<std::size_t>(total_samples));

  for (std::int32_t i = 0; i < total_samples; ++i) {
    const double t = static_cast<double>(i) / static_cast<double>(sample_rate);
    const double freq =
        (static_cast<std::int32_t>(t / 0.15) % 2 == 0) ? 950.0 : 640.0;
    const double value = std::sin(2.0 * kPi * freq * t) * 0.6;
    samples.push_back(static_cast<std::int16_t>(value * 32767.0));
  }

  std::ofstream out(path, std::ios::binary);
  if (!out) {
    return false;
  }

  // Minimal PCM WAV header (little-endian, mono, 16-bit).
  const std::int16_t audio_format = 1;
  const std::int16_t num_channels = 1;
  const std::int16_t bits_per_sample = 16;
  const std::int16_t block_align =
      static_cast<std::int16_t>(num_channels * bits_per_sample / 8);
  const std::int32_t byte_rate = sample_rate * block_align;
  const std::int32_t fmt_size = 16;
  const std::uint32_t data_size =
      static_cast<std::uint32_t>(samples.size()) *
      static_cast<std::uint32_t>(sizeof(std::int16_t));
  const std::uint32_t riff_size = 36u + data_size;

  out.write("RIFF", 4);
  out.write(reinterpret_cast<const char*>(&riff_size), 4);
  out.write("WAVE", 4);

  out.write("fmt ", 4);
  out.write(reinterpret_cast<const char*>(&fmt_size), 4);
  out.write(reinterpret_cast<const char*>(&audio_format), 2);
  out.write(reinterpret_cast<const char*>(&num_channels), 2);
  out.write(reinterpret_cast<const char*>(&sample_rate), 4);
  out.write(reinterpret_cast<const char*>(&byte_rate), 4);
  out.write(reinterpret_cast<const char*>(&block_align), 2);
  out.write(reinterpret_cast<const char*>(&bits_per_sample), 2);

  out.write("data", 4);
  out.write(reinterpret_cast<const char*>(&data_size), 4);
  out.write(reinterpret_cast<const char*>(samples.data()),
            static_cast<std::streamsize>(data_size));

  return out.good();
}

}  // namespace

Alarm::Alarm(const Config& config) : config_(config) {
  if (config_.alarm_on_command.empty() && !config_.silent) {
    if (WriteDefaultAlarmWav(kDefaultAlarmWavPath)) {
      config_.alarm_on_command =
          std::string("paplay ") + kDefaultAlarmWavPath +
          " || aplay -q " + kDefaultAlarmWavPath;
      spdlog::info(
          "Using built-in default alarm siren (override: --alarm-on, disable: --silent)");
    } else {
      spdlog::warn("Failed to create default alarm sound at {}",
                   kDefaultAlarmWavPath);
    }
  }
}

void Alarm::update(bool fire) {
  const auto now = std::chrono::steady_clock::now();

  if (fire) {
    const int repeat_ms = std::max(0, config_.alarm_repeat_ms);

    const bool first_activation = !active_;

    const bool repeat_due =
        repeat_ms > 0 &&
        now - last_trigger_ >= std::chrono::milliseconds(repeat_ms);

    if (first_activation || repeat_due) {
      trigger();
      last_trigger_ = now;
      active_ = true;
    }
  } else if (active_) {
    stop();
    active_ = false;
  }
}

void Alarm::trigger() {
  spdlog::critical("FIRE ALARM ACTIVATED");

  std::cout << '\a' << std::flush;

  if (!config_.alarm_on_command.empty()) {
    const std::string command =
        config_.alarm_on_command + " >/dev/null 2>&1 &";

    const int status = std::system(command.c_str());

    if (status != 0) {
      spdlog::warn("Alarm command returned non-zero status: {}", status);
    }
  }
}

void Alarm::stop() {
  spdlog::info("Fire cleared; deactivating alarm");

  if (!config_.alarm_off_command.empty()) {
    const std::string command =
        config_.alarm_off_command + " >/dev/null 2>&1 &";

    const int status = std::system(command.c_str());

    if (status != 0) {
      spdlog::warn("Alarm stop command returned non-zero status: {}", status);
    }
  }
}

}  // namespace firedet
