#pragma once

#include <optional>
#include "Color.h"
#include "Texture.h"

struct Material {
  Color albedo {255, 255, 255};
  float specularStrength = 0.5f;
  float shininess = 32.0f;
  std::optional<Texture> texture;
};
