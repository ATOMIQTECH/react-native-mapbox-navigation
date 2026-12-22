#include "ManeuverTrack.h"

#include <algorithm>

namespace rnmbn {

namespace {
constexpr double kSearchWindow = 150.0;
constexpr double kSearchShare = 0.02;
constexpr double kMaximumOffset = 30.0;
constexpr double kPassedMargin = 5.0;
constexpr double kFinalApproachDistance = 150.0;
}

ManeuverTrack::ManeuverTrack(const RoutePath& path, const std::vector<Maneuver>& maneuvers) {
  if (path.empty()) return;
  double previous = 0;
  double previousExpected = 0;
  for (const Maneuver& maneuver : maneuvers) {
    const double stretch = std::max(0.0, maneuver.expectedDistance - previousExpected);
    const double expected = std::min(path.length(), previous + stretch);
    const double window = std::max(kSearchWindow, stretch * kSearchShare);
    const RoutePath::Projection projection =
        path.projectNear(maneuver.coordinate, expected, std::min(window, stretch + 1), window);
    const bool found = projection.offset <= kMaximumOffset;
    previous = std::max(previous, found ? projection.distance : expected);
    previousExpected = maneuver.expectedDistance;
    entries_.push_back({previous, wrapDegrees(maneuver.angle), maneuver.isArrival});
  }
}

CameraGuidance ManeuverTrack::guidanceAt(double routeDistance) const {
  const auto upcoming =
      std::find_if(entries_.begin(), entries_.end(), [routeDistance](const Entry& entry) {
        return entry.isArrival ? entry.distance >= routeDistance
                               : entry.distance > routeDistance - kPassedMargin;
      });
  if (upcoming == entries_.end()) return {};
  CameraGuidance guidance;
  guidance.distanceToManeuver = std::max(0.0, upcoming->distance - routeDistance);
  guidance.maneuverAngle = upcoming->angle;
  guidance.isFinalApproach =
      upcoming->isArrival && guidance.distanceToManeuver < kFinalApproachDistance;
  const auto following = std::next(upcoming);
  if (following != entries_.end()) {
    guidance.distanceToNextManeuver = following->distance - upcoming->distance;
  }
  return guidance;
}

}
