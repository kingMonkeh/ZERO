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

inline float linearToSRGBExact (float value) {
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

inline const std::array<uint8_t, 8192>& getLinearToSRGBTable() {
  static const std::array<uint8_t, 8192> lookupTable = [] {
    std::array<uint8_t, 8192> table {};
    for (int i = 0; i < 8192; i++) {
      float linear = static_cast<float>(i) / 8191.0f;
      float srgb = linearToSRGBExact(linear);
      table[i] = static_cast<uint8_t>(std::round(srgb * 255.0f));
    }
    return table;
  }();

  return lookupTable;
}

inline uint8_t linearToSRGB(float value) {
  const auto& table = getLinearToSRGBTable();

  value = std::clamp(value, 0.0f, 1.0f);

  int index = static_cast<int>(value * 8191.0f + 0.5f);

  return table[index];
}
