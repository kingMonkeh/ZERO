#include "Mesh.h"

void Mesh::generateNormals() {
  if (!normals.empty()) {
    return;
  }

  normals.resize(vertices.size(), Vec3{0, 0, 0});

  for (const Triangle& triangle : triangles) {
    const Vec3& a = vertices[triangle.a];
    const Vec3& b = vertices[triangle.b];
    const Vec3& c = vertices[triangle.c];

    Vec3 normal = (b - a).cross(c - a);

    normals[triangle.a] = normals[triangle.a] + normal;
    normals[triangle.b] = normals[triangle.b] + normal;
    normals[triangle.c] = normals[triangle.c] + normal;
  }

  for (Vec3& normal : normals) {
    normal = normal.normalized();
  }
}
