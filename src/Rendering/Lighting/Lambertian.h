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

inline simde__m128 calculateDiffuseIntensitySIMD (const Vec3SIMD& normal, const Vec3SIMD& lightDirection) {
  return simde_mm_max_ps(simde_mm_setzero_ps(), normal.dot(lightDirection));
}

inline float binaryExponentiationPow (float base, int exponent) {
  float result = 1.0f;
  
  while (exponent > 0) {
    if (exponent & 1) result *= base;
    base *= base;
    exponent >>= 1;
  }

  return result;
}

inline float calculateSpecularIntensity (
  const Vec3& normal, const Vec3& lightDirection, const Vec3& cameraDirection, int shininess
) {
  Vec3 halfway = (lightDirection + cameraDirection).normalized();
  float intensity = std::max(0.0f, normal.dot(halfway));
  return binaryExponentiationPow(intensity, shininess);
}

inline simde__m128 powSIMD (simde__m128 base, int exponent) {
  simde__m128 result = simde_mm_set1_ps(1.0f);

  while (exponent > 0) {
    if (exponent & 1) {
      result = simde_mm_mul_ps(result, base);
    }

    base = simde_mm_mul_ps(base, base);
    exponent >>= 1;
  }

  return result;
}

inline simde__m128 calculateSpecularIntensitySIMD (
  const Vec3SIMD& normal, const Vec3SIMD& lightDirection, const Vec3SIMD& cameraDirection, int shininess
) {
  Vec3SIMD halfway = (lightDirection + cameraDirection).normalized();
  simde__m128 intensity = simde_mm_max_ps(simde_mm_setzero_ps(), normal.dot(halfway));
  return powSIMD(intensity, shininess);
}

inline Color applyIllumination (const Color& albedo, const LightingResult& lighting) {
  const auto& sRGBLookupTable = getSRGBToLinearTable();
  float albedo_linear_r = sRGBLookupTable[albedo.r];
  float albedo_linear_g = sRGBLookupTable[albedo.g];
  float albedo_linear_b = sRGBLookupTable[albedo.b];

  float finalR = albedo_linear_r * lighting.diffuse.r + lighting.specular.r;
  float finalG = albedo_linear_g * lighting.diffuse.g + lighting.specular.g;
  float finalB = albedo_linear_b * lighting.diffuse.b + lighting.specular.b;

  return {
    linearToSRGB(finalR),
    linearToSRGB(finalG),
    linearToSRGB(finalB)
  };
}

inline Vec3SIMD applyIlluminationSIMD (const Vec3SIMD& albedo, const LightingResultSIMD& lighting) {
  return {
    simde_mm_add_ps(simde_mm_mul_ps(albedo.x, lighting.diffuse.x), lighting.specular.x),
    simde_mm_add_ps(simde_mm_mul_ps(albedo.y, lighting.diffuse.y), lighting.specular.y),
    simde_mm_add_ps(simde_mm_mul_ps(albedo.z, lighting.diffuse.z), lighting.specular.z)
  };
}

inline LightingResult calculateIllumination (
  const Vec3& normal, const Vec3& cameraDirection, const Material& material, const Scene& scene
) {
  LightingResult result;

  // Ambient light
  const auto& sRGBLookupTable = getSRGBToLinearTable();
  result.diffuse.r += sRGBLookupTable[scene.ambientLight.color.r] * scene.ambientLight.intensity;
  result.diffuse.g += sRGBLookupTable[scene.ambientLight.color.g] * scene.ambientLight.intensity;
  result.diffuse.b += sRGBLookupTable[scene.ambientLight.color.b] * scene.ambientLight.intensity;

  // Directional lights
  for (const DirectionalLight& light : scene.directionalLights) {
    float diffuseIntensity = calculateDiffuseIntensity(normal, light.direction);

    if (diffuseIntensity <= 0.0f) continue;

    float specularIntensity = calculateSpecularIntensity(normal, light.direction, cameraDirection, material.shininess);
    specularIntensity *= material.specularStrength;

    float lightR = sRGBLookupTable[light.color.r];
    float lightG = sRGBLookupTable[light.color.g];
    float lightB = sRGBLookupTable[light.color.b];

    result.diffuse.r += lightR * diffuseIntensity;
    result.diffuse.g += lightG * diffuseIntensity;
    result.diffuse.b += lightB * diffuseIntensity;
    
    result.specular.r += lightR * specularIntensity;
    result.specular.g += lightG * specularIntensity;
    result.specular.b += lightB * specularIntensity;
  }

  return result;
}

inline LightingResultSIMD calculateIlluminationSIMD (
  const Vec3SIMD& normal, const Vec3SIMD& cameraDirection, const Material& material, const Scene& scene
) {
  LightingResultSIMD result;

  const auto& sRGBLookupTable = getSRGBToLinearTable();
  float ambientR = sRGBLookupTable[scene.ambientLight.color.r] * scene.ambientLight.intensity;
  float ambientG = sRGBLookupTable[scene.ambientLight.color.g] * scene.ambientLight.intensity;
  float ambientB = sRGBLookupTable[scene.ambientLight.color.b] * scene.ambientLight.intensity;

  result.diffuse = {simde_mm_set1_ps(ambientR), simde_mm_set1_ps(ambientG), simde_mm_set1_ps(ambientB)};
  result.specular = {simde_mm_setzero_ps(), simde_mm_setzero_ps(), simde_mm_setzero_ps()};

  for (const DirectionalLight& light : scene.directionalLights) {
    Vec3SIMD lightDirection = {simde_mm_set1_ps(light.direction.x), simde_mm_set1_ps(light.direction.y), simde_mm_set1_ps(light.direction.z)};
    simde__m128 diffuseIntensity = calculateDiffuseIntensitySIMD(normal, lightDirection);
    simde__m128 specularIntensity = calculateSpecularIntensitySIMD(normal, lightDirection, cameraDirection, material.shininess);
    specularIntensity = simde_mm_mul_ps(specularIntensity, simde_mm_set1_ps(material.specularStrength));

    // Disable specular for pixels facing away from the light
    simde__m128 lightMask = simde_mm_cmpgt_ps(diffuseIntensity, simde_mm_setzero_ps());
    specularIntensity = simde_mm_and_ps(specularIntensity, lightMask);

    float lightR = sRGBLookupTable[light.color.r];
    float lightG = sRGBLookupTable[light.color.g];
    float lightB = sRGBLookupTable[light.color.b];

    result.diffuse.x = simde_mm_add_ps(result.diffuse.x, simde_mm_mul_ps(simde_mm_set1_ps(lightR), diffuseIntensity));
    result.diffuse.y = simde_mm_add_ps(result.diffuse.y, simde_mm_mul_ps(simde_mm_set1_ps(lightG), diffuseIntensity));
    result.diffuse.z = simde_mm_add_ps(result.diffuse.z, simde_mm_mul_ps(simde_mm_set1_ps(lightB), diffuseIntensity));

    result.specular.x = simde_mm_add_ps(result.specular.x, simde_mm_mul_ps(simde_mm_set1_ps(lightR), specularIntensity));
    result.specular.y = simde_mm_add_ps(result.specular.y, simde_mm_mul_ps(simde_mm_set1_ps(lightG), specularIntensity));
    result.specular.z = simde_mm_add_ps(result.specular.z, simde_mm_mul_ps(simde_mm_set1_ps(lightB), specularIntensity));
  }

  return result;
}
