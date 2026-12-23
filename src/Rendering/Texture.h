#pragma once

#include <algorithm>
#include <cmath>
#include <vector>
#include <cstdint>
#include "Color.h"

struct Texture {
  int width = 0;
  int height = 0;
  std::vector<uint8_t> pixels;

  Color sampleNearest (float u, float v) const {
    u = u - std::floor(u);
    v = v - std::floor(v);

    // In theory we shouldn't need the std::min(), but I don't trust floating points
    int x = std::min(static_cast<int>(u * width), width - 1);
    int y = std::min(static_cast<int>(v * height), height - 1);

    // Each pixel contains 4 bytes (RGBA)
    int index = (y * width + x) * 4;

    return Color {pixels[index], pixels[index + 1], pixels[index + 2]};
  }
};
