#pragma once

#include <vector>
#include "../Math/Vec2.h"
#include "../Math/Vec3.h"

struct Triangle {
  int a;
  int b;
  int c;
};

struct Triangle3D {
    Vec3 a, b, c;
    Vec2 uvA, uvB, uvC;
    Vec3 normalA, normalB, normalC;
    Vec3 worldA, worldB, worldC;

    Vec3 getWorldMiddle() const { return (worldA + worldB + worldC) / 3.0f; }
    Vec3 getWorldNormal() const {
      const Vec3 AB = worldB - worldA;
      const Vec3 AC = worldC - worldA;
      return AB.cross(AC).normalized();
    }
};

struct Mesh {
  std::vector<Vec3> vertices;
  std::vector<Vec3> normals;
  std::vector<Vec2> uvs;
  std::vector<Triangle> triangles;

  void generateNormals();
};
