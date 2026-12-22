#pragma once

#include <cstddef>
#include <limits>
#include <vector>

#include "RoutePath.h"

namespace rnmbn {

struct Intersection {
  LatLng coordinate;
  double stepStart = 0;
  double stepLength = 0;
  int control = 0;
};

struct TrafficControl {
  LatLng coordinate;
  double distance = 0;
  int kind = 0;
};

class TrafficControlTrack {
 public:
  TrafficControlTrack() = default;
  TrafficControlTrack(const RoutePath& path, const std::vector<Intersection>& intersections);
  const std::vector<TrafficControl>& controls() const { return controls_; }
  std::size_t passedAt(double routeDistance) const;

 private:
  void add(const TrafficControl& control);

  std::vector<TrafficControl> controls_;
  double lastSignal_ = -std::numeric_limits<double>::infinity();
};

}
