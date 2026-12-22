#pragma once

#include "Mat4.h"
#include "Vec3.h"
#include "Utils.h"
#include <cmath>


inline Vec3 rotateX(const Vec3& vertex, float angle) {
    float cosAngle = std::cos(angle);
    float sinAngle = std::sin(angle);

    return {
        vertex.x,
        vertex.y * cosAngle - vertex.z * sinAngle,
        vertex.y * sinAngle + vertex.z * cosAngle
    };
}

inline Vec3 rotateY(const Vec3& vertex, float angle) {
    float cosAngle = std::cos(angle);
    float sinAngle = std::sin(angle);

    return {
        vertex.x * cosAngle + vertex.z * sinAngle,
        vertex.y,
        -vertex.x * sinAngle + vertex.z * cosAngle
    };
}

inline Vec3 rotateZ(const Vec3& vertex, float angle) {
    float cosAngle = std::cos(angle);
    float sinAngle = std::sin(angle);

    return {
        vertex.x * cosAngle - vertex.y * sinAngle,
        vertex.x * sinAngle + vertex.y * cosAngle,
        vertex.z
    };
}

inline Vec3 translate(const Vec3& vertex, const Vec3& offset) {
    return vertex + offset;
}

inline Vec3 scale(const Vec3& vertex, const Vec3& amount) {
    return {
        vertex.x * amount.x,
        vertex.y * amount.y,
        vertex.z * amount.z
    };
}

inline Mat4 translationMatrix(const Vec3& offset) {
    Mat4 result = Mat4::identity();

    result.m[0][3] = offset.x;
    result.m[1][3] = offset.y;
    result.m[2][3] = offset.z;

    return result;
}

inline Mat4 scaleMatrix(const Vec3& amount) {
    Mat4 result = Mat4::identity();

    result.m[0][0] = amount.x;
    result.m[1][1] = amount.y;
    result.m[2][2] = amount.z;

    return result;
}

inline Mat4 rotationXMatrix(float angle) {
    float cosAngle = std::cos(angle);
    float sinAngle = std::sin(angle);

    Mat4 result = Mat4::identity();

    result.m[1][1] = cosAngle;
    result.m[1][2] = -sinAngle;
    result.m[2][1] = sinAngle;
    result.m[2][2] = cosAngle;

    return result;
}

inline Mat4 rotationYMatrix(float angle) {
    float cosAngle = std::cos(angle);
    float sinAngle = std::sin(angle);

    Mat4 result = Mat4::identity();

    result.m[0][0] = cosAngle;
    result.m[0][2] = sinAngle;
    result.m[2][0] = -sinAngle;
    result.m[2][2] = cosAngle;

    return result;
}

inline Mat4 rotationZMatrix(float angle) {
    float cosAngle = std::cos(angle);
    float sinAngle = std::sin(angle);

    Mat4 result = Mat4::identity();

    result.m[0][0] = cosAngle;
    result.m[0][1] = -sinAngle;
    result.m[1][0] = sinAngle;
    result.m[1][1] = cosAngle;

    return result;
}

inline Mat4 createTransformMatrix (const Vec3& position, const Vec3& rotation, const Vec3& scale) {
    return translationMatrix(position)
         * rotationZMatrix(rotation.z)
         * rotationYMatrix(rotation.y)
         * rotationXMatrix(rotation.x)
         * scaleMatrix(scale);
}
