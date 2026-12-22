#include "../GuidanceCamera.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "Check.h"

using namespace rnmbn;

namespace {
constexpr double kFrame = 1.0 / 60;
const LatLng kPlace{-1.9441, 30.0619};
const CameraViewport kPhone{393, 852, {180, 0, 120, 0}};

VehiclePose poseAt(double speed, double heading = 0, LatLng at = kPlace) {
  return {at, heading, speed, 0, true, true};
}

CameraFrame settle(GuidanceCamera& camera, const VehiclePose& pose, const CameraGuidance& guidance,
                   double from, double seconds = 8, const CameraOverrides& overrides = {}) {
  CameraFrame frame;
  for (double t = 0; t <= seconds; t += kFrame) {
    frame = camera.advance(pose, guidance, kPhone, overrides, from + t);
  }
  return frame;
}

double screenPointsAbovePuck(const CameraFrame& frame, double metersAhead) {
  const double scale =
      std::cos(frame.center.latitude * M_PI / 180) * 40075016.686 / (512 * std::exp2(frame.zoom));
  const double ground = metersAhead / scale;
  const double pitch = frame.pitch * M_PI / 180;
  const double camera = 1.5 * kPhone.height;
  return camera * ground * std::cos(pitch) / (camera + ground * std::sin(pitch));
}

double screenPointsBesidePuck(const CameraFrame& frame, double metersAhead, double metersAside) {
  const double scale =
      std::cos(frame.center.latitude * M_PI / 180) * 40075016.686 / (512 * std::exp2(frame.zoom));
  const double camera = 1.5 * kPhone.height;
  return metersAside / scale * camera /
         (camera + metersAhead / scale * std::sin(frame.pitch * M_PI / 180));
}

struct ScreenPoint {
  double x;
  double y;
};

ScreenPoint flatScreenPoint(const CameraFrame& frame, LatLng place) {
  const double scale =
      std::cos(frame.center.latitude * M_PI / 180) * 40075016.686 / (512 * std::exp2(frame.zoom));
  const Meters offset = metersBetween(frame.center, place);
  const CameraInsets& inset = frame.padding;
  return {inset.left + (kPhone.width - inset.left - inset.right) / 2 + offset.east / scale,
          inset.top + (kPhone.height - inset.top - inset.bottom) / 2 - offset.north / scale};
}

constexpr double kVisibleAbovePuck = (852 - 180 - 120) * 0.76;
}

TEST("camera sees further ahead at speed") {
  GuidanceCamera slow, fast;
  const CameraFrame city = settle(slow, poseAt(8), {}, 0);
  const CameraFrame highway = settle(fast, poseAt(33), {}, 0);
  EXPECT_BELOW(highway.zoom, city.zoom - 0.3);
  EXPECT_NEAR(city.pitch, 50, 0.5);
}

TEST("camera closes in and flattens for a turn, more for chained turns") {
  GuidanceCamera camera;
  const CameraFrame cruise = settle(camera, poseAt(14), {900, 90, 400}, 0);
  const CameraFrame turn = settle(camera, poseAt(8), {60, 90, 400}, 8);
  const CameraFrame chained = settle(camera, poseAt(8), {60, 90, 50}, 16);
  EXPECT_BELOW(cruise.zoom + 0.4, turn.zoom);
  EXPECT_BELOW(turn.pitch, cruise.pitch - 8);
  EXPECT_BELOW(chained.pitch, turn.pitch - 8);
  EXPECT_BELOW(screenPointsAbovePuck(chained, 60), kVisibleAbovePuck);
}

TEST("both turns stay on screen when the second follows closely") {
  for (double gap = 30; gap <= 150; gap += 20) {
    for (double distance = 10; distance <= 150; distance += 20) {
      GuidanceCamera camera;
      const CameraFrame frame = settle(camera, poseAt(8), {distance, 90, gap}, 0);
      EXPECT_BELOW(screenPointsBesidePuck(frame, distance, gap), kPhone.width / 2);
      EXPECT_BELOW(screenPointsAbovePuck(frame, distance), kVisibleAbovePuck);
    }
  }
}

TEST("the maneuver stays on screen while it is framed") {
  for (double distance = 20; distance <= 150; distance += 10) {
    GuidanceCamera camera;
    const CameraFrame frame = settle(camera, poseAt(10), {distance, 90, -1}, 0);
    EXPECT_BELOW(screenPointsAbovePuck(frame, distance), kVisibleAbovePuck);
  }
}

TEST("zoom does not flicker around the maneuver threshold") {
  GuidanceCamera camera;
  settle(camera, poseAt(14), {190, 90, -1}, 0);
  double lowest = 99, highest = 0;
  for (int i = 0; i < 600; ++i) {
    const double jitter = i % 60 < 30 ? 6 : -6;
    const CameraFrame frame = camera.advance(poseAt(14), {200 + jitter, 90, -1}, kPhone, {}, 8.1 + i * kFrame);
    lowest = std::min(lowest, frame.zoom);
    highest = std::max(highest, frame.zoom);
  }
  EXPECT_BELOW(highest - lowest, 0.12);
}

TEST("bearing takes the short way through north") {
  GuidanceCamera camera;
  settle(camera, poseAt(10, 350), {}, 0, 2);
  for (int i = 1; i < 120; ++i) {
    const CameraFrame frame = camera.advance(poseAt(10, 10), {}, kPhone, {}, 2 + i * kFrame);
    EXPECT_BELOW(std::abs(wrapDegrees(frame.bearing)), 15);
  }
}

TEST("recentering glides from where the driver left the map") {
  GuidanceCamera camera;
  const LatLng away = offsetBy(kPlace, {400, 300});
  camera.startFrom({away, 14, 0, 0, {}, true});
  CameraFrame previous = camera.advance(poseAt(10), {}, kPhone, {}, 5);
  EXPECT_BELOW(lengthOf(metersBetween(previous.center, away)), 1);
  double largest = 0;
  for (int i = 1; i <= 90; ++i) {
    const CameraFrame frame = camera.advance(poseAt(10), {}, kPhone, {}, 5 + i * kFrame);
    largest = std::max(largest, lengthOf(metersBetween(previous.center, frame.center)));
    previous = frame;
  }
  EXPECT_BELOW(largest, 20);
  EXPECT_BELOW(lengthOf(metersBetween(previous.center, kPlace)), 0.01);
}

TEST("overview fits what is left of the route between the banner, sheet and buttons") {
  const std::vector<LatLng> road = {kPlace, offsetBy(kPlace, {0, 3000}), offsetBy(kPlace, {2500, 3000})};
  const RoutePath path(road);
  for (const double driven : {0.0, 1500.0, 4000.0, 5400.0}) {
    GuidanceCamera camera;
    const VehiclePose pose = poseAt(10, 0, path.coordinateAt(driven));
    CameraFrame frame;
    for (double t = 0; t <= 6; t += kFrame) {
      frame = camera.overview(pose, path.areaFrom(driven), kPhone, {}, t);
    }
    EXPECT_NEAR(frame.pitch, 0, 0.01);
    EXPECT_TRUE(frame.zoom <= 16.01);
    const ScreenPoint first = flatScreenPoint(frame, path.coordinateAt(driven));
    const ScreenPoint last = flatScreenPoint(frame, path.coordinateAt(path.length()));
    const double usedWidth = std::abs(last.x - first.x) / (kPhone.width - 128);
    const double usedHeight = std::abs(last.y - first.y) / (kPhone.height - 372);
    EXPECT_TRUE(frame.zoom > 15.9 || std::max(usedWidth, usedHeight) > 0.98);
    for (double at = driven; at <= path.length(); at += 100) {
      const ScreenPoint point = flatScreenPoint(frame, path.coordinateAt(at));
      EXPECT_TRUE(point.x > 40 && point.x < kPhone.width - 40);
      EXPECT_TRUE(point.y > kPhone.insets.top + 20);
      EXPECT_TRUE(point.y < kPhone.height - kPhone.insets.bottom - 20);
    }
  }
}

TEST("overview works across the antimeridian") {
  const RoutePath path({{-17, 179.99}, {-17, -179.99}});
  const LatLng center = path.areaFrom(0).including(MapArea::around({-17, -179.995})).center();
  EXPECT_BELOW(std::abs(wrapDegrees(center.longitude - 180)), 1e-6);
  EXPECT_BELOW(path.areaFrom(0).east - path.areaFrom(0).west, 0.001);
}

TEST("host overrides win and unusable viewports are refused") {
  GuidanceCamera camera;
  const CameraFrame frame = settle(camera, poseAt(10), {50, 90, -1}, 0, 4, {60, 17});
  EXPECT_NEAR(frame.pitch, 60, 0.1);
  EXPECT_NEAR(frame.zoom, 17, 0.05);
  EXPECT_TRUE(!camera.advance(poseAt(10), {}, {0, 0, {}}, {}, 9).valid);
  EXPECT_TRUE(!camera.advance(poseAt(10), {}, {393, 200, {150, 0, 100, 0}}, {}, 9).valid);
}

TEST("one broken viewport leaves the camera where it was") {
  for (const CameraViewport& broken : {CameraViewport{NAN, 852, {180, 0, 120, 0}},
                                       CameraViewport{393, NAN, {180, 0, 120, 0}},
                                       CameraViewport{393, 852, {NAN, 0, 120, 0}},
                                       CameraViewport{393, 852, {180, NAN, 120, 0}},
                                       CameraViewport{393, 852, {180, 0, NAN, 0}}}) {
    GuidanceCamera camera;
    const CameraFrame before = settle(camera, poseAt(10), {}, 0);
    EXPECT_TRUE(!camera.advance(poseAt(10), {}, broken, {}, 8.02).valid);
    EXPECT_TRUE(!camera.overview(poseAt(10), MapArea::around(kPlace), broken, {}, 8.03).valid);
    const CameraFrame after = camera.advance(poseAt(10), {}, kPhone, {}, 8.05);
    EXPECT_NEAR(after.padding.top, before.padding.top, 0.5);
    EXPECT_NEAR(after.zoom, before.zoom, 0.01);
  }
}
