#pragma once

#include <vector>

#include "Model.h"
#include "../Rendering/Lighting/Lighting.h"

struct Scene {
    std::vector<Model> objects;
    std::vector<DirectionalLight> directionalLights;
    AmbientLight ambientLight;
};
