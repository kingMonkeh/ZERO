#pragma once

#include "Color.h"

struct Material {
  Color albedo {255, 255, 255};
  float specularStrength = 0.5f;
  float shininess = 32.0f;
};
