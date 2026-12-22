#include "TrafficControlTrack.h"

#include <algorithm>

namespace rnmbn {

namespace {
constexpr double kSearchWindow = 150.0;
constexpr double kSearchShare = 0.02;
constexpr double kExactOffset = 3.0;
constexpr double kMaximumOffset = 30.0;
constexpr double kSameJunction = 45.0;
constexpr double kGovernedBySignal = 15.0;
constexpr int kSignal = 1;
constexpr std::ptrdiff_t kKinds = 4;
}

TrafficControlTrack::TrafficControlTrack(const RoutePath& path,
                                         const std::vector<Intersection>& intersections) {
  if (path.empty()) return;
  double anchor = 0;
  double anchorExpected = 0;
  double previous = 0;
  for (std::size_t index = 0; index < intersections.size(); ++index) {
    const Intersection& intersection = intersections[index];
    const bool startsStep = index == 0 || intersection.stepStart != anchorExpected;
    RoutePath::Projection match;
    if (startsStep) {
      const double stretch = std::max(0.0, intersection.stepStart - anchorExpected);
      const double expected = std::min(path.length(), anchor + stretch);
      const double window = std::max(kSearchWindow, stretch * kSearchShare);
      match = path.projectNear(intersection.coordinate, expected, std::min(window, stretch + 1), window);
      if (match.offset > kMaximumOffset) match.distance = expected;
      anchor = std::max(anchor, match.distance);
      anchorExpected = intersection.stepStart;
    } else {
      const double window = std::max(kSearchWindow, intersection.stepLength * kSearchShare);
      const double limit = anchor + intersection.stepLength + window;
      match = path.firstNear(intersection.coordinate, previous, limit, kExactOffset);
      if (match.offset > kExactOffset) {
        match = path.projectNear(intersection.coordinate, previous, 0, limit - previous);
      }
    }
    if (match.offset > kMaximumOffset) continue;
    previous = std::max(previous, match.distance);
    if (intersection.control == 0) continue;
    add({intersection.coordinate, previous, intersection.control});
  }
}

void TrafficControlTrack::add(const TrafficControl& control) {
  if (control.kind == kSignal) {
    lastSignal_ = control.distance;
    while (!controls_.empty() && controls_.back().kind != kSignal &&
           control.distance - controls_.back().distance < kGovernedBySignal) {
      controls_.pop_back();
    }
  } else if (control.distance - lastSignal_ < kGovernedBySignal) {
    return;
  }
  const bool repeats = std::any_of(controls_.rbegin(), controls_.rbegin() + std::min<std::ptrdiff_t>(controls_.size(), kKinds),
                                   [&control](const TrafficControl& known) {
                                     return known.kind == control.kind &&
                                            control.distance - known.distance < kSameJunction;
                                   });
  if (!repeats) controls_.push_back(control);
}

std::size_t TrafficControlTrack::passedAt(double routeDistance) const {
  const auto ahead = std::upper_bound(
      controls_.begin(), controls_.end(), routeDistance,
      [](double distance, const TrafficControl& control) { return distance < control.distance; });
  return static_cast<std::size_t>(std::distance(controls_.begin(), ahead));
}

}
