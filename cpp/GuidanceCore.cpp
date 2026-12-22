#include "GuidanceCore.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "GuidanceCamera.h"
#include "ManeuverTrack.h"
#include "RedrawGate.h"
#include "TrafficControlTrack.h"
#include "VehicleMotion.h"

struct RNMBNGuidance {
  rnmbn::VehicleMotion motion;
  rnmbn::ManeuverTrack maneuvers;
  rnmbn::TrafficControlTrack trafficControls;
  rnmbn::GuidanceCamera camera;
  rnmbn::RedrawGate redraw;
};

namespace {
RNMBNTrafficControl exported(const rnmbn::TrafficControl &control, double from) {
  return {control.coordinate.latitude, control.coordinate.longitude, control.distance - from,
          static_cast<RNMBNTrafficControlKind>(control.kind)};
}
}

RNMBNGuidance *rnmbn_guidance_create(void) { return new RNMBNGuidance(); }

void rnmbn_guidance_destroy(RNMBNGuidance *guidance) { delete guidance; }

void rnmbn_guidance_reset(RNMBNGuidance *guidance) {
  if (guidance != nullptr) *guidance = RNMBNGuidance();
}

void rnmbn_guidance_set_route(RNMBNGuidance *guidance, const double *latitudeLongitudePairs,
                              size_t pointCount, const RNMBNManeuver *maneuvers,
                              size_t maneuverCount, const RNMBNIntersection *intersections,
                              size_t intersectionCount) {
  if (guidance == nullptr) return;
  std::vector<rnmbn::LatLng> points;
  points.reserve(pointCount);
  for (size_t index = 0; index < pointCount; ++index) {
    points.push_back({latitudeLongitudePairs[index * 2], latitudeLongitudePairs[index * 2 + 1]});
  }
  std::vector<rnmbn::Maneuver> steps;
  steps.reserve(maneuverCount);
  for (size_t index = 0; index < maneuverCount; ++index) {
    const RNMBNManeuver &step = maneuvers[index];
    steps.push_back(
        {{step.latitude, step.longitude}, step.expectedDistance, step.angle, step.isArrival});
  }
  rnmbn::RoutePath path(points);
  guidance->maneuvers = rnmbn::ManeuverTrack(path, steps);
  std::vector<rnmbn::Intersection> junctions;
  junctions.reserve(intersectionCount);
  for (size_t index = 0; index < intersectionCount; ++index) {
    const RNMBNIntersection &junction = intersections[index];
    junctions.push_back({{junction.latitude, junction.longitude},
                         junction.stepStart,
                         junction.stepLength,
                         junction.control});
  }
  guidance->trafficControls = rnmbn::TrafficControlTrack(path, junctions);
  guidance->motion.setRoute(std::move(path));
}

size_t rnmbn_guidance_traffic_controls(const RNMBNGuidance *guidance, RNMBNTrafficControl *output,
                                       size_t capacity) {
  if (guidance == nullptr) return 0;
  const std::vector<rnmbn::TrafficControl> &controls = guidance->trafficControls.controls();
  for (size_t index = 0; index < std::min(capacity, controls.size()); ++index) {
    output[index] = exported(controls[index], 0);
  }
  return controls.size();
}

bool rnmbn_guidance_next_traffic_control(const RNMBNGuidance *guidance,
                                         RNMBNTrafficControl *output) {
  if (guidance == nullptr) return false;
  const std::optional<double> at = guidance->motion.matchedDistance();
  if (!at) return false;
  const std::vector<rnmbn::TrafficControl> &controls = guidance->trafficControls.controls();
  const size_t next = guidance->trafficControls.passedAt(*at);
  if (next >= controls.size()) return false;
  *output = exported(controls[next], *at);
  return true;
}

void rnmbn_guidance_add_fix(RNMBNGuidance *guidance, RNMBNFix fix) {
  if (guidance == nullptr) return;
  const bool hasHeading = std::isfinite(fix.heading) && fix.heading >= 0;
  guidance->motion.addFix({{fix.latitude, fix.longitude},
                           fix.speed,
                           hasHeading ? fix.heading : 0,
                           hasHeading,
                           fix.timestamp});
}

void rnmbn_guidance_start_camera(RNMBNGuidance *guidance, RNMBNCamera current) {
  if (guidance == nullptr) return;
  const double sum = current.latitude + current.longitude + current.zoom + current.pitch +
                     current.bearing + current.paddingTop + current.paddingLeft +
                     current.paddingBottom + current.paddingRight;
  if (!std::isfinite(sum)) return;
  guidance->camera.startFrom(
      {{current.latitude, current.longitude},
       current.zoom,
       current.pitch,
       current.bearing,
       {current.paddingTop, current.paddingLeft, current.paddingBottom, current.paddingRight},
       true});
}

RNMBNFrame rnmbn_guidance_advance(RNMBNGuidance *guidance, RNMBNViewport viewport, double now) {
  RNMBNFrame frame = {};
  if (guidance == nullptr) return frame;
  const rnmbn::VehiclePose pose = guidance->motion.advance(now);
  if (!pose.valid) return frame;

  frame.latitude = pose.coordinate.latitude;
  frame.longitude = pose.coordinate.longitude;
  frame.heading = pose.heading;
  frame.speed = pose.speed;
  frame.routeDistance = pose.routeDistance;
  frame.routeFraction = guidance->motion.path().drawnFractionAt(pose.routeDistance);
  frame.passedTrafficControls = guidance->trafficControls.passedAt(pose.routeDistance);
  frame.onRoute = pose.onRoute;
  frame.hasVehicle = true;

  rnmbn::CameraOverrides overrides;
  if (std::isfinite(viewport.pitchOverride)) overrides.pitch = viewport.pitchOverride;
  if (std::isfinite(viewport.zoomOverride)) overrides.zoom = viewport.zoomOverride;
  const rnmbn::CameraViewport view{
      viewport.width,
      viewport.height,
      {viewport.insetTop, viewport.insetLeft, viewport.insetBottom, viewport.insetRight}};
  rnmbn::CameraFrame camera;
  if (viewport.overview) {
    const rnmbn::RoutePath &path = guidance->motion.path();
    const rnmbn::MapArea area = path.empty() ? rnmbn::MapArea::around(pose.coordinate)
                                             : path.areaFrom(guidance->motion.coveredDistance());
    camera = guidance->camera.overview(pose, area, view, overrides, now);
  } else {
    const rnmbn::CameraGuidance steps =
        pose.onRoute ? guidance->maneuvers.guidanceAt(pose.routeDistance) : rnmbn::CameraGuidance();
    camera = guidance->camera.advance(pose, steps, view, overrides, now);
  }
  frame.hasCamera = camera.valid;
  frame.needsDraw = guidance->redraw.admits(
      pose, camera, {viewport.height, viewport.pixelRatio, viewport.followsCamera});
  frame.camera = {camera.center.latitude, camera.center.longitude, camera.zoom,
                  camera.pitch,           camera.bearing,          camera.padding.top,
                  camera.padding.left,    camera.padding.bottom,   camera.padding.right};
  return frame;
}
