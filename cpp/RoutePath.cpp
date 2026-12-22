#include "RoutePath.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace rnmbn {

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kMetersPerDegree = 6371008.8 * kPi / 180.0;
constexpr double kMinimumSegment = 0.01;
constexpr double kHeadingBehind = 4.0;
constexpr double kHeadingAhead = 8.0;
constexpr double kMinimumChord = 2.0;

double radians(double degrees) { return degrees * kPi / 180.0; }

double mercatorNorthing(double latitude) {
  return std::log(std::tan(kPi / 4 + radians(std::clamp(latitude, -85.0, 85.0)) / 2));
}

double latitudeAt(double northing) {
  return (2 * std::atan(std::exp(northing)) - kPi / 2) * 180.0 / kPi;
}

double drawnLength(LatLng from, LatLng to) {
  return std::hypot(radians(wrapDegrees(to.longitude - from.longitude)),
                    mercatorNorthing(to.latitude) - mercatorNorthing(from.latitude));
}
}

MapArea MapArea::around(LatLng point) {
  const double x = radians(point.longitude);
  const double y = mercatorNorthing(point.latitude);
  return {x, x, y, y};
}

MapArea MapArea::including(const MapArea& other) const {
  const double middle = (west + east) / 2;
  const double shift =
      std::round((middle - (other.west + other.east) / 2) / (2 * kPi)) * 2 * kPi;
  return {std::min(west, other.west + shift), std::max(east, other.east + shift),
          std::min(south, other.south), std::max(north, other.north)};
}

LatLng MapArea::center() const {
  return {latitudeAt((south + north) / 2), wrapDegrees((west + east) / 2 * 180.0 / kPi)};
}

double wrapDegrees(double degrees) {
  double wrapped = std::fmod(degrees + 180.0, 360.0);
  if (wrapped < 0) wrapped += 360.0;
  return wrapped - 180.0;
}

double normalizeHeading(double degrees) {
  const double heading = std::fmod(degrees, 360.0);
  return heading < 0 ? heading + 360.0 : heading;
}

Meters metersBetween(LatLng from, LatLng to) {
  const double scale = std::cos(radians((from.latitude + to.latitude) / 2));
  return {wrapDegrees(to.longitude - from.longitude) * kMetersPerDegree * scale,
          (to.latitude - from.latitude) * kMetersPerDegree};
}

LatLng offsetBy(LatLng origin, Meters offset) {
  const double latitude = origin.latitude + offset.north / kMetersPerDegree;
  const double scale = std::max(1e-6, std::cos(radians((origin.latitude + latitude) / 2)));
  return {latitude, wrapDegrees(origin.longitude + offset.east / (kMetersPerDegree * scale))};
}

double lengthOf(Meters vector) { return std::hypot(vector.east, vector.north); }

double headingOf(Meters vector) {
  return normalizeHeading(std::atan2(vector.east, vector.north) * 180.0 / kPi);
}

RoutePath::RoutePath(const std::vector<LatLng>& coordinates) {
  for (const LatLng& point : coordinates) {
    if (!std::isfinite(point.latitude) || !std::isfinite(point.longitude)) continue;
    if (points_.empty()) {
      points_.push_back(point);
      cumulative_.push_back(0);
      drawn_.push_back(0);
      continue;
    }
    const double segment = lengthOf(metersBetween(points_.back(), point));
    if (segment < kMinimumSegment) continue;
    drawn_.push_back(drawn_.back() + drawnLength(points_.back(), point));
    points_.push_back(point);
    cumulative_.push_back(cumulative_.back() + segment);
  }
  for (std::size_t index = points_.size(); index-- > 0;) {
    const MapArea point = MapArea::around(points_[index]);
    remaining_.push_back(remaining_.empty() ? point : remaining_.back().including(point));
  }
  std::reverse(remaining_.begin(), remaining_.end());
}

std::size_t RoutePath::segmentAt(double distance) const {
  const auto next = std::upper_bound(cumulative_.begin(), cumulative_.end(), distance);
  const auto index = static_cast<std::size_t>(std::distance(cumulative_.begin(), next));
  return std::clamp<std::size_t>(index, 1, points_.size() - 1) - 1;
}

LatLng RoutePath::coordinateAt(double distance) const {
  if (points_.empty()) return {};
  if (empty()) return points_.front();
  const double clamped = std::clamp(distance, 0.0, length());
  const std::size_t index = segmentAt(clamped);
  const double span = cumulative_[index + 1] - cumulative_[index];
  const double fraction = (clamped - cumulative_[index]) / span;
  const Meters segment = metersBetween(points_[index], points_[index + 1]);
  return offsetBy(points_[index], {segment.east * fraction, segment.north * fraction});
}

double RoutePath::headingAt(double distance) const {
  if (empty()) return 0;
  const double clamped = std::clamp(distance, 0.0, length());
  const Meters chord = metersBetween(coordinateAt(clamped - kHeadingBehind),
                                     coordinateAt(clamped + kHeadingAhead));
  if (lengthOf(chord) >= kMinimumChord) return headingOf(chord);
  const std::size_t index = segmentAt(clamped);
  return headingOf(metersBetween(points_[index], points_[index + 1]));
}

double RoutePath::drawnFractionAt(double distance) const {
  if (empty() || drawn_.back() <= 0) return 0;
  const double clamped = std::clamp(distance, 0.0, length());
  const std::size_t index = segmentAt(clamped);
  const double fraction =
      (clamped - cumulative_[index]) / (cumulative_[index + 1] - cumulative_[index]);
  return (drawn_[index] + (drawn_[index + 1] - drawn_[index]) * fraction) / drawn_.back();
}

MapArea RoutePath::areaFrom(double distance) const {
  if (points_.empty()) return {};
  const MapArea here = MapArea::around(coordinateAt(distance));
  if (empty()) return here;
  return remaining_[segmentAt(std::clamp(distance, 0.0, length())) + 1].including(here);
}

RoutePath::Projection RoutePath::projectRange(LatLng point, std::size_t first,
                                              std::size_t last) const {
  Projection best{0, std::numeric_limits<double>::infinity()};
  for (std::size_t index = first; index <= last; ++index) {
    const Meters segment = metersBetween(points_[index], points_[index + 1]);
    const Meters target = metersBetween(points_[index], point);
    const double squared = segment.east * segment.east + segment.north * segment.north;
    const double fraction = std::clamp(
        (target.east * segment.east + target.north * segment.north) / squared, 0.0, 1.0);
    const double offset = std::hypot(target.east - segment.east * fraction,
                                     target.north - segment.north * fraction);
    if (offset < best.offset) {
      best = {cumulative_[index] + (cumulative_[index + 1] - cumulative_[index]) * fraction, offset};
    }
  }
  return best;
}

RoutePath::Projection RoutePath::project(LatLng point) const {
  if (empty()) return {0, std::numeric_limits<double>::infinity()};
  return projectRange(point, 0, points_.size() - 2);
}

RoutePath::Projection RoutePath::firstNear(LatLng point, double from, double to,
                                           double tolerance) const {
  const auto first = std::lower_bound(cumulative_.begin(), cumulative_.end(), from);
  for (auto at = first; at != cumulative_.end() && *at <= to; ++at) {
    const auto index = static_cast<std::size_t>(std::distance(cumulative_.begin(), at));
    const double offset = lengthOf(metersBetween(points_[index], point));
    if (offset <= tolerance) return {*at, offset};
  }
  return {0, std::numeric_limits<double>::infinity()};
}

RoutePath::Projection RoutePath::projectNear(LatLng point, double distance, double behind,
                                             double ahead) const {
  if (empty()) return {0, std::numeric_limits<double>::infinity()};
  return projectRange(point, segmentAt(std::max(0.0, distance - behind)),
                      segmentAt(std::min(length(), distance + ahead)));
}

}
