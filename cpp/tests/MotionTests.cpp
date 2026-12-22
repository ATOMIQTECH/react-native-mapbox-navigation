#include "Check.h"
#include "Drive.h"

using namespace rnmbn;

namespace {
constexpr double kFrame = 1.0 / 60;
const LatLng kStart{-1.9441, 30.0619};

double percentile(std::vector<double> values, double fraction) {
  std::sort(values.begin(), values.end());
  return values[static_cast<std::size_t>((values.size() - 1) * fraction)];
}

VehicleFix fixOn(const RoutePath& path, double distance, double speed, double time) {
  return {path.coordinateAt(distance), speed, path.headingAt(distance), true, time};
}

double gap(LatLng a, LatLng b) { return lengthOf(metersBetween(a, b)); }
}

TEST("path measures, interpolates and projects") {
  const RoutePath path(buildRoad(kStart, 90, {{1000, 0}}));
  EXPECT_NEAR(path.length(), 1000, 0.5);
  EXPECT_NEAR(path.headingAt(500), 90, 0.1);
  const LatLng beside = offsetBy(path.coordinateAt(400), {0, 12});
  EXPECT_NEAR(path.project(beside).distance, 400, 0.5);
  EXPECT_NEAR(path.project(beside).offset, 12, 0.1);
}

TEST("path survives duplicate, invalid and antimeridian points") {
  const RoutePath path({{0, 179.999}, {0, 179.999}, {NAN, 0}, {0, -179.999}});
  EXPECT_NEAR(path.length(), 222.4, 1);
  EXPECT_NEAR(std::abs(path.coordinateAt(path.length() / 2).longitude), 180, 1e-6);
  EXPECT_TRUE(RoutePath({{1, 1}}).empty());
}

TEST("city drives stay accurate and smooth across 200 noisy trips") {
  std::vector<double> error, acceleration, yawAcceleration, headingError;
  for (unsigned seed = 1; seed <= 200; ++seed) {
    const Drive drive = cityDrive(seed);
    VehicleMotion motion;
    motion.setRoute(drive.path);
    std::size_t next = 0;
    double lastSpeed = -1, lastYaw = 0;
    VehiclePose last;
    for (const Truth& truth : drive.truth) {
      while (next < drive.deliveries.size() && drive.deliveries[next].arrival <= truth.time) {
        motion.addFix(drive.deliveries[next++].fix);
      }
      const VehiclePose pose = motion.advance(truth.time);
      if (truth.time > 3 && last.valid) {
        const double speed = gap(last.coordinate, pose.coordinate) / kFrame;
        const double yaw = wrapDegrees(pose.heading - last.heading) / kFrame;
        error.push_back(gap(pose.coordinate, drive.path.coordinateAt(truth.distance)));
        headingError.push_back(std::abs(wrapDegrees(pose.heading - drive.path.headingAt(truth.distance))));
        if (lastSpeed >= 0) {
          acceleration.push_back(std::abs(speed - lastSpeed) / kFrame);
          yawAcceleration.push_back(std::abs(yaw - lastYaw) / kFrame);
        }
        lastSpeed = speed;
        lastYaw = yaw;
      }
      last = pose;
    }
  }
  std::printf("  error m p50 %.2f p95 %.2f p99.5 %.2f | accel m/s2 p95 %.2f p99.5 %.2f | heading deg p95 %.1f | yaw accel deg/s2 p99.5 %.0f\n",
              percentile(error, .5), percentile(error, .95), percentile(error, .995),
              percentile(acceleration, .95), percentile(acceleration, .995),
              percentile(headingError, .95), percentile(yawAcceleration, .995));
  EXPECT_BELOW(percentile(error, .5), 1.5);
  EXPECT_BELOW(percentile(error, .95), 4);
  EXPECT_BELOW(percentile(acceleration, .995), 12);
  EXPECT_BELOW(percentile(headingError, .95), 14);
}

TEST("fixes predicted one second ahead land on the real position") {
  const RoutePath path(buildRoad(kStart, 0, {{800, 0}}));
  VehicleMotion motion;
  motion.setRoute(path);
  for (int second = 0; second < 20; ++second) {
    motion.addFix(fixOn(path, (second + 1) * 14, 14, second + 1));
    for (int frame = 1; frame <= 60; ++frame) {
      const double now = second + frame * kFrame;
      const double distance = motion.advance(now).routeDistance;
      if (second > 0) EXPECT_NEAR(distance, now * 14, 0.5);
    }
  }
}

TEST("predicted fixes through a stop and start never jerk") {
  const RoutePath path(buildRoad(kStart, 0, {{900, 0}}));
  VehicleMotion motion;
  motion.setRoute(path);
  const auto speedAt = [](double time) {
    if (time < 10) return 12.0;
    if (time < 14) return 12.0 - 3 * (time - 10);
    if (time < 18) return 0.0;
    return std::min(12.0, 2.5 * (time - 18));
  };
  double truth = 0, travelled[40] = {};
  for (int second = 1; second < 40; ++second) {
    for (int part = 0; part < 100; ++part) truth += speedAt(second - 1 + part / 100.0) / 100;
    travelled[second] = truth;
  }
  double last = 0, worst = 0;
  for (int second = 0; second < 38; ++second) {
    motion.addFix(fixOn(path, travelled[second + 1], speedAt(second + 1), second + 1));
    for (int frame = 1; frame <= 60; ++frame) {
      const double speed = motion.advance(second + frame * kFrame).speed;
      if (second > 2) worst = std::max(worst, std::abs(speed - last) * 60);
      last = speed;
    }
    if (second > 2) EXPECT_NEAR(motion.pose().routeDistance, travelled[second + 1], 0.6);
  }
  EXPECT_BELOW(worst, 6.5);
}

TEST("repeated fixes and speeds that contradict the movement do not shake the car") {
  const RoutePath path(buildRoad(kStart, 0, {{900, 0}}));
  VehicleMotion motion;
  motion.setRoute(path);
  double at = 0, lowest = 99, worst = 0, last = 0;
  for (int second = 0; second < 40; ++second) {
    at += second < 20 ? 8.2 : second == 20 ? 4.9 : second == 21 ? 7.1 : 6.0;
    const double reported = second < 20 ? 8.2 : 6.0;
    motion.addFix(fixOn(path, at, reported, second + 1));
    for (int frame = 1; frame <= 60; ++frame) {
      if (frame == 27 && second % 5 == 0) motion.addFix(fixOn(path, at, reported, second + 1.004));
      const double speed = motion.advance(second + frame * kFrame).speed;
      if (second > 3) {
        worst = std::max(worst, std::abs(speed - last) * 60);
        lowest = std::min(lowest, speed);
      }
      last = speed;
    }
  }
  EXPECT_BELOW(3.7, lowest);
  EXPECT_BELOW(worst, 7.01);
}

TEST("a stopped car does not creep or reverse") {
  const RoutePath path(buildRoad(kStart, 0, {{500, 0}}));
  VehicleMotion motion;
  motion.setRoute(path);
  for (int second = 0; second < 5; ++second) {
    motion.addFix(fixOn(path, second * 10, second == 4 ? 0 : 10, second));
    for (int frame = 1; frame <= 60; ++frame) motion.advance(second + frame * kFrame);
  }
  for (int frame = 1; frame <= 180; ++frame) motion.advance(5 + frame * kFrame);
  const double settled = motion.pose().routeDistance;
  for (int second = 8; second < 38; ++second) {
    motion.addFix(fixOn(path, 40 + (second % 2 ? 1 : -1), 0.2, second));
    double previous = motion.pose().routeDistance;
    for (int frame = 1; frame <= 60; ++frame) {
      const double now = motion.advance(second + frame * kFrame).routeDistance;
      EXPECT_TRUE(now >= previous);
      previous = now;
    }
  }
  EXPECT_BELOW(motion.pose().routeDistance - settled, 2.5);
}

TEST("losing GPS coasts, then stops instead of driving on forever") {
  const RoutePath path(buildRoad(kStart, 0, {{2000, 0}}));
  VehicleMotion motion;
  motion.setRoute(path);
  for (int second = 0; second < 5; ++second) {
    motion.addFix(fixOn(path, second * 15, 15, second));
    for (int frame = 1; frame <= 60; ++frame) motion.advance(second + frame * kFrame);
  }
  for (int frame = 1; frame <= 60 * 30; ++frame) motion.advance(5 + frame * kFrame);
  EXPECT_BELOW(motion.pose().speed, 0.2);
  EXPECT_BELOW(motion.pose().routeDistance, 60 + 15 * 8);
  EXPECT_BELOW(60 + 15 * 3, motion.pose().routeDistance);
}

TEST("a reroute glides to the new road without a jump") {
  const RoutePath first(buildRoad(kStart, 0, {{800, 0}}));
  const RoutePath second(buildRoad(offsetBy(first.coordinateAt(100), {8, 0}), 0, {{800, 0}}));
  VehicleMotion motion;
  motion.setRoute(first);
  for (int tick = 0; tick < 12; ++tick) {
    motion.addFix(fixOn(first, tick * 12, 12, tick));
    for (int frame = 1; frame <= 60; ++frame) motion.advance(tick + frame * kFrame);
  }
  const LatLng before = motion.pose().coordinate;
  motion.setRoute(second);
  LatLng previous = before;
  double largest = 0;
  for (int frame = 1; frame <= 120; ++frame) {
    const VehiclePose pose = motion.advance(12 + frame * kFrame);
    largest = std::max(largest, gap(previous, pose.coordinate));
    previous = pose.coordinate;
  }
  EXPECT_BELOW(largest, 0.35);
  EXPECT_TRUE(motion.pose().onRoute);
  EXPECT_BELOW(second.project(motion.pose().coordinate).offset, 0.2);
}

TEST("leaving the route follows the real car, not the line") {
  const RoutePath path(buildRoad(kStart, 0, {{1000, 0}}));
  const RoutePath side(buildRoad(path.coordinateAt(100), 90, {{600, 0}}));
  VehicleMotion motion;
  motion.setRoute(path);
  for (int tick = 0; tick < 10; ++tick) {
    motion.addFix(fixOn(path, tick * 10, 10, tick));
    for (int frame = 1; frame <= 60; ++frame) motion.advance(tick + frame * kFrame);
  }
  for (int tick = 10; tick < 20; ++tick) {
    motion.addFix(fixOn(side, (tick - 10) * 10, 10, tick));
    LatLng previous = motion.pose().coordinate;
    for (int frame = 1; frame <= 60; ++frame) {
      const LatLng now = motion.advance(tick + frame * kFrame).coordinate;
      EXPECT_BELOW(gap(previous, now), 0.75);
      previous = now;
    }
  }
  EXPECT_TRUE(!motion.pose().onRoute);
  EXPECT_BELOW(gap(motion.pose().coordinate, side.coordinateAt(100)), 4);
  EXPECT_NEAR(motion.pose().heading, 90, 3);
}

TEST("a far jump teleports instead of flying across the map") {
  const RoutePath path(buildRoad(kStart, 0, {{5000, 0}}));
  VehicleMotion motion;
  motion.setRoute(path);
  motion.addFix(fixOn(path, 0, 10, 0));
  motion.advance(1);
  motion.addFix(fixOn(path, 3000, 10, 1));
  EXPECT_NEAR(motion.advance(1.1).routeDistance, 3001, 3);
}

TEST("out-of-order fixes and paused frames are harmless") {
  const RoutePath path(buildRoad(kStart, 0, {{3000, 0}}));
  VehicleMotion motion;
  motion.setRoute(path);
  motion.addFix(fixOn(path, 100, 10, 10));
  motion.advance(10.5);
  motion.addFix(fixOn(path, 0, 10, 9));
  EXPECT_BELOW(99, motion.advance(10.6).routeDistance);
  motion.addFix(fixOn(path, 1300, 10, 130));
  EXPECT_NEAR(motion.advance(130.5).routeDistance, 1305, 2);
  EXPECT_TRUE(motion.advance(100).valid);
}

int main() {
  for (const TestCase& test : testCases()) {
    const int before = failureCount();
    test.body();
    std::printf("%s  %s\n", failureCount() == before ? "ok  " : "FAIL", test.name.c_str());
  }
  std::printf("%d failure(s)\n", failureCount());
  return failureCount() == 0 ? 0 : 1;
}
