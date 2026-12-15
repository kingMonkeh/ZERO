
#pragma once

#include "Framebuffer.h"
#include "Camera.h"
#include "RenderConfig.h"
#include "../Geometry/Scene.h"

struct RenderStats {
    int triangleCount = 0;
    int culledCount = 0;
    RasterStats rasterStats;
};

RenderStats renderScene(
    Framebuffer& framebuffer,
    const Scene& scene,
    const Camera& camera,
    const RenderConfig& config
);
