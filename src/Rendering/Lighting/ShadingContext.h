#pragma once

#include "../../Geometry/Scene.h"
#include "../../Math/Vec3.h"

enum class ShadingMode {
  Flat,
  Phong
};

struct ShadingContext {
  ShadingMode mode;
  const Scene& scene;
  Vec3 cameraPosition;
};
