#include "../GuidanceCore.h"

#include "../ManeuverTrack.h"
#include "../RedrawGate.h"
#include "../TrafficControlTrack.h"
#include "Check.h"
#include "Drive.h"

using namespace rnmbn;

namespace {
const LatLng kOrigin{-1.9441, 30.0619};
constexpr double kNone = NAN;
}

TEST("maneuvers are found in order, skipped once passed, and flag the arrival") {
  const RoutePath path(buildRoad(kOrigin, 0, {{300, 0}, {10, 90}, {300, 0}}));
  const ManeuverTrack track(path, {{path.coordinateAt(305), 312, 90, false},
                                   {path.coordinateAt(path.length()), 610, 0, true}});
  EXPECT_NEAR(track.guidanceAt(100).distanceToManeuver, 205, 3);
  EXPECT_NEAR(track.guidanceAt(100).distanceToNextManeuver, 305, 3);
  EXPECT_NEAR(track.guidanceAt(320).distanceToManeuver, 290, 3);
  EXPECT_TRUE(!track.guidanceAt(320).isFinalApproach);
  EXPECT_TRUE(track.guidanceAt(500).isFinalApproach);
  EXPECT_TRUE(ManeuverTrack().guidanceAt(10).distanceToManeuver < 0);
}

TEST("maneuvers stay on their corner when route distances disagree over a long trip") {
  std::vector<LatLng> road{kOrigin};
  std::vector<double> corners;
  double walked = 0;
  for (int block = 0; block < 60; ++block) {
    const double heading = block % 2 == 0 ? 0 : 90;
    for (int step = 0; step < 50; ++step) {
      const double angle = heading * M_PI / 180;
      road.push_back(offsetBy(road.back(), {std::sin(angle) * 100, std::cos(angle) * 100}));
    }
    walked += 5000;
    corners.push_back(walked);
  }
  const RoutePath path(road);
  std::vector<Maneuver> steps;
  for (std::size_t index = 0; index < corners.size(); ++index) {
    steps.push_back({road[(index + 1) * 50], corners[index] * 1.004, 90, false});
  }
  const ManeuverTrack track(path, steps);
  EXPECT_NEAR(track.guidanceAt(200).distanceToManeuver, 4800, 5);
  EXPECT_NEAR(track.guidanceAt(290200).distanceToManeuver, 4800, 5);
}

TEST("the drawn fraction follows the stretched map projection, not ground distance") {
  std::vector<LatLng> road;
  for (int step = 0; step <= 1000; ++step) road.push_back({step * 0.06, 10});
  const RoutePath path(road);
  EXPECT_NEAR(path.drawnFractionAt(0), 0, 1e-9);
  EXPECT_NEAR(path.drawnFractionAt(path.length()), 1, 1e-9);
  EXPECT_NEAR(path.drawnFractionAt(path.length() / 2), 0.549306 / 1.316958, 1e-4);
}

TEST("a road driven twice keeps each maneuver on its own pass") {
  std::vector<LatLng> road = buildRoad(kOrigin, 0, {{400, 0}});
  for (int index = static_cast<int>(road.size()) - 2; index >= 0; --index) road.push_back(road[index]);
  const RoutePath path(road);
  const ManeuverTrack track(path, {{path.coordinateAt(100), 100, 90, false},
                                   {path.coordinateAt(700), 700, -90, false}});
  EXPECT_NEAR(track.guidanceAt(50).distanceToManeuver, 50, 2);
  EXPECT_NEAR(track.guidanceAt(200).distanceToManeuver, 500, 2);
}

TEST("traffic controls sit on their junction and disappear once passed") {
  const RoutePath path(buildRoad(kOrigin, 0, {{400, 0}, {10, 90}, {400, 0}}));
  const auto at = [&path](double distance) { return path.coordinateAt(distance); };
  const TrafficControlTrack track(path, {{at(0), 0, 405, 0},
                                         {at(100), 0, 405, 1},
                                         {at(120), 0, 405, 1},
                                         {at(300), 0, 405, 2},
                                         {at(405), 405, 405, 1},
                                         {at(700), 405, 405, 4},
                                         {offsetBy(at(500), {900, 900}), 405, 405, 1}});
  EXPECT_TRUE(track.controls().size() == 4);
  EXPECT_NEAR(track.controls()[0].distance, 100, 3);
  EXPECT_NEAR(track.controls()[1].distance, 300, 3);
  EXPECT_NEAR(track.controls()[2].distance, 405, 3);
  EXPECT_NEAR(track.controls()[3].distance, 700, 3);
  EXPECT_TRUE(track.controls()[1].kind == 2 && track.controls()[3].kind == 4);
  EXPECT_TRUE(track.passedAt(50) == 0 && track.passedAt(110) == 1);
  EXPECT_TRUE(track.passedAt(500) == 3 && track.passedAt(path.length()) == 4);
}

TEST("a junction with tram tracks shows one light, a separate railway crossing keeps its own") {
  const RoutePath path(buildRoad(kOrigin, 0, {{1000, 0}}));
  std::vector<Intersection> junctions{{kOrigin, 0, 1000, 0}};
  const auto add = [&](double distance, int kind) {
    junctions.push_back({path.coordinateAt(distance), 0, 1000, kind});
  };
  for (const auto& [distance, kind] : std::vector<std::pair<double, int>>{
           {198, 4}, {200, 1}, {204, 4}, {206, 1}, {208, 4}, {213, 1}, {237, 1}, {500, 4}, {525, 1}, {600, 1}}) {
    add(distance, kind);
  }
  const TrafficControlTrack track(path, junctions);
  EXPECT_TRUE(track.controls().size() == 4);
  EXPECT_NEAR(track.controls()[0].distance, 200, 3);
  EXPECT_NEAR(track.controls()[1].distance, 500, 3);
  EXPECT_NEAR(track.controls()[2].distance, 525, 3);
  EXPECT_TRUE(track.controls()[0].kind == 1 && track.controls()[1].kind == 4 && track.controls()[2].kind == 1);
}

TEST("a light driven past twice counts once in each direction") {
  std::vector<LatLng> road = buildRoad(kOrigin, 0, {{400, 0}});
  const RoutePath out(road);
  for (int index = static_cast<int>(road.size()) - 2; index >= 0; --index) road.push_back(road[index]);
  const RoutePath path(road);
  const LatLng light = out.coordinateAt(100);
  const TrafficControlTrack track(
      path, {{kOrigin, 0, 400, 0}, {light, 0, 400, 1}, {road[road.size() / 2], 400, 400, 0}, {light, 400, 400, 1}});
  EXPECT_TRUE(track.controls().size() == 2);
  EXPECT_NEAR(track.controls()[0].distance, 100, 3);
  EXPECT_NEAR(track.controls()[1].distance, 700, 3);
}

TEST("traffic controls hold their place when route distances disagree over a long trip") {
  std::vector<LatLng> road{kOrigin};
  for (int step = 0; step < 3000; ++step) {
    const double angle = step / 50 % 2 == 0 ? 0 : M_PI / 2;
    road.push_back(offsetBy(road.back(), {std::sin(angle) * 100, std::cos(angle) * 100}));
  }
  const RoutePath path(road);
  std::vector<Intersection> junctions;
  for (int block = 0; block < 60; ++block) {
    const double start = block * 5000 * 1.004;
    junctions.push_back({road[block * 50], start, 5020, 0});
    junctions.push_back({road[block * 50 + 40], start, 5020, 1});
  }
  const TrafficControlTrack track(path, junctions);
  EXPECT_TRUE(track.controls().size() == 60);
  for (std::size_t block = 0; block < track.controls().size(); ++block) {
    EXPECT_NEAR(track.controls()[block].distance, block * 5000.0 + 4000, 5);
  }
}

TEST("the next traffic control is reported from the last fix, without drawing a frame") {
  const std::vector<LatLng> road = buildRoad(kOrigin, 0, {{400, 0}});
  const RoutePath path(road);
  std::vector<double> pairs;
  for (const LatLng& point : road) pairs.insert(pairs.end(), {point.latitude, point.longitude});
  const LatLng light = path.coordinateAt(250);
  const RNMBNIntersection junctions[] = {
      {kOrigin.latitude, kOrigin.longitude, 0, 400, RNMBNTrafficControlNone},
      {light.latitude, light.longitude, 0, 400, RNMBNTrafficControlSignal}};
  RNMBNGuidance* guidance = rnmbn_guidance_create();
  RNMBNTrafficControl next;
  rnmbn_guidance_set_route(guidance, pairs.data(), road.size(), nullptr, 0, junctions, 2);
  EXPECT_TRUE(rnmbn_guidance_traffic_controls(guidance, nullptr, 0) == 1);
  EXPECT_TRUE(!rnmbn_guidance_next_traffic_control(guidance, &next));
  const LatLng car = path.coordinateAt(100);
  rnmbn_guidance_add_fix(guidance, {car.latitude, car.longitude, 10, 0, 1});
  EXPECT_TRUE(rnmbn_guidance_next_traffic_control(guidance, &next));
  EXPECT_NEAR(next.distance, 150, 3);
  EXPECT_TRUE(next.kind == RNMBNTrafficControlSignal);
  const LatLng past = path.coordinateAt(260);
  rnmbn_guidance_add_fix(guidance, {past.latitude, past.longitude, 10, 0, 17});
  EXPECT_TRUE(!rnmbn_guidance_next_traffic_control(guidance, &next));
  rnmbn_guidance_destroy(guidance);
}

TEST("frames that would not move a pixel are skipped, and movement never builds up unseen") {
  const RoutePath path(buildRoad(kOrigin, 0, {{400, 0}}));
  const Screen screen{852, 3, true};
  const auto drawnFrames = [&](double speed) {
    RedrawGate gate;
    double drawnAt = 0;
    double furthest = 0;
    int drawn = 0;
    for (int frame = 0; frame < 600; ++frame) {
      const double distance = speed * frame / 60;
      const LatLng at = path.coordinateAt(distance);
      const VehiclePose pose{at, 0, speed, distance, true, true};
      if (gate.admits(pose, {at, 16, 50, 0, {}, true}, screen)) {
        drawnAt = distance;
        ++drawn;
      }
      furthest = std::max(furthest, distance - drawnAt);
    }
    EXPECT_TRUE(furthest / metersPerPoint(16, kOrigin.latitude) * 3 < 0.5);
    return drawn;
  };
  EXPECT_TRUE(drawnFrames(0) == 1);
  EXPECT_TRUE(drawnFrames(2) < 200);
  EXPECT_TRUE(drawnFrames(25) == 600);
}

TEST("the overview keeps showing only what is left when the car leaves the route") {
  std::vector<double> pairs;
  const RoutePath path(buildRoad(kOrigin, 0, {{20000, 0}}));
  for (const LatLng& point : buildRoad(kOrigin, 0, {{20000, 0}})) {
    pairs.push_back(point.latitude);
    pairs.push_back(point.longitude);
  }
  RNMBNGuidance* guidance = rnmbn_guidance_create();
  rnmbn_guidance_set_route(guidance, pairs.data(), pairs.size() / 2, nullptr, 0, nullptr, 0);
  const RNMBNViewport viewport{393, 852, 180, 0, 120, 0, kNone, kNone, 3, true, true};
  double before = 0;
  for (int second = 0; second < 12; ++second) {
    const LatLng at = offsetBy(path.coordinateAt(18000 + std::min(second, 5) * 14),
                               {std::max(0, second - 5) * 14.0, 0});
    rnmbn_guidance_add_fix(guidance, {at.latitude, at.longitude, 14, second > 5 ? 90.0 : 0.0, double(second)});
    RNMBNFrame frame;
    for (int step = 1; step <= 60; ++step) frame = rnmbn_guidance_advance(guidance, viewport, second + step / 60.0);
    EXPECT_TRUE(frame.onRoute == (second < 7));
    if (second == 5) before = frame.camera.zoom;
    if (second > 5) EXPECT_NEAR(frame.camera.zoom, before, 0.3);
  }
  rnmbn_guidance_destroy(guidance);
}

TEST("a broken start camera is ignored") {
  RNMBNGuidance* guidance = rnmbn_guidance_create();
  const RNMBNViewport viewport{393, 852, 180, 0, 120, 0, kNone, kNone, 3, false, true};
  rnmbn_guidance_start_camera(guidance, {kOrigin.latitude, kOrigin.longitude, kNone, 0, 0, 0, 0, 0, 0});
  rnmbn_guidance_add_fix(guidance, {kOrigin.latitude, kOrigin.longitude, 10, 0, 0});
  EXPECT_TRUE(std::isfinite(rnmbn_guidance_advance(guidance, viewport, 0.1).camera.zoom));
  rnmbn_guidance_destroy(guidance);
}

TEST("the C interface drives a whole trip with car and camera locked together") {
  const std::vector<LatLng> road = buildRoad(kOrigin, 30, cityBends());
  std::vector<double> pairs;
  for (const LatLng& point : road) {
    pairs.push_back(point.latitude);
    pairs.push_back(point.longitude);
  }
  RNMBNGuidance* guidance = rnmbn_guidance_create();
  const RNMBNViewport viewport{393, 852, 180, 0, 120, 0, kNone, kNone, 3, false, true};
  EXPECT_TRUE(!rnmbn_guidance_advance(guidance, viewport, 0).hasVehicle);
  const RNMBNManeuver arrive{road.back().latitude, road.back().longitude, 660, 0, true};
  rnmbn_guidance_set_route(guidance, pairs.data(), road.size(), &arrive, 1, nullptr, 0);
  const Drive drive = cityDrive(7);
  std::size_t next = 0;
  for (const Truth& truth : drive.truth) {
    while (next < drive.deliveries.size() && drive.deliveries[next].arrival <= truth.time) {
      const double distance = drive.path.project(drive.deliveries[next].fix.coordinate).distance;
      const RoutePath path(road);
      const LatLng at = path.coordinateAt(distance);
      rnmbn_guidance_add_fix(guidance, {at.latitude, at.longitude, drive.deliveries[next].fix.speed,
                                        path.headingAt(distance), drive.deliveries[next].fix.timestamp});
      ++next;
    }
    const RNMBNFrame frame = rnmbn_guidance_advance(guidance, viewport, truth.time);
    if (!frame.hasVehicle) continue;
    EXPECT_TRUE(frame.hasCamera && frame.onRoute);
    EXPECT_NEAR(frame.camera.latitude, frame.latitude, 1e-9);
    EXPECT_NEAR(frame.camera.longitude, frame.longitude, 1e-9);
    EXPECT_TRUE(frame.camera.zoom >= 12.9 && frame.camera.zoom <= 18.1);
  }
  rnmbn_guidance_reset(guidance);
  EXPECT_TRUE(!rnmbn_guidance_advance(guidance, viewport, 999).hasVehicle);
  rnmbn_guidance_destroy(guidance);
}
