cmake_minimum_required(VERSION 3.22)
project(rnmbnguidance CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CORE_DIR "${CMAKE_SOURCE_DIR}/../cpp")

add_library(rnmbnguidance SHARED
  "${CORE_DIR}/RoutePath.cpp"
  "${CORE_DIR}/VehicleMotion.cpp"
  "${CORE_DIR}/GuidanceCamera.cpp"
  "${CORE_DIR}/ManeuverTrack.cpp"
  "${CORE_DIR}/TrafficControlTrack.cpp"
  "${CORE_DIR}/RedrawGate.cpp"
  "${CORE_DIR}/GuidanceCore.cpp"
  "src/main/cpp/GuidanceJni.cpp")

target_include_directories(rnmbnguidance PRIVATE "${CORE_DIR}")
target_compile_options(rnmbnguidance PRIVATE -Wall -Wextra -fvisibility=hidden)
target_link_options(rnmbnguidance PRIVATE "-Wl,-z,max-page-size=16384")
