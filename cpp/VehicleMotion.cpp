#include "VehicleMotion.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace rnmbn {

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kTrackingRate = 2.2;
constexpr double kHeadingRate = 6.0;
constexpr double kBlendRate = 3.5;
constexpr double kMaximumAcceleration = 7.0;
constexpr double kMaximumEstimatedAcceleration = 3.5;
constexpr double kAccelerationHorizon = 1.2;
constexpr double kMaximumLead = 2.0;
constexpr double kCoastUntil = 3.0;
constexpr double kStopAfter = 8.0;
constexpr double kStandstillSpeed = 0.5;
constexpr double kRouteCaptureOffset = 10.0;
constexpr double kRouteReleaseOffset = 15.0;
constexpr double kSearchBehind = 80.0;
constexpr double kSearchAhead = 250.0;
constexpr double kJumpDistance = 120.0;
constexpr double kDirectionSpeed = 1.5;
constexpr double kTurningPenalty = 3.0;
constexpr double kWrongWayPenalty = 40.0;
constexpr int kWrongWayFixes = 3;
constexpr double kMeasurableMove = 8.0;
constexpr double kStandstillNoise = 8.0;
constexpr double kStandstillWeight = 0.2;
constexpr int kStrayFixes = 2;
constexpr double kRelocation = 30.0;
constexpr double kRelocationAfterGap = 10.0;
constexpr double kOvershoot = 8.0;
constexpr double kMaximumStep = 1.0 / 60.0;
constexpr double kMaximumGap = 2.0;
constexpr double kHeadingLead = 0.3;
constexpr double kMaximumSpan = 2.5;
constexpr double kRepeatedFixInterval = 0.25;
constexpr double kSpeedTolerance = 0.3;

Meters along(double heading, double distance) {
  const double angle = heading * kPi / 180.0;
  return {std::sin(angle) * distance, std::cos(angle) * distance};
}
}

void VehicleMotion::reset() { *this = VehicleMotion(); }

void VehicleMotion::setRoute(RoutePath path) {
  path_ = std::move(path);
  matchedTravel_ = 0;
  wrongWayFixes_ = 0;
  standingFixes_ = 0;
  if (!hasFix_) return;
  const std::optional<double> direction = directionOf(fix_);
  const RoutePath::Projection projection = path_.projectOntoPass(
      fix_.coordinate, {0, direction, kTurningPenalty, kRouteCaptureOffset}, path_.length(), path_.length());
  const bool captured = projection.offset <= kRouteCaptureOffset &&
                        !(direction && path_.opposes(*direction, projection.distance));
  if (captured) {
    const double lead = travel_ - fixTravel_;
    fixTravel_ = projection.distance;
    matchedTravel_ = fixTravel_;
    rebase(true, std::clamp(projection.distance + lead, 0.0, path_.length()), {});
  } else {
    fixTravel_ = 0;
    rebase(false, hasClock_ ? extrapolatedTravel(clock_) : 0, fix_.coordinate);
  }
}

void VehicleMotion::rebase(bool onRoute, double routeDistance, LatLng freeAnchor) {
  onRoute_ = onRoute;
  hasPrevious_ = false;
  travel_ = routeDistance;
  freeAnchor_ = freeAnchor;
  blend_ = {};
  blendRate_ = {};
  if (!pose_.valid) return;
  const Meters gap = metersBetween(basePosition(), pose_.coordinate);
  if (lengthOf(gap) > kJumpDistance) {
    heading_ = baseHeading();
    headingRate_ = 0;
    return;
  }
  const Meters base = along(baseHeading(), speed_);
  blend_ = gap;
  blendRate_ = {velocity_.east - base.east, velocity_.north - base.north};
}

std::optional<double> VehicleMotion::matchedDistance() const {
  if (!hasFix_ || !onRoute_) return std::nullopt;
  return fixTravel_;
}

double VehicleMotion::baseHeading() const {
  return onRoute_ ? path_.headingAt(travel_) : fix_.heading;
}

LatLng VehicleMotion::basePosition() const {
  if (onRoute_) return path_.coordinateAt(travel_);
  return offsetBy(freeAnchor_, along(fix_.heading, travel_));
}

std::optional<double> VehicleMotion::directionOf(const VehicleFix& fix) {
  if (!fix.hasHeading || fix.speed < kDirectionSpeed) return std::nullopt;
  return fix.heading;
}

RoutePath::Projection VehicleMotion::match(const VehicleFix& fix, std::optional<double> direction,
                                           double predicted) {
  const double reach = onRoute_ ? kRouteReleaseOffset : kRouteCaptureOffset;
  const auto anywhere = [&](double oppositePenalty) {
    return path_.projectOntoPass(fix.coordinate, {predicted, direction, oppositePenalty, reach},
                                 path_.length(), path_.length());
  };
  RoutePath::Projection projection =
      onRoute_ ? path_.projectOntoPass(fix.coordinate,
                                       {predicted, direction, kTurningPenalty, reach},
                                       kSearchBehind, kSearchAhead)
               : anywhere(kTurningPenalty);
  if (onRoute_ && projection.offset > reach) projection = anywhere(kTurningPenalty);
  if (!direction) return projection;
  const bool isWrongWay = projection.offset <= reach &&
                          path_.opposes(*direction, projection.distance);
  wrongWayFixes_ = isWrongWay ? wrongWayFixes_ + 1 : 0;
  return wrongWayFixes_ < kWrongWayFixes ? projection : anywhere(kWrongWayPenalty);
}

double VehicleMotion::settledAt(double distance) {
  const double drift = distance - fixTravel_;
  strayFixes_ = standingFixes_ > 1 && std::abs(drift) > kStandstillNoise ? strayFixes_ + 1 : 0;
  if (standingFixes_ < 2 || strayFixes_ >= kStrayFixes) return distance;
  return fixTravel_ + kStandstillWeight * std::clamp(drift, -kStandstillNoise, kStandstillNoise);
}

void VehicleMotion::addFix(const VehicleFix& next) {
  if (!std::isfinite(next.coordinate.latitude) || !std::isfinite(next.coordinate.longitude)) return;
  if (hasFix_ && next.timestamp <= fix_.timestamp) return;
  if (hasFix_ && onRoute_ && next.timestamp - fix_.timestamp < kRepeatedFixInterval) return;

  VehicleFix fix = next;
  fix.speed = std::isfinite(fix.speed) && fix.speed > kStandstillSpeed ? fix.speed : 0;
  const double interval = hasFix_ ? fix.timestamp - fix_.timestamp : 0;
  const bool measuresHeading = next.hasHeading && std::isfinite(next.heading);
  bool showsDirection = measuresHeading;
  if (!measuresHeading) {
    fix.heading = fix_.heading;
    fix.hasHeading = fix_.hasHeading;
    const Meters move = metersBetween(fix_.coordinate, fix.coordinate);
    if (hasFix_ && lengthOf(move) > kMeasurableMove) {
      fix.heading = normalizeHeading(std::atan2(move.east, move.north) * 180.0 / kPi);
      fix.hasHeading = true;
      showsDirection = true;
    }
  }

  const double predicted = onRoute_ ? fixTravel_ + extrapolatedTravel(fix.timestamp) : matchedTravel_;
  if (hasFix_ && interval < kStopAfter) {
    const double measured = (fix.speed - fix_.speed) / std::max(interval, 0.2);
    acceleration_ = std::clamp((acceleration_ + measured) / 2, -kMaximumEstimatedAcceleration,
                               kMaximumEstimatedAcceleration);
  } else {
    acceleration_ = 0;
  }
  if (fix.speed == 0) acceleration_ = 0;

  std::optional<double> direction;
  if (showsDirection) direction = directionOf(fix);
  RoutePath::Projection projection = match(fix, direction, predicted);
  const bool opposite = direction && (!onRoute_ || wrongWayFixes_ >= kWrongWayFixes) &&
                        path_.opposes(*direction, projection.distance);
  const bool follows =
      projection.offset <= (onRoute_ ? kRouteReleaseOffset : kRouteCaptureOffset) && !opposite;
  if (follows && !measuresHeading) {
    fix.heading = path_.headingAt(projection.distance);
    fix.hasHeading = true;
  }
  if (!fix.hasHeading) {
    fix.speed = 0;
    acceleration_ = 0;
  }

  const bool first = !hasFix_;
  const bool wasOnRoute = onRoute_;
  const VehicleFix previous = fix_;
  fix_ = fix;
  hasFix_ = true;

  if (follows) {
    standingFixes_ = wasOnRoute && fix.speed == 0 && next.speed >= 0 ? standingFixes_ + 1 : 0;
    projection.distance = settledAt(projection.distance);
    const bool continues = hasPrevious_;
    const bool relocated = std::abs(projection.distance - predicted) > kRelocation;
    hasPrevious_ = !first && wasOnRoute && !relocated && interval <= kMaximumSpan;
    previousTravel_ = std::min(fixTravel_, projection.distance);
    previousTimestamp_ = previous.timestamp;
    fixTravel_ = projection.distance;
    matchedTravel_ = fixTravel_;
    if (hasPrevious_) {
      const double average = (fixTravel_ - previousTravel_) / interval;
      entrySpeed_ = std::min(continues ? exitSpeed_ : previous.speed, 3 * average);
      const double steady = 2 * average - entrySpeed_;
      exitSpeed_ = std::clamp(fix.speed, std::max(0.0, std::min(average, steady) - kSpeedTolerance),
                              std::max(average, steady) + kSpeedTolerance);
      exitSpeed_ = std::min(exitSpeed_, 3 * average);
    }
    const Target target = hasClock_ ? targetAt(clock_) : Target{fixTravel_, speed_, 0};
    const double expected = std::clamp(target.travel, 0.0, path_.length());
    const double tolerance = interval > kMaximumSpan ? kRelocationAfterGap : kRelocation;
    const bool overshot = standingFixes_ > 0 && travel_ - expected > kOvershoot;
    if (first || !wasOnRoute) {
      rebase(true, first ? fixTravel_ : expected, {});
    } else if (overshot || std::abs(expected - travel_) > tolerance) {
      speed_ = target.speed;
      rebase(true, expected, {});
    }
  } else {
    standingFixes_ = 0;
    fixTravel_ = 0;
    rebase(false, hasClock_ ? extrapolatedTravel(clock_) : 0, fix.coordinate);
  }

  if (first) {
    speed_ = fix.speed;
    heading_ = onRoute_ ? path_.headingAt(travel_) : fix.heading;
    pose_ = {basePosition(), normalizeHeading(heading_), speed_, travel_, onRoute_, true};
  }
}

double VehicleMotion::extrapolatedSpeed(double now) const {
  const double age = std::max(-kMaximumLead, now - fix_.timestamp);
  const double base =
      std::max(0.0, fix_.speed + acceleration_ * std::min(age, kAccelerationHorizon));
  if (age <= kCoastUntil) return base;
  return base * std::max(0.0, 1 - (age - kCoastUntil) / (kStopAfter - kCoastUntil));
}

double VehicleMotion::extrapolatedTravel(double now) const {
  const double age = std::max(-kMaximumLead, now - fix_.timestamp);
  if (age < 0) {
    const double before = std::max(0.0, fix_.speed + acceleration_ * age);
    return (fix_.speed + before) / 2 * age;
  }
  double ramp = std::min(age, kAccelerationHorizon);
  if (acceleration_ < 0) ramp = std::min(ramp, fix_.speed / -acceleration_);
  const double cruise = std::max(0.0, fix_.speed + acceleration_ * std::min(age, kAccelerationHorizon));
  double travel = fix_.speed * ramp + acceleration_ * ramp * ramp / 2;
  travel += cruise * std::max(0.0, std::min(age, kCoastUntil) - kAccelerationHorizon);
  if (age > kCoastUntil) {
    const double span = kStopAfter - kCoastUntil;
    const double fraction = std::min(1.0, (age - kCoastUntil) / span);
    travel += cruise * span * (fraction - fraction * fraction / 2);
  }
  return travel;
}

bool VehicleMotion::isBetweenFixes(double now) const {
  return onRoute_ && hasPrevious_ && now >= previousTimestamp_ && now < fix_.timestamp;
}

VehicleMotion::Target VehicleMotion::targetAt(double now) const {
  if (!isBetweenFixes(now)) return {fixTravel_ + extrapolatedTravel(now), extrapolatedSpeed(now), 0};
  const double span = fix_.timestamp - previousTimestamp_;
  const double distance = fixTravel_ - previousTravel_;
  const double average = distance / span;
  const double u = (now - previousTimestamp_) / span;
  const double curve = entrySpeed_ + exitSpeed_ - 2 * average;
  const double bend = 3 * average - 2 * entrySpeed_ - exitSpeed_;
  return {previousTravel_ + span * u * (entrySpeed_ + u * (bend + u * curve)),
          entrySpeed_ + u * (2 * bend + u * 3 * curve), (2 * bend + 6 * curve * u) / span};
}

VehiclePose VehicleMotion::advance(double now) {
  if (!hasFix_ || (hasClock_ && now <= clock_)) return pose_;
  if (!hasClock_ || now - clock_ > kMaximumGap) {
    hasClock_ = true;
    const Target target = targetAt(now);
    travel_ = target.travel;
    speed_ = target.speed;
    if (onRoute_) {
      travel_ = std::clamp(travel_, 0.0, path_.length());
      heading_ = path_.headingAt(travel_);
    }
    headingRate_ = 0;
    blend_ = {};
    blendRate_ = {};
    clock_ = now;
  }
  while (clock_ < now) {
    const double elapsed = std::min(kMaximumStep, now - clock_);
    clock_ = now - clock_ <= kMaximumStep ? now : clock_ + elapsed;
    step(clock_, elapsed);
  }
  const Meters settled = along(baseHeading(), speed_);
  velocity_ = {settled.east + blendRate_.east, settled.north + blendRate_.north};
  pose_ = {offsetBy(basePosition(), blend_), normalizeHeading(heading_), speed_, travel_, onRoute_, true};
  return pose_;
}

void VehicleMotion::step(double now, double elapsed) {
  Target target = targetAt(now);
  if (onRoute_) target.travel = std::clamp(target.travel, 0.0, path_.length());
  const double pull = target.acceleration + kTrackingRate * kTrackingRate * (target.travel - travel_) +
                      2 * kTrackingRate * (target.speed - speed_);
  speed_ += std::clamp(pull, -kMaximumAcceleration, kMaximumAcceleration) * elapsed;
  speed_ = std::max(0.0, speed_);
  travel_ += speed_ * elapsed;
  if (onRoute_ && travel_ >= path_.length()) {
    travel_ = path_.length();
    speed_ = 0;
  }

  const auto settle = [elapsed](double& value, double& rate) {
    rate -= (kBlendRate * kBlendRate * value + 2 * kBlendRate * rate) * elapsed;
    value += rate * elapsed;
  };
  settle(blend_.east, blendRate_.east);
  settle(blend_.north, blendRate_.north);

  double desired = heading_;
  if (onRoute_) {
    desired = path_.headingAt(travel_ + speed_ * kHeadingLead);
  } else if (fix_.speed > 0) {
    desired = fix_.heading;
  }
  const double error = wrapDegrees(desired - heading_);
  headingRate_ += (kHeadingRate * kHeadingRate * error - 2 * kHeadingRate * headingRate_) * elapsed;
  heading_ += headingRate_ * elapsed;
}

}
