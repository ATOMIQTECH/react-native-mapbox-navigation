#pragma once

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

#include "../RoutePath.h"
#include "../VehicleMotion.h"

struct Bend {
  double length;
  double degrees;
};

struct Truth {
  double time;
  double distance;
  double speed;
};

struct Delivery {
  double arrival;
  rnmbn::VehicleFix fix;
};

struct Drive {
  rnmbn::RoutePath path;
  std::vector<Truth> truth;
  std::vector<Delivery> deliveries;
};

inline std::vector<rnmbn::LatLng> buildRoad(rnmbn::LatLng start, double heading,
                                            const std::vector<Bend>& bends) {
  std::vector<rnmbn::LatLng> road{start};
  for (const Bend& bend : bends) {
    const int steps = std::max(1, static_cast<int>(bend.length / 2));
    for (int i = 0; i < steps; ++i) {
      heading += bend.degrees / steps;
      const double angle = heading * M_PI / 180;
      const double span = bend.length / steps;
      road.push_back(rnmbn::offsetBy(road.back(), {std::sin(angle) * span, std::cos(angle) * span}));
    }
  }
  return road;
}

inline std::vector<Bend> cityBends() {
  return {{200, 0}, {15.7, 90}, {150, 0}, {37.7, -180}, {14.1, 90}, {250, 0}};
}

inline double safeSpeed(const rnmbn::RoutePath& path, double distance) {
  double limit = 14;
  for (double ahead = 0; ahead < 60; ahead += 4) {
    const double turn = std::abs(rnmbn::wrapDegrees(path.headingAt(distance + ahead + 6) -
                                                    path.headingAt(distance + ahead)));
    if (turn < 5) continue;
    const double radius = 6 / (turn * M_PI / 180);
    limit = std::min(limit, std::sqrt(2.5 * radius + 2 * 2.5 * ahead));
  }
  return limit;
}

inline Drive cityDrive(unsigned seed, rnmbn::LatLng start = {-1.9441, 30.0619}) {
  Drive drive;
  drive.path = rnmbn::RoutePath(buildRoad(start, 40, cityBends()));
  std::mt19937 engine(seed);
  std::normal_distribution<double> alongNoise(0, 1.5);
  std::normal_distribution<double> speedNoise(0, 0.3);
  std::uniform_real_distribution<double> latency(0.15, 0.4);
  double time = 0;
  double distance = 0;
  double speed = 0;
  double nextFix = 0;
  while (distance < drive.path.length() - 20 && time < 200) {
    drive.truth.push_back({time, distance, speed});
    if (time >= nextFix) {
      const double measured = std::max(0.0, distance + alongNoise(engine));
      drive.deliveries.push_back({time + latency(engine),
                                  {drive.path.coordinateAt(measured),
                                   std::max(0.0, speed + speedNoise(engine)),
                                   drive.path.headingAt(measured), true, time}});
      nextFix += 1;
    }
    const double pull = std::clamp((safeSpeed(drive.path, distance) - speed) * 2, -3.0, 2.0);
    speed = std::max(0.0, speed + pull / 60);
    distance += speed / 60;
    time += 1.0 / 60;
  }
  return drive;
}

constexpr double kFrame = 1.0 / 60;
const rnmbn::LatLng kStart{-1.9441, 30.0619};

inline rnmbn::VehicleFix fixOn(const rnmbn::RoutePath& path, double distance, double speed, double time) {
  return {path.coordinateAt(distance), speed, path.headingAt(distance), true, time};
}

inline rnmbn::RoutePath outAndBack(double turnsAt) {
  std::vector<rnmbn::LatLng> road = buildRoad(kStart, 0, {{turnsAt, 0}});
  for (std::size_t index = road.size(); index-- > 0;) road.push_back(rnmbn::offsetBy(road[index], {1, 0}));
  return rnmbn::RoutePath(road);
}

inline double gap(rnmbn::LatLng a, rnmbn::LatLng b) { return rnmbn::lengthOf(rnmbn::metersBetween(a, b)); }
