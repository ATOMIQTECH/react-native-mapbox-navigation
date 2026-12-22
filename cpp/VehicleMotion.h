#pragma once

#include <optional>

#include "RoutePath.h"

namespace rnmbn {

struct VehicleFix {
  LatLng coordinate;
  double speed = 0;
  double heading = 0;
  bool hasHeading = false;
  double timestamp = 0;
};

struct VehiclePose {
  LatLng coordinate;
  double heading = 0;
  double speed = 0;
  double routeDistance = 0;
  bool onRoute = false;
  bool valid = false;
};

class VehicleMotion {
 public:
  void setRoute(RoutePath path);
  void addFix(const VehicleFix& fix);
  VehiclePose advance(double now);
  void reset();
  const VehiclePose& pose() const { return pose_; }
  const RoutePath& path() const { return path_; }
  std::optional<double> matchedDistance() const;
  double coveredDistance() const { return onRoute_ ? travel_ : matchedTravel_; }

 private:
  struct Target {
    double travel;
    double speed;
    double acceleration;
  };

  void step(double now, double elapsed);
  RoutePath::Projection match(const VehicleFix& fix, std::optional<double> direction,
                              double predicted);
  double settledAt(double distance);
  static std::optional<double> directionOf(const VehicleFix& fix);
  void rebase(bool onRoute, double routeDistance, LatLng freeAnchor);
  LatLng basePosition() const;
  double baseHeading() const;
  double extrapolatedTravel(double now) const;
  double extrapolatedSpeed(double now) const;
  bool isBetweenFixes(double now) const;
  Target targetAt(double now) const;

  RoutePath path_;
  VehicleFix fix_;
  VehiclePose pose_;
  LatLng freeAnchor_;
  Meters blend_;
  Meters blendRate_;
  Meters velocity_;
  double fixTravel_ = 0;
  double matchedTravel_ = 0;
  double previousTravel_ = 0;
  double entrySpeed_ = 0;
  double exitSpeed_ = 0;
  double previousTimestamp_ = 0;
  double acceleration_ = 0;
  double travel_ = 0;
  double speed_ = 0;
  double heading_ = 0;
  double headingRate_ = 0;
  double clock_ = 0;
  int wrongWayFixes_ = 0;
  int standingFixes_ = 0;
  int strayFixes_ = 0;
  bool hasFix_ = false;
  bool hasClock_ = false;
  bool onRoute_ = false;
  bool hasPrevious_ = false;
};

}
