#include <jni.h>

#include <vector>

#include "GuidanceCore.h"

namespace {
constexpr jsize kManeuverStride = 5;
constexpr jsize kIntersectionStride = 5;
constexpr jsize kTrafficControlStride = 4;
constexpr jsize kViewportSize = 11;
constexpr jsize kCameraSize = 9;
constexpr jsize kFrameSize = 20;

RNMBNGuidance *guidanceFrom(jlong handle) { return reinterpret_cast<RNMBNGuidance *>(handle); }

std::vector<jdouble> valuesOf(JNIEnv *env, jdoubleArray array) {
  std::vector<jdouble> values(static_cast<std::size_t>(env->GetArrayLength(array)));
  env->GetDoubleArrayRegion(array, 0, static_cast<jsize>(values.size()), values.data());
  return values;
}

jdoubleArray packedControls(JNIEnv *env, const std::vector<RNMBNTrafficControl> &controls) {
  std::vector<jdouble> packed;
  packed.reserve(controls.size() * kTrafficControlStride);
  for (const RNMBNTrafficControl &control : controls) {
    packed.insert(packed.end(), {control.latitude, control.longitude, control.distance,
                                 static_cast<jdouble>(control.kind)});
  }
  const auto size = static_cast<jsize>(packed.size());
  const jdoubleArray array = env->NewDoubleArray(size);
  if (array != nullptr) env->SetDoubleArrayRegion(array, 0, size, packed.data());
  return array;
}
}

extern "C" {

JNIEXPORT jlong JNICALL
Java_expo_modules_mapboxnavigation_GuidanceEngine_nativeCreate(JNIEnv *, jclass) {
  return reinterpret_cast<jlong>(rnmbn_guidance_create());
}

JNIEXPORT void JNICALL
Java_expo_modules_mapboxnavigation_GuidanceEngine_nativeDestroy(JNIEnv *, jclass, jlong handle) {
  rnmbn_guidance_destroy(guidanceFrom(handle));
}

JNIEXPORT void JNICALL Java_expo_modules_mapboxnavigation_GuidanceEngine_nativeSetRoute(
    JNIEnv *env, jclass, jlong handle, jdoubleArray coordinates, jdoubleArray maneuvers,
    jdoubleArray intersections) {
  const std::vector<jdouble> pairs = valuesOf(env, coordinates);
  const std::vector<jdouble> packed = valuesOf(env, maneuvers);
  std::vector<RNMBNManeuver> steps;
  steps.reserve(packed.size() / kManeuverStride);
  for (std::size_t index = 0; index + kManeuverStride <= packed.size(); index += kManeuverStride) {
    steps.push_back({packed[index], packed[index + 1], packed[index + 2], packed[index + 3],
                     packed[index + 4] != 0});
  }
  const std::vector<jdouble> crossings = valuesOf(env, intersections);
  std::vector<RNMBNIntersection> junctions;
  junctions.reserve(crossings.size() / kIntersectionStride);
  for (std::size_t index = 0; index + kIntersectionStride <= crossings.size();
       index += kIntersectionStride) {
    junctions.push_back({crossings[index], crossings[index + 1], crossings[index + 2],
                         crossings[index + 3],
                         static_cast<RNMBNTrafficControlKind>(static_cast<int>(crossings[index + 4]))});
  }
  rnmbn_guidance_set_route(guidanceFrom(handle), pairs.data(), pairs.size() / 2, steps.data(),
                           steps.size(), junctions.data(), junctions.size());
}

JNIEXPORT jdoubleArray JNICALL
Java_expo_modules_mapboxnavigation_GuidanceEngine_nativeTrafficControls(JNIEnv *env, jclass,
                                                                        jlong handle) {
  std::vector<RNMBNTrafficControl> controls(
      rnmbn_guidance_traffic_controls(guidanceFrom(handle), nullptr, 0));
  rnmbn_guidance_traffic_controls(guidanceFrom(handle), controls.data(), controls.size());
  return packedControls(env, controls);
}

JNIEXPORT jdoubleArray JNICALL
Java_expo_modules_mapboxnavigation_GuidanceEngine_nativeNextTrafficControl(JNIEnv *env, jclass,
                                                                           jlong handle) {
  RNMBNTrafficControl next;
  if (!rnmbn_guidance_next_traffic_control(guidanceFrom(handle), &next)) {
    return packedControls(env, {});
  }
  return packedControls(env, {next});
}

JNIEXPORT void JNICALL Java_expo_modules_mapboxnavigation_GuidanceEngine_nativeAddFix(
    JNIEnv *, jclass, jlong handle, jdouble latitude, jdouble longitude, jdouble speed,
    jdouble heading, jdouble timestamp) {
  rnmbn_guidance_add_fix(guidanceFrom(handle), {latitude, longitude, speed, heading, timestamp});
}

JNIEXPORT void JNICALL Java_expo_modules_mapboxnavigation_GuidanceEngine_nativeStartCamera(
    JNIEnv *env, jclass, jlong handle, jdoubleArray camera) {
  if (env->GetArrayLength(camera) != kCameraSize) return;
  jdouble values[kCameraSize];
  env->GetDoubleArrayRegion(camera, 0, kCameraSize, values);
  rnmbn_guidance_start_camera(guidanceFrom(handle),
                              {values[0], values[1], values[2], values[3], values[4], values[5],
                               values[6], values[7], values[8]});
}

JNIEXPORT void JNICALL Java_expo_modules_mapboxnavigation_GuidanceEngine_nativeAdvance(
    JNIEnv *env, jclass, jlong handle, jdoubleArray viewport, jdouble now, jdoubleArray output) {
  if (env->GetArrayLength(viewport) != kViewportSize) return;
  if (env->GetArrayLength(output) != kFrameSize) return;
  jdouble view[kViewportSize];
  env->GetDoubleArrayRegion(viewport, 0, kViewportSize, view);
  const RNMBNFrame frame = rnmbn_guidance_advance(
      guidanceFrom(handle),
      {view[0], view[1], view[2], view[3], view[4], view[5], view[6], view[7], view[8],
       view[9] != 0, view[10] != 0},
      now);
  const jdouble packed[kFrameSize] = {frame.latitude,
                                      frame.longitude,
                                      frame.heading,
                                      frame.speed,
                                      frame.routeDistance,
                                      frame.routeFraction,
                                      frame.onRoute ? 1.0 : 0.0,
                                      frame.hasVehicle ? 1.0 : 0.0,
                                      frame.hasCamera ? 1.0 : 0.0,
                                      frame.camera.latitude,
                                      frame.camera.longitude,
                                      frame.camera.zoom,
                                      frame.camera.pitch,
                                      frame.camera.bearing,
                                      frame.camera.paddingTop,
                                      frame.camera.paddingLeft,
                                      frame.camera.paddingBottom,
                                      frame.camera.paddingRight,
                                      static_cast<jdouble>(frame.passedTrafficControls),
                                      frame.needsDraw ? 1.0 : 0.0};
  env->SetDoubleArrayRegion(output, 0, kFrameSize, packed);
}
}
