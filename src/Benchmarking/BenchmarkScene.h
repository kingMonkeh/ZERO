#pragma once

#include "../Geometry/Scene.h"
#include "../Rendering/Camera.h"
#include <string>

struct BenchmarkScene {
  std::string name;
  Scene scene;
  Camera camera;
};
