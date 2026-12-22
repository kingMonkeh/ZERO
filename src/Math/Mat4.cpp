#include "Mat4.h"

Mat4 Mat4::identity() {
  Mat4 result {};
  for (int i = 0; i < 4; i++) {
    result.m[i][i] = 1.0f;
  }
  return result;
}

Mat4 Mat4::operator* (const Mat4& other) const {
  Mat4 result {};
  for (int row = 0; row < 4; row++) {
    for (int col = 0; col < 4; col++) {
      for (int i = 0; i < 4; i++) {
        result.m[row][col] += this->m[row][i] * other.m[i][col];
      }
    }
  }
  return result;
}

Vec3 Mat4::transformPoint (const Vec3& point) const {
  return {
    m[0][0] * point.x + m[0][1] * point.y + m[0][2] * point.z + m[0][3],
    m[1][0] * point.x + m[1][1] * point.y + m[1][2] * point.z + m[1][3],
    m[2][0] * point.x + m[2][1] * point.y + m[2][2] * point.z + m[2][3]
  };
}
