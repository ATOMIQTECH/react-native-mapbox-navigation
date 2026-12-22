#pragma once

#include <optional>

#include "VehicleMotion.h"

namespace rnmbn {

struct CameraInsets {
  double top = 0;
  double left = 0;
  double bottom = 0;
  double right = 0;
};

struct CameraViewport {
  double width = 0;
  double height = 0;
  CameraInsets insets;
};

struct CameraGuidance {
  double distanceToManeuver = -1;
  double maneuverAngle = 0;
  double distanceToNextManeuver = -1;
  bool isFinalApproach = false;
};

struct CameraOverrides {
  std::optional<double> pitch;
  std::optional<double> zoom;
};

struct CameraFrame {
  LatLng center;
  double zoom = 0;
  double pitch = 0;
  double bearing = 0;
  CameraInsets padding;
  bool valid = false;
};

double metersPerPoint(double zoom, double latitude);

class GuidanceCamera {
 public:
  CameraFrame advance(const VehiclePose& pose, const CameraGuidance& guidance,
                      const CameraViewport& viewport, const CameraOverrides& overrides,
                      double now);
  CameraFrame overview(const VehiclePose& pose, const MapArea& area,
                       const CameraViewport& viewport, const CameraOverrides& overrides,
                       double now);
  void startFrom(const CameraFrame& current);
  void reset();

 private:
  struct Target {
    LatLng center;
    double zoom = 0;
    double pitch = 0;
    double bearing = 0;
    CameraInsets padding;
  };

  struct Spring {
    double value = 0;
    double rate = 0;
    void advance(double target, double stiffness, double elapsed);
  };

  CameraFrame glide(const Target& target, double now);
  double targetLookahead(const VehiclePose& pose, const CameraGuidance& guidance);
  double targetPitch(const CameraGuidance& guidance) const;
  double sidewaysSpan(const CameraGuidance& guidance) const;

  Spring zoom_;
  Spring pitch_;
  Spring bearing_;
  Spring paddingTop_;
  Spring paddingBottom_;
  Spring paddingLeft_;
  Spring paddingRight_;
  Meters centerOffset_;
  LatLng entryCenter_;
  double clock_ = 0;
  double entryStart_ = 0;
  bool started_ = false;
  bool entering_ = false;
  bool framingManeuver_ = false;
};

}
