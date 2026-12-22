#include "RedrawGate.h"

#include <algorithm>
#include <cmath>

namespace rnmbn {

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kVisiblePixels = 0.5;
constexpr double kVehicleRadius = 40.0;
constexpr double kVisibleMeters = 0.02;
constexpr double kVisibleTurn = 0.2;

double turn(double from, double to) { return std::abs(wrapDegrees(to - from)) * kPi / 180.0; }

double widest(const CameraInsets& from, const CameraInsets& to) {
  return std::max({std::abs(to.top - from.top), std::abs(to.left - from.left),
                   std::abs(to.bottom - from.bottom), std::abs(to.right - from.right)});
}
}

bool RedrawGate::admits(const VehiclePose& pose, const CameraFrame& camera, const Screen& screen) {
  if (!isVisible(pose, camera, screen)) return false;
  pose_ = pose;
  camera_ = camera;
  return true;
}

bool RedrawGate::isVisible(const VehiclePose& pose, const CameraFrame& camera,
                           const Screen& screen) const {
  if (!pose_.valid || pose_.onRoute != pose.onRoute || camera_.valid != camera.valid) return true;
  const Meters driven = metersBetween(pose_.coordinate, pose.coordinate);
  if (!screen.followsCamera || !camera.valid) {
    return lengthOf(driven) > kVisibleMeters ||
           turn(pose_.heading, pose.heading) > kVisibleTurn * kPi / 180.0;
  }
  const Meters panned = metersBetween(camera_.center, camera.center);
  const double ground = lengthOf(panned) +
                        lengthOf({driven.east - panned.east, driven.north - panned.north});
  const double rotated = turn(camera_.bearing, camera.bearing);
  const double steered = std::abs(turn(pose_.heading, pose.heading) - rotated);
  const double tilted = turn(camera_.pitch, camera.pitch);
  const double zoomed = std::abs(std::exp2(camera.zoom - camera_.zoom) - 1);
  const double points = ground / metersPerPoint(camera.zoom, camera.center.latitude) +
                        (rotated + tilted + zoomed) * screen.height + steered * kVehicleRadius +
                        widest(camera_.padding, camera.padding);
  return points * screen.pixelRatio >= kVisiblePixels;
}

}
