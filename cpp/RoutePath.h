#pragma once

#include <cstddef>
#include <limits>
#include <optional>
#include <vector>

namespace rnmbn {

struct LatLng {
  double latitude = 0;
  double longitude = 0;
};

struct Meters {
  double east = 0;
  double north = 0;
};

struct MapArea {
  double west = 0;
  double east = 0;
  double south = 0;
  double north = 0;

  static MapArea around(LatLng point);
  MapArea including(const MapArea& other) const;
  LatLng center() const;
};

double wrapDegrees(double degrees);
double normalizeHeading(double degrees);
Meters metersBetween(LatLng from, LatLng to);
LatLng offsetBy(LatLng origin, Meters offset);
double lengthOf(Meters vector);
double headingOf(Meters vector);

class RoutePath {
 public:
  struct Projection {
    double distance = 0;
    double offset = 0;
  };

  struct PassHint {
    double expected = 0;
    std::optional<double> heading;
    double oppositePenalty = 0;
    double reach = std::numeric_limits<double>::infinity();
  };

  RoutePath() = default;
  explicit RoutePath(const std::vector<LatLng>& coordinates);

  bool empty() const { return points_.size() < 2; }
  double length() const { return empty() ? 0 : cumulative_.back(); }
  LatLng coordinateAt(double distance) const;
  double headingAt(double distance) const;
  bool opposes(double heading, double distance) const;
  double drawnFractionAt(double distance) const;
  MapArea areaFrom(double distance) const;
  Projection project(LatLng point) const;
  Projection firstNear(LatLng point, double from, double to, double tolerance) const;
  Projection projectNear(LatLng point, double distance, double behind, double ahead) const;
  Projection projectOntoPass(LatLng point, const PassHint& hint, double behind, double ahead) const;

 private:
  std::size_t segmentAt(double distance) const;
  Projection projectOnto(std::size_t segment, LatLng point) const;
  Projection projectRange(LatLng point, std::size_t first, std::size_t last) const;

  std::vector<LatLng> points_;
  std::vector<double> cumulative_;
  std::vector<double> drawn_;
  std::vector<MapArea> remaining_;
};

}
