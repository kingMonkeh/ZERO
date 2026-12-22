#pragma once

#include <string>
#include <vector>
#include <cstdint>
#include "../External/json.hpp"
#include "../Geometry/Mesh.h"

struct GLBData {
  nlohmann::json json;
  std::vector<uint8_t> binary;
};

class GLBLoader {
  public:
    static GLBData load(const std::string& filepath);
    static std::vector<Mesh> loadMeshes(const GLBData& data);
};
