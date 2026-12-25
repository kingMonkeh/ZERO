#pragma once

#include <array>
#include <algorithm>
#include <cstdint>
#include <cmath>

struct Color {
  uint8_t r;
  uint8_t g;
  uint8_t b;
};

namespace SRGB {
  constexpr float LINEAR_THRESHOLD = 0.04045f;
  constexpr float LINEAR_SCALE = 12.92f;
  constexpr float GAMMA_OFFSET = 0.055f;
  constexpr float GAMMA_SCALE = 1.055f;
  constexpr float GAMMA_EXPONENT = 2.4f;

  constexpr float LINEAR_THRESHOLD_INVERSE = 0.0031308f;
}

inline float sRGBToLinear (float value) {
  if (value <= SRGB::LINEAR_THRESHOLD) {
    return value / SRGB::LINEAR_SCALE;
  }
  
  return std::pow((value + SRGB::GAMMA_OFFSET) / SRGB::GAMMA_SCALE, SRGB::GAMMA_EXPONENT);
}

inline float linearToSRGB (float value) {
  value = std::clamp(value, 0.0f, 1.0f);

  if (value <= SRGB::LINEAR_THRESHOLD_INVERSE) {
    return value * SRGB::LINEAR_SCALE;
  }

  return SRGB::GAMMA_SCALE * std::pow(value, 1.0f / SRGB::GAMMA_EXPONENT) - SRGB::GAMMA_OFFSET;
}

inline const std::array<float, 256>& getSRGBToLinearTable() {
  static const std::array<float, 256> lookupTable = [] {
    std::array<float, 256> table {};
    for (int i = 0; i < 256; i++) {
      float value = i / 255.0f;
      table[i] = sRGBToLinear(value);
    }
    return table;
  }();

  return lookupTable;
}
