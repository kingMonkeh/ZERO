#pragma once

struct Vec2 {
  float x;
  float y;

  Vec2 operator+(const Vec2& other) const {
    return {x + other.x, y + other.y};
  }

  Vec2 operator-(const Vec2& other) const {
    return {x - other.x, y - other.y};
  }

  Vec2 operator*(float scalar) const {
    return {x * scalar, y * scalar};
  }
};

