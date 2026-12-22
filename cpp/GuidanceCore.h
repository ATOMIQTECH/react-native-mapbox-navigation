#ifndef RNMBN_GUIDANCE_CORE_H
#define RNMBN_GUIDANCE_CORE_H

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct RNMBNGuidance RNMBNGuidance;

typedef struct {
  double latitude;
  double longitude;
  double expectedDistance;
  double angle;
  bool isArrival;
} RNMBNManeuver;

typedef enum {
  RNMBNTrafficControlNone = 0,
  RNMBNTrafficControlSignal = 1,
  RNMBNTrafficControlStop = 2,
  RNMBNTrafficControlYield = 3,
  RNMBNTrafficControlRailway = 4
} RNMBNTrafficControlKind;

typedef struct {
  double latitude;
  double longitude;
  double stepStart;
  double stepLength;
  RNMBNTrafficControlKind control;
} RNMBNIntersection;

typedef struct {
  double latitude;
  double longitude;
  double distance;
  RNMBNTrafficControlKind kind;
} RNMBNTrafficControl;

typedef struct {
  double latitude;
  double longitude;
  double speed;
  double heading;
  double timestamp;
} RNMBNFix;

typedef struct {
  double width;
  double height;
  double insetTop;
  double insetLeft;
  double insetBottom;
  double insetRight;
  double pitchOverride;
  double zoomOverride;
  double pixelRatio;
  bool overview;
  bool followsCamera;
} RNMBNViewport;

typedef struct {
  double latitude;
  double longitude;
  double zoom;
  double pitch;
  double bearing;
  double paddingTop;
  double paddingLeft;
  double paddingBottom;
  double paddingRight;
} RNMBNCamera;

typedef struct {
  double latitude;
  double longitude;
  double heading;
  double speed;
  double routeDistance;
  double routeFraction;
  size_t passedTrafficControls;
  bool onRoute;
  bool hasVehicle;
  bool hasCamera;
  bool needsDraw;
  RNMBNCamera camera;
} RNMBNFrame;

RNMBNGuidance *rnmbn_guidance_create(void);
void rnmbn_guidance_destroy(RNMBNGuidance *guidance);
void rnmbn_guidance_reset(RNMBNGuidance *guidance);
void rnmbn_guidance_set_route(RNMBNGuidance *guidance, const double *latitudeLongitudePairs,
                              size_t pointCount, const RNMBNManeuver *maneuvers,
                              size_t maneuverCount, const RNMBNIntersection *intersections,
                              size_t intersectionCount);
size_t rnmbn_guidance_traffic_controls(const RNMBNGuidance *guidance, RNMBNTrafficControl *output,
                                       size_t capacity);
bool rnmbn_guidance_next_traffic_control(const RNMBNGuidance *guidance,
                                         RNMBNTrafficControl *output);
void rnmbn_guidance_add_fix(RNMBNGuidance *guidance, RNMBNFix fix);
void rnmbn_guidance_start_camera(RNMBNGuidance *guidance, RNMBNCamera current);
RNMBNFrame rnmbn_guidance_advance(RNMBNGuidance *guidance, RNMBNViewport viewport, double now);

#ifdef __cplusplus
}
#endif

#endif
