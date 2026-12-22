#pragma once

#include <vector>

#include "GuidanceCamera.h"
#include "RoutePath.h"

namespace rnmbn {

struct Maneuver {
  LatLng coordinate;
  double expectedDistance = 0;
  double angle = 0;
  bool isArrival = false;
};

class ManeuverTrack {
 public:
  ManeuverTrack() = default;
  ManeuverTrack(const RoutePath& path, const std::vector<Maneuver>& maneuvers);
  CameraGuidance guidanceAt(double routeDistance) const;

 private:
  struct Entry {
    double distance;
    double angle;
    bool isArrival;
  };
  std::vector<Entry> entries_;
};

}
