#pragma once

#include <vector>
#include "MeshInstance.h"
#include "../Math/Vec3.h"

struct Model {
  std::vector<MeshInstance> meshes;
  Vec3 position;
  Vec3 rotation;
  Vec3 scale;
};
