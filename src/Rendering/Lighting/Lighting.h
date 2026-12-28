#pragma once

#include "../../Math/Vec3.h"
#include "../../Math/Vec3SIMD.h"
#include "../Color.h"

struct DirectionalLight {
    Vec3 direction;
    Color color;
};

struct AmbientLight {
    Color color;
    float intensity;
};

struct Illumination {
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
};

struct LightingResult {
    Illumination diffuse;
    Illumination specular;
};

struct LightingResultSIMD {
    Vec3SIMD diffuse;
    Vec3SIMD specular;
};
