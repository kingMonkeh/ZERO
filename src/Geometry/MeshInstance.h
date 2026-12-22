#pragma once

#include "Mesh.h"
#include "../Rendering/Material.h"

struct MeshInstance {
    Mesh mesh;
    Material material;
};
