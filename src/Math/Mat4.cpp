#include "Mat4.h"
#include <cmath>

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

Vec3 Mat4::transformDirection(const Vec3& direction) const {
  return {
    m[0][0] * direction.x + m[0][1] * direction.y + m[0][2] * direction.z,
    m[1][0] * direction.x + m[1][1] * direction.y + m[1][2] * direction.z,
    m[2][0] * direction.x + m[2][1] * direction.y + m[2][2] * direction.z
  };
}

Mat4 Mat4::transpose() const {
  Mat4 result {};

  for (int row = 0; row < 4; row++) {
    for (int col = 0; col < 4; col++) {
      result.m[row][col] = m[col][row];
    }
  }

  return result;
}

Mat4 Mat4::getNormalMatrix() const {
  float a = m[0][0], b = m[0][1], c = m[0][2];
  float d = m[1][0], e = m[1][1], f = m[1][2];
  float g = m[2][0], h = m[2][1], i = m[2][2];

  float det = a * (e * i - f * h)
            - b * (d * i - f * g)
            + c * (d * h - e * g);

  if (std::abs(det) < 0.000001f) {
    return Mat4::identity();
  }

  float invDet = 1.0f / det;

  Mat4 inverse = Mat4::identity();

  inverse.m[0][0] = (e * i - f * h) * invDet;
  inverse.m[0][1] = (c * h - b * i) * invDet;
  inverse.m[0][2] = (b * f - c * e) * invDet;

  inverse.m[1][0] = (f * g - d * i) * invDet;
  inverse.m[1][1] = (a * i - c * g) * invDet;
  inverse.m[1][2] = (c * d - a * f) * invDet;

  inverse.m[2][0] = (d * h - e * g) * invDet;
  inverse.m[2][1] = (b * g - a * h) * invDet;
  inverse.m[2][2] = (a * e - b * d) * invDet;

  return inverse.transpose();
}
