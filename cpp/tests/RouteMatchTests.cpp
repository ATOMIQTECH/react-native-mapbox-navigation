#include "Check.h"
#include "Drive.h"

using namespace rnmbn;

TEST("a reroute too far away to snap to never moves the car by itself") {
  const RoutePath first(buildRoad(kStart, 0, {{800, 0}}));
  for (const double aside : {12.0, 20.0, 40.0}) {
    const RoutePath second(buildRoad(offsetBy(first.coordinateAt(100), {aside, 0}), 0, {{800, 0}}));
    VehicleMotion motion;
    motion.setRoute(first);
    for (int tick = 0; tick < 12; ++tick) {
      motion.addFix(fixOn(first, tick * 15, 15, tick));
      for (int frame = 1; frame <= 60; ++frame) motion.advance(tick + frame * kFrame);
    }
    LatLng previous = motion.pose().coordinate;
    motion.setRoute(second);
    double largest = 0;
    for (int frame = 1; frame <= 60; ++frame) {
      const LatLng now = motion.advance(12 + frame * kFrame).coordinate;
      largest = std::max(largest, gap(previous, now));
      previous = now;
    }
    EXPECT_TRUE(!motion.pose().onRoute);
    EXPECT_BELOW(largest, 0.35);
    EXPECT_BELOW(gap(previous, first.coordinateAt(195)), 3);
  }
}

TEST("a road driven out and back keeps the car on the pass it is driving") {
  std::mt19937 engine(3);
  std::normal_distribution<double> noise(0, 2);
  for (const double turnsAt : {60.0, 200.0, 400.0}) {
    const RoutePath path = outAndBack(turnsAt);
    VehicleMotion motion;
    motion.setRoute(path);
    double matched = -1;
    for (int tick = 0; tick * 8 < path.length() - 10; ++tick) {
      const double at = tick * 8;
      motion.addFix({offsetBy(path.coordinateAt(at), {noise(engine), 0}), 8, path.headingAt(at), true,
                     double(tick)});
      const bool turning = std::abs(at - turnsAt) < 12;
      EXPECT_TRUE(motion.matchedDistance().has_value());
      if (!turning) EXPECT_BELOW(matched, motion.matchedDistance().value_or(0));
      matched = motion.matchedDistance().value_or(0);
      EXPECT_NEAR(matched, at, turning ? 9 : 1);
      for (int frame = 1; frame <= 60; ++frame) motion.advance(tick + frame * kFrame);
      if (tick > 2) EXPECT_NEAR(motion.pose().routeDistance, std::min(path.length(), at + 8), 4);
    }
  }
}

TEST("a stop behind the car is driven to, not skipped, before the car has turned around") {
  std::vector<LatLng> road = buildRoad(kStart, 180, {{100, 0}});
  const std::vector<LatLng> onwards = buildRoad(road.back(), 0, {{600, 0}});
  road.insert(road.end(), onwards.begin() + 1, onwards.end());
  const RoutePath path(road);
  VehicleMotion motion;
  motion.addFix({kStart, 8, 0, true, 0});
  motion.advance(0);
  motion.setRoute(path);
  for (int tick = 1; tick < 40; ++tick) {
    const double at = (tick - 3) * 8;
    const LatLng place = tick < 3 ? offsetBy(kStart, {0, tick * 4.0}) : path.coordinateAt(at);
    motion.addFix({place, 8, tick < 3 ? 0 : path.headingAt(at), true, double(tick)});
    for (int frame = 1; frame <= 60; ++frame) motion.advance(tick + frame * kFrame);
    if (tick < 3) EXPECT_BELOW(motion.matchedDistance().value_or(0), 1);
    if (tick > 3) EXPECT_NEAR(motion.matchedDistance().value_or(-1), at, 1);
  }
}

TEST("rejoining a road driven out and back lands on the pass the car had left") {
  const RoutePath path = outAndBack(400);
  VehicleMotion motion;
  motion.setRoute(path);
  for (int tick = 0; tick < 72; ++tick) {
    const double aside = tick >= 60 && tick < 65 ? 25 : -1;
    const double at = tick * 10;
    motion.addFix({offsetBy(path.coordinateAt(at), {aside, 0}), 10, path.headingAt(at), true, double(tick)});
    for (int frame = 1; frame <= 60; ++frame) motion.advance(tick + frame * kFrame);
    EXPECT_TRUE(motion.pose().onRoute == (aside < 0));
  }
  EXPECT_NEAR(motion.pose().routeDistance, 720, 3);
}

TEST("a stop behind the car is still driven to after a long way to the turning place") {
  std::vector<LatLng> road = buildRoad(kStart, 180, {{300, 0}});
  const std::vector<LatLng> onwards = buildRoad(road.back(), 0, {{900, 0}});
  road.insert(road.end(), onwards.begin() + 1, onwards.end());
  const RoutePath path(road);
  VehicleMotion motion;
  motion.addFix({kStart, 8, 0, true, 0});
  motion.advance(0);
  motion.setRoute(path);
  for (int tick = 1; tick < 50; ++tick) {
    const double north = tick < 10 ? tick * 8 : 144 - tick * 8;
    motion.addFix({offsetBy(kStart, {0, north}), 8, tick < 10 ? 0.0 : 180.0, true, double(tick)});
    for (int frame = 1; frame <= 60; ++frame) motion.advance(tick + frame * kFrame);
    if (tick > 22) EXPECT_NEAR(motion.matchedDistance().value_or(-1), -north, 1);
  }
}

TEST("turning around before the route does is followed within seconds") {
  for (const bool returns : {true, false}) {
    for (const bool hasHeading : {true, false}) {
      const RoutePath path = returns ? outAndBack(1000) : RoutePath(buildRoad(kStart, 0, {{3000, 0}}));
      VehicleMotion motion;
      motion.setRoute(path);
      for (int tick = 0; tick < 100; ++tick) {
        const auto northAt = [](double time) { return time < 60 ? time * 12 : 1440 - time * 12; };
        motion.addFix({offsetBy(kStart, {0, northAt(tick)}), 12, tick < 60 ? 0.0 : 180.0, hasHeading,
                       double(tick)});
        for (int frame = 1; frame <= 60; ++frame) motion.advance(tick + frame * kFrame);
        if (tick > 5 && std::abs(tick - 62) > 3) {
          EXPECT_BELOW(gap(motion.pose().coordinate, offsetBy(kStart, {0, northAt(tick + 1)})), 5);
          EXPECT_BELOW(std::abs(wrapDegrees(motion.pose().heading - (tick < 60 ? 0 : 180))), 15);
        }
      }
      EXPECT_TRUE(motion.pose().onRoute == returns);
    }
  }
}

TEST("a slow turn in the road is followed whatever the heading does on the way") {
  for (const bool returns : {true, false}) {
    const RoutePath path = returns ? outAndBack(1000) : RoutePath(buildRoad(kStart, 0, {{3000, 0}}));
    VehicleMotion motion;
    motion.setRoute(path);
    LatLng place = kStart;
    double heading = 0;
    for (int tick = 0; tick < 80; ++tick) {
      if (tick > 40) heading = std::min(180.0, heading + 30);
      const double speed = heading > 0 && heading < 180 ? 4 : 10;
      motion.addFix({place, speed, heading, true, double(tick)});
      for (int frame = 1; frame <= 60; ++frame) motion.advance(tick + frame * kFrame);
      const double angle = heading * M_PI / 180;
      place = offsetBy(place, {std::sin(angle) * speed, std::cos(angle) * speed});
      if (tick > 5) EXPECT_BELOW(gap(motion.pose().coordinate, place), tick > 52 ? 18 : 40);
      if (tick > 52) EXPECT_BELOW(std::abs(wrapDegrees(motion.pose().heading - 180)), 15);
    }
  }
}

TEST("a road that crosses itself does not catch the car on the crossing") {
  std::mt19937 engine(8);
  std::normal_distribution<double> noise(0, 2);
  for (int run = 0; run < 30; ++run) {
    const RoutePath path(buildRoad(kStart, 0, {{300, 0}, {60, 270}, {400, 0}}));
    VehicleMotion motion;
    motion.setRoute(path);
    for (int tick = 0; tick * 9 < path.length() - 10; ++tick) {
      const double at = tick * 9;
      motion.addFix({offsetBy(path.coordinateAt(at), {noise(engine), noise(engine)}), 9, path.headingAt(at), true,
                     double(tick)});
      EXPECT_NEAR(motion.matchedDistance().value_or(-1), at, 12);
      for (int frame = 1; frame <= 60; ++frame) motion.advance(tick + frame * kFrame);
    }
  }
}

TEST("the distance covered belongs to the current route, also after leaving it") {
  const RoutePath first(buildRoad(kStart, 0, {{800, 0}}));
  const RoutePath second(buildRoad(first.coordinateAt(100), 0, {{800, 0}}));
  const RoutePath third(buildRoad(offsetBy(kStart, {500, 0}), 0, {{800, 0}}));
  VehicleMotion motion;
  motion.setRoute(first);
  for (int tick = 0; tick < 20; ++tick) motion.addFix(fixOn(first, tick * 10, 10, tick));
  motion.setRoute(second);
  motion.addFix({offsetBy(first.coordinateAt(200), {40, 0}), 10, 90, true, 20});
  EXPECT_TRUE(!motion.matchedDistance().has_value());
  EXPECT_NEAR(motion.coveredDistance(), 90, 1);
  motion.setRoute(third);
  EXPECT_NEAR(motion.coveredDistance(), 0, 0.1);
}

TEST("only a road that runs the other way counts as opposite") {
  const RoutePath straight(buildRoad(kStart, 0, {{500, 0}}));
  EXPECT_TRUE(!straight.opposes(100, 250) && !straight.opposes(260, 250));
  EXPECT_TRUE(straight.opposes(120, 250) && straight.opposes(240, 250));
  const RoutePath path = outAndBack(500);
  const LatLng beside = offsetBy(path.coordinateAt(480), {0.2, 0});
  EXPECT_BELOW(path.projectOntoPass(beside, {500, 100, 5}, 100, 100).distance, 500);
  EXPECT_BELOW(500, path.projectOntoPass(beside, {500, 120, 5}, 100, 100).distance);
  const RoutePath corner(buildRoad(kStart, 0, {{100, 0}, {0.5, 90}, {100, 0}}));
  const LatLng inside = offsetBy(corner.coordinateAt(95), {2, 0});
  EXPECT_BELOW(corner.projectOntoPass(inside, {100, 70, 5}, 50, 50).distance, 98);
}

TEST("a route that comes back over its start begins on the pass the car is facing") {
  std::mt19937 engine(4);
  std::normal_distribution<double> noise(0, 2);
  for (int run = 0; run < 40; ++run) {
    const RoutePath path = outAndBack(400);
    VehicleMotion motion;
    for (int tick = 0; tick < 12; ++tick) {
      const double at = 20 + tick * 10;
      motion.addFix({offsetBy(path.coordinateAt(at), {noise(engine), noise(engine)}), 10, 0, true, double(tick)});
      if (tick == 0) motion.setRoute(path);
      EXPECT_NEAR(motion.matchedDistance().value_or(-1), at, 8);
    }
  }
}

TEST("a new route that starts behind the car does not drag it backwards") {
  const RoutePath first(buildRoad(kStart, 0, {{800, 0}}));
  const RoutePath second(buildRoad(first.coordinateAt(180), 180, {{100, 0}}));
  VehicleMotion motion;
  motion.setRoute(first);
  for (int tick = 0; tick < 18; ++tick) {
    if (tick == 12) motion.setRoute(second);
    motion.addFix(fixOn(first, tick * 14, 14, tick));
    for (int frame = 1; frame <= 60; ++frame) {
      const VehiclePose pose = motion.advance(tick + frame * kFrame);
      if (tick < 3) continue;
      EXPECT_BELOW(gap(pose.coordinate, first.coordinateAt((tick + frame * kFrame) * 14)), 2);
      EXPECT_BELOW(std::abs(wrapDegrees(pose.heading)), 5);
    }
  }
}

TEST("driving onto the other pass of a wide road keeps the car on the route") {
  std::vector<LatLng> road = buildRoad(kStart, 0, {{600, 0}});
  for (std::size_t index = road.size(); index-- > 0;) road.push_back(offsetBy(road[index], {-16, 0}));
  const RoutePath path(road);
  VehicleMotion motion;
  motion.setRoute(path);
  for (int tick = 0; tick < 38; ++tick) {
    const double at = tick < 25 ? tick * 10 : path.length() - 250 + (tick - 25) * 10;
    motion.addFix(fixOn(path, at, 10, tick));
    EXPECT_NEAR(motion.matchedDistance().value_or(-1), at, 1);
  }
}
