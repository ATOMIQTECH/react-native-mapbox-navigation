#include "GuidanceCamera.h"

#include <algorithm>
#include <cmath>

namespace rnmbn {

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kEarthCircumference = 40075016.686;
constexpr double kTileSize = 512.0;
constexpr double kMinimumZoom = 13.0;
constexpr double kCruiseMaximumZoom = 16.6;
constexpr double kManeuverMaximumZoom = 17.3;
constexpr double kCameraDistanceInHeights = 1.5;
constexpr double kCruisePitch = 50.0;
constexpr double kManeuverPitch = 38.0;
constexpr double kComplexManeuverPitch = 25.0;
constexpr double kArrivalPitch = 30.0;
constexpr double kCruiseSeconds = 34.0;
constexpr double kMinimumLookahead = 420.0;
constexpr double kMaximumLookahead = 1400.0;
constexpr double kManeuverMargin = 45.0;
constexpr double kMinimumManeuverSpan = 90.0;
constexpr double kChainedManeuverGap = 160.0;
constexpr double kSidewaysLead = 45.0;
constexpr double kSidewaysMargin = 20.0;
constexpr double kEdgePoints = 24.0;
constexpr double kManeuverSeconds = 14.0;
constexpr double kManeuverEnterMinimum = 160.0;
constexpr double kManeuverExitFactor = 1.25;
constexpr double kArrivalLookahead = 70.0;
constexpr double kPuckHeightFraction = 0.24;
constexpr double kOverviewVerticalMargin = 36.0;
constexpr double kOverviewSideMargin = 64.0;
constexpr double kOverviewMinimumZoom = 2.0;
constexpr double kOverviewMaximumZoom = 16.0;
constexpr double kZoomStiffness = 1.6;
constexpr double kPitchStiffness = 1.8;
constexpr double kBearingStiffness = 5.0;
constexpr double kPaddingStiffness = 6.0;
constexpr double kEntrySeconds = 0.9;
constexpr double kMaximumStep = 1.0 / 60.0;
constexpr double kMaximumGap = 2.0;

double zoomForSpan(double metersPerPoint, double latitude) {
  const double scale = std::cos(latitude * kPi / 180.0) * kEarthCircumference;
  return std::log2(scale / (kTileSize * std::max(0.01, metersPerPoint)));
}

double groundPointsAhead(double screenPoints, double pitch, double height) {
  const double angle = pitch * kPi / 180.0;
  const double distance = kCameraDistanceInHeights * height;
  const double horizon = distance * std::cos(angle) - screenPoints * std::sin(angle);
  return distance * screenPoints / std::max(horizon, 0.15 * distance);
}

double metersPerPointForOffset(double sideways, double ahead, double pitch, double halfWidth,
                               double height) {
  const double distance = kCameraDistanceInHeights * height;
  return (sideways * distance / std::max(1.0, halfWidth) -
          ahead * std::sin(pitch * kPi / 180.0)) /
         distance;
}

bool isChained(const CameraGuidance& guidance) {
  return guidance.distanceToNextManeuver >= 0 &&
         guidance.distanceToNextManeuver < kChainedManeuverGap;
}

bool isFinite(const CameraViewport& viewport) {
  const CameraInsets& insets = viewport.insets;
  return std::isfinite(viewport.width + viewport.height + insets.top + insets.left + insets.bottom +
                       insets.right);
}

double easeInOut(double fraction) {
  const double clamped = std::clamp(fraction, 0.0, 1.0);
  return clamped * clamped * clamped * (clamped * (clamped * 6 - 15) + 10);
}
}

double metersPerPoint(double zoom, double latitude) {
  return std::cos(latitude * kPi / 180.0) * kEarthCircumference / (kTileSize * std::exp2(zoom));
}

void GuidanceCamera::Spring::advance(double target, double stiffness, double elapsed) {
  rate += (stiffness * stiffness * (target - value) - 2 * stiffness * rate) * elapsed;
  value += rate * elapsed;
}

void GuidanceCamera::reset() { *this = GuidanceCamera(); }

void GuidanceCamera::startFrom(const CameraFrame& current) {
  if (!current.valid) {
    reset();
    return;
  }
  zoom_ = {current.zoom, 0};
  pitch_ = {current.pitch, 0};
  bearing_ = {current.bearing, 0};
  paddingTop_ = {current.padding.top, 0};
  paddingLeft_ = {current.padding.left, 0};
  paddingBottom_ = {current.padding.bottom, 0};
  paddingRight_ = {current.padding.right, 0};
  entryCenter_ = current.center;
  started_ = true;
  entering_ = true;
  entryStart_ = -1;
  framingManeuver_ = false;
}

double GuidanceCamera::targetLookahead(const VehiclePose& pose, const CameraGuidance& guidance) {
  const double cruise =
      std::clamp(pose.speed * kCruiseSeconds, kMinimumLookahead, kMaximumLookahead);
  if (guidance.isFinalApproach && guidance.distanceToManeuver >= 0) {
    return std::clamp(guidance.distanceToManeuver + kManeuverMargin, kArrivalLookahead, cruise);
  }
  if (guidance.distanceToManeuver < 0) {
    framingManeuver_ = false;
    return cruise;
  }
  const double enter = std::max(kManeuverEnterMinimum, pose.speed * kManeuverSeconds);
  framingManeuver_ =
      guidance.distanceToManeuver < (framingManeuver_ ? enter * kManeuverExitFactor : enter);
  if (!framingManeuver_) return cruise;
  double span = guidance.distanceToManeuver + kManeuverMargin;
  if (isChained(guidance)) {
    const double turn = guidance.maneuverAngle * kPi / 180.0;
    span += std::max(0.0, guidance.distanceToNextManeuver * std::cos(turn));
  }
  return std::clamp(span, kMinimumManeuverSpan, cruise);
}

double GuidanceCamera::targetPitch(const CameraGuidance& guidance) const {
  if (guidance.isFinalApproach) return kArrivalPitch;
  if (!framingManeuver_) return kCruisePitch;
  return isChained(guidance) || std::abs(guidance.maneuverAngle) > 120 ? kComplexManeuverPitch : kManeuverPitch;
}

double GuidanceCamera::sidewaysSpan(const CameraGuidance& guidance) const {
  if (!framingManeuver_ || guidance.isFinalApproach) return 0;
  const double turn = std::abs(std::sin(guidance.maneuverAngle * kPi / 180.0));
  if (isChained(guidance)) return guidance.distanceToNextManeuver * turn + kSidewaysMargin;
  return kSidewaysLead * turn;
}

CameraFrame GuidanceCamera::advance(const VehiclePose& pose, const CameraGuidance& guidance,
                                    const CameraViewport& viewport,
                                    const CameraOverrides& overrides, double now) {
  const double usable = viewport.height - viewport.insets.top - viewport.insets.bottom;
  if (!pose.valid || !isFinite(viewport) || viewport.width <= 0 || usable <= 0) return {};

  const double lookahead = targetLookahead(pose, guidance);
  const double pitch =
      overrides.pitch ? std::clamp(*overrides.pitch, 0.0, 85.0) : targetPitch(guidance);
  const double puckFromBottom = usable * kPuckHeightFraction;
  const double ahead = usable - puckFromBottom;
  const double visible = groundPointsAhead(ahead, pitch, viewport.height);
  const double halfWidth =
      (viewport.width - viewport.insets.left - viewport.insets.right) / 2 - kEdgePoints;
  const double metersPerPoint =
      std::max(lookahead / visible,
               metersPerPointForOffset(sidewaysSpan(guidance), std::max(0.0, guidance.distanceToManeuver),
                                       pitch, halfWidth, viewport.height));
  const double closest = framingManeuver_ || guidance.isFinalApproach ? kManeuverMaximumZoom
                                                                      : kCruiseMaximumZoom;
  const double zoom = overrides.zoom
                          ? std::clamp(*overrides.zoom, 1.0, 22.0)
                          : std::clamp(zoomForSpan(metersPerPoint, pose.coordinate.latitude),
                                       kMinimumZoom, closest);
  return glide({pose.coordinate,
                zoom,
                pitch,
                pose.heading,
                {viewport.insets.top + usable - 2 * puckFromBottom, viewport.insets.left,
                 viewport.insets.bottom, viewport.insets.right}},
               now);
}

CameraFrame GuidanceCamera::overview(const VehiclePose& pose, const MapArea& area,
                                     const CameraViewport& viewport,
                                     const CameraOverrides& overrides, double now) {
  const CameraInsets padding{
      viewport.insets.top + kOverviewVerticalMargin, viewport.insets.left + kOverviewSideMargin,
      viewport.insets.bottom + kOverviewVerticalMargin,
      viewport.insets.right + kOverviewSideMargin};
  const double width = viewport.width - padding.left - padding.right;
  const double height = viewport.height - padding.top - padding.bottom;
  if (!pose.valid || !isFinite(viewport) || width <= 0 || height <= 0) return {};

  const MapArea shown = area.including(MapArea::around(pose.coordinate));
  const double radiansPerPoint =
      std::max({(shown.east - shown.west) / width, (shown.north - shown.south) / height, 1e-12});
  const double zoom =
      overrides.zoom ? std::clamp(*overrides.zoom, 1.0, 22.0)
                     : std::clamp(std::log2(2 * kPi / (kTileSize * radiansPerPoint)),
                                  kOverviewMinimumZoom, kOverviewMaximumZoom);
  framingManeuver_ = false;
  return glide({shown.center(), zoom, 0, 0, padding}, now);
}

CameraFrame GuidanceCamera::glide(const Target& target, double now) {
  const CameraInsets& padding = target.padding;
  if (!started_ || now - clock_ > kMaximumGap) {
    if (!entering_) {
      zoom_ = {target.zoom, 0};
      pitch_ = {target.pitch, 0};
      bearing_ = {target.bearing, 0};
      paddingTop_ = {padding.top, 0};
      paddingLeft_ = {padding.left, 0};
      paddingBottom_ = {padding.bottom, 0};
      paddingRight_ = {padding.right, 0};
    }
    started_ = true;
    clock_ = now;
  }
  if (entering_ && entryStart_ < 0) {
    entryStart_ = now;
    centerOffset_ = metersBetween(target.center, entryCenter_);
  }

  while (clock_ < now) {
    const double elapsed = std::min(kMaximumStep, now - clock_);
    clock_ = now - clock_ <= kMaximumStep ? now : clock_ + elapsed;
    const double hurry = entering_ ? 3.0 : 1.0;
    zoom_.advance(target.zoom, kZoomStiffness * hurry, elapsed);
    pitch_.advance(target.pitch, kPitchStiffness * hurry, elapsed);
    bearing_.advance(bearing_.value + wrapDegrees(target.bearing - bearing_.value), kBearingStiffness,
                     elapsed);
    paddingTop_.advance(padding.top, kPaddingStiffness, elapsed);
    paddingLeft_.advance(padding.left, kPaddingStiffness, elapsed);
    paddingBottom_.advance(padding.bottom, kPaddingStiffness, elapsed);
    paddingRight_.advance(padding.right, kPaddingStiffness, elapsed);
  }

  LatLng center = target.center;
  if (entering_) {
    const double remaining = 1 - easeInOut((now - entryStart_) / kEntrySeconds);
    center = offsetBy(center, {centerOffset_.east * remaining, centerOffset_.north * remaining});
    entering_ = remaining > 0;
  }
  return {center, zoom_.value, std::clamp(pitch_.value, 0.0, 85.0), normalizeHeading(bearing_.value),
          {std::max(0.0, paddingTop_.value), std::max(0.0, paddingLeft_.value),
           std::max(0.0, paddingBottom_.value), std::max(0.0, paddingRight_.value)},
          true};
}

}
