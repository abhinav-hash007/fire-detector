cmake_minimum_required(VERSION 3.22)
project(fire_detector VERSION 1.0.0 LANGUAGES CXX)

set(FIRE_DETECTOR_CXX_STANDARD 17 CACHE STRING "C++ standard to use")
set_property(CACHE FIRE_DETECTOR_CXX_STANDARD PROPERTY STRINGS 17 20 23 26)

set(CMAKE_CXX_STANDARD ${FIRE_DETECTOR_CXX_STANDARD})
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

add_compile_options(-Wall -Wextra -Wpedantic)

find_package(OpenCV REQUIRED COMPONENTS core imgproc video imgcodecs highgui)
find_package(Threads REQUIRED)

include(FetchContent)

FetchContent_Declare(
  spdlog
  URL https://github.com/gabime/spdlog/archive/refs/tags/v1.14.1.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_Declare(
  CLI11
  URL https://github.com/CLIUtils/CLI11/archive/refs/tags/v2.4.2.tar.gz
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)

FetchContent_MakeAvailable(spdlog CLI11)

add_executable(fire_detector
  src/main.cpp
  src/video_source.cpp
  src/fire_detector.cpp
  src/alarm.cpp
)

target_include_directories(fire_detector PRIVATE include)

target_link_libraries(fire_detector PRIVATE
  ${OpenCV_LIBS}
  spdlog::spdlog
  CLI11::CLI11
  Threads::Threads
)

install(TARGETS fire_detector RUNTIME DESTINATION bin)
