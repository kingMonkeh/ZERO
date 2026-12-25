#include "Clipping.h"

struct ClipVertex {
  Vec3 position;
  Vec2 uv;
  Vec3 normal;
  Vec3 worldPosition;
};

static bool visible (const Vec3& point, float nearPlane) {
  return point.z >= nearPlane;
}

static ClipVertex calculateIntersection (const ClipVertex& a, const ClipVertex& b, float nearPlane) {
  Vec3 edgeAB_3D = b.position - a.position;
  Vec2 edgeAB_uv = b.uv - a.uv;
  Vec3 edgeAB_normal = b.normal - a.normal;
  Vec3 edgeAB_world = b.worldPosition - a.worldPosition;
  float t = (nearPlane - a.position.z) / (b.position.z - a.position.z);
  return {
    a.position + edgeAB_3D * t,
    a.uv + edgeAB_uv * t,
    a.normal + edgeAB_normal * t,
    a.worldPosition + edgeAB_world * t
  };
}

std::vector<Triangle3D> clipTriangleAgainstNearPlane(const Triangle3D& triangle, float nearPlane) {

  std::vector<ClipVertex> vertices = {
    {triangle.a, triangle.uvA, triangle.normalA, triangle.worldA},
    {triangle.b, triangle.uvB, triangle.normalB, triangle.worldB},
    {triangle.c, triangle.uvC, triangle.normalC, triangle.worldC}
  };

  std::vector<ClipVertex> clippedVertices;

  for (int i = 0; i < 3; i++) {
    const ClipVertex& a = vertices[i];
    const ClipVertex& b = vertices[(i + 1) % 3];

    bool aSeen = visible(a.position, nearPlane);
    bool bSeen = visible(b.position, nearPlane);

    if (aSeen && bSeen) {
      clippedVertices.push_back(b);
    }
    else if (aSeen && !bSeen) {
      clippedVertices.push_back(calculateIntersection(a, b, nearPlane));
    }
    else if (!aSeen && bSeen) {
      clippedVertices.push_back(calculateIntersection(a, b, nearPlane));
      clippedVertices.push_back(b);
    }
  }

  std::vector<Triangle3D> result;

  // Order of clippedVertices is important
  for (size_t i = 1; i + 1 < clippedVertices.size(); i++) {
    const ClipVertex& a = clippedVertices[0];
    const ClipVertex& b = clippedVertices[i];
    const ClipVertex& c = clippedVertices[i + 1];

    result.push_back({
      a.position, b.position, c.position,
      a.uv, b.uv, c.uv,
      a.normal, b.normal, c.normal,
      a.worldPosition, b.worldPosition, c.worldPosition
    });
  }

  return result;

}
