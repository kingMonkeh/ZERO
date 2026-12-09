#pragma once

#include "Lighting.h"
#include "../Color.h"
#include "../Material.h"
#include "../../Geometry/Scene.h"
#include "../../Math/Vec3.h"
#include <cmath>
#include <algorithm>

inline float calculateDiffuseIntensity (const Vec3& normal, const Vec3& lightDirection) {
  return std::max(0.0f, normal.dot(lightDirection));
}

inline float calculateSpecularIntensity (
  const Vec3& normal, const Vec3& lightDirection, const Vec3& cameraDirection, float shininess
) {
  Vec3 halfway = (lightDirection + cameraDirection).normalized();
  float intensity = std::max(0.0f, normal.dot(halfway));
  return std::pow(intensity, shininess);
}

inline Color applyIllumination (const Color& albedo, const LightingResult& lighting) {
  float albedo_linear_r = sRGBToLinear(albedo.r / 255.0f);
  float albedo_linear_g = sRGBToLinear(albedo.g / 255.0f);
  float albedo_linear_b = sRGBToLinear(albedo.b / 255.0f);

  float finalR = albedo_linear_r * lighting.diffuse.r + lighting.specular.r;
  float finalG = albedo_linear_g * lighting.diffuse.g + lighting.specular.g;
  float finalB = albedo_linear_b * lighting.diffuse.b + lighting.specular.b;

  return {
    static_cast<uint8_t>(std::round(linearToSRGB(finalR) * 255.0f)),
    static_cast<uint8_t>(std::round(linearToSRGB(finalG) * 255.0f)),
    static_cast<uint8_t>(std::round(linearToSRGB(finalB) * 255.0f))
  };
}

inline LightingResult calculateIllumination (
  const Vec3& normal, const Vec3& cameraDirection, const Material& material, const Scene& scene
) {
  LightingResult result;

  // Ambient light
  result.diffuse.r += sRGBToLinear(scene.ambientLight.color.r / 255.0f) * scene.ambientLight.intensity;
  result.diffuse.g += sRGBToLinear(scene.ambientLight.color.g / 255.0f) * scene.ambientLight.intensity;
  result.diffuse.b += sRGBToLinear(scene.ambientLight.color.b / 255.0f) * scene.ambientLight.intensity;

  // Directional lights
  for (const DirectionalLight& light : scene.directionalLights) {
    float diffuseIntensity = calculateDiffuseIntensity(normal, light.direction);

    if (diffuseIntensity <= 0.0f) continue;

    float specularIntensity = calculateSpecularIntensity(normal, light.direction, cameraDirection, material.shininess);
    specularIntensity *= material.specularStrength;

    float lightR = sRGBToLinear(light.color.r / 255.0f);
    float lightG = sRGBToLinear(light.color.g / 255.0f);
    float lightB = sRGBToLinear(light.color.b / 255.0f);

    result.diffuse.r += lightR * diffuseIntensity;
    result.diffuse.g += lightG * diffuseIntensity;
    result.diffuse.b += lightB * diffuseIntensity;
    
    result.specular.r += lightR * specularIntensity;
    result.specular.g += lightG * specularIntensity;
    result.specular.b += lightB * specularIntensity;
  }

  return result;
}
