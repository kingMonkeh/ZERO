#pragma once

#include "Lighting.h"
#include "../Color.h"
#include "../../Geometry/Scene.h"
#include "../../Math/Vec3.h"
#include <algorithm>

inline float calculateDiffuseIntensity (const Vec3& normal, const Vec3& lightDirection) {
  return std::max(0.0f, normal.dot(lightDirection));
}

inline Color applyIllumination (const Color& albedo, const Illumination& illumination) {
  float albedo_linear_r = sRGBToLinear(albedo.r / 255.0f);
  float albedo_linear_g = sRGBToLinear(albedo.g / 255.0f);
  float albedo_linear_b = sRGBToLinear(albedo.b / 255.0f);

  return {
    static_cast<uint8_t>(std::round(linearToSRGB(albedo_linear_r * illumination.r) * 255.0f)),
    static_cast<uint8_t>(std::round(linearToSRGB(albedo_linear_g * illumination.g) * 255.0f)),
    static_cast<uint8_t>(std::round(linearToSRGB(albedo_linear_b * illumination.b) * 255.0f))
  };
}

inline Illumination calculateIllumination (const Vec3& normal, const Scene& scene) {
  Illumination result;

  // Ambient light
  result.r += sRGBToLinear(scene.ambientLight.color.r / 255.0f) * scene.ambientLight.intensity;
  result.g += sRGBToLinear(scene.ambientLight.color.g / 255.0f) * scene.ambientLight.intensity;
  result.b += sRGBToLinear(scene.ambientLight.color.b / 255.0f) * scene.ambientLight.intensity;

  // Directional lights
  for (const DirectionalLight& light : scene.directionalLights) {
    float intensity = calculateDiffuseIntensity(normal, light.direction);

    result.r += sRGBToLinear(light.color.r / 255.0f) * intensity;
    result.g += sRGBToLinear(light.color.g / 255.0f) * intensity;
    result.b += sRGBToLinear(light.color.b / 255.0f) * intensity;
  }

  return result;
}
