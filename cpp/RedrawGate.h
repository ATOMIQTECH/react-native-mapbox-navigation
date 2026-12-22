#pragma once

#include "GuidanceCamera.h"

namespace rnmbn {

struct Screen {
  double height = 0;
  double pixelRatio = 1;
  bool followsCamera = true;
};

class RedrawGate {
 public:
  bool admits(const VehiclePose& pose, const CameraFrame& camera, const Screen& screen);

 private:
  bool isVisible(const VehiclePose& pose, const CameraFrame& camera, const Screen& screen) const;

  VehiclePose pose_;
  CameraFrame camera_;
};

}
