# Fire Detector

A Linux C++ utility that watches a camera feed and sounds an alarm when it detects flame-like regions.

This project uses a normal camera and OpenCV-based color/brightness checks. It is not connected to smoke, heat, or certified fire sensors.

> This is not a certified fire alarm system and should not be used as the only safety system.

## Features

- Works with webcam, video file, or RTSP stream
- Sounds an alarm when fire-like regions are detected
- Automatically generates a local alarm sound if no custom sound is provided
- Optional GUI overlay
- Simple command-line configuration
- Linux-focused C++17 project

## Tested On

- Ubuntu 24.04
- Zorin OS
- GCC
- OpenCV 4.x

## Dependencies

Install required packages:

```bash
sudo apt update
sudo apt install build-essential cmake pkg-config libopencv-dev libspdlog-dev libfmt-dev

``` for alarm sound support
sudo apt install alsa-utils ffmpeg
sudo apt install mpv pulseaudio-utils

```build
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/fire_detector

```common commands
--camera <index>            Camera index, default 0
--file <path-or-url>        Video file or stream URL
--min-area <fraction>       Minimum detected fire area
--alarm-command <command>   Alarm sound command
--alarm-wav <path>          Custom alarm WAV file
--no-gui                    Run without OpenCV window
--help                      Show all options
