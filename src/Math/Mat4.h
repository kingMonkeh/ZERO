#pragma once

#include "Vec3.h"

struct Mat4 {
  float m[4][4] = {};
  static Mat4 identity();
  Mat4 operator* (const Mat4& other) const;
  Vec3 transformPoint (const Vec3& point) const;
  Vec3 transformDirection(const Vec3& direction) const;
  Mat4 transpose() const;
  Mat4 getNormalMatrix() const;
};
