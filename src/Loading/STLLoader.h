#pragma once

#include <string>
#include "../Geometry/Mesh.h"

Mesh loadBinarySTL(const std::string& filepath, bool reverseWinding = false);
