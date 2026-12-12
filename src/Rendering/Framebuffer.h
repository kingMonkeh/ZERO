#pragma once

#include "../Math/Vec2.h"
#include "Color.h"
#include <vector>

struct RasterTriangle {
  Vec2 a, b, c;
  float zA, zB, zC;
  Color color;
};

class Framebuffer {
  public:
    Framebuffer(int width, int height);
    void setPixel(int x, int y, Color color);
    void clear(Color color);
    int getWidth() const;
    int getHeight() const;
    const Color* getPixels() const;
    void drawTriangleTile(
        const Vec2& a,
        const Vec2& b,
        const Vec2& c,
        float zA,
        float zB,
        float zC,
        Color color,
        int tileMinX,
        int tileMinY,
        int tileMaxX,
        int tileMaxY
    );
    void drawTriangle(
        const Vec2& a,
        const Vec2& b,
        const Vec2& c,
        float zA,
        float zB,
        float zC,
        Color color
    );
    void drawTrianglesMultithreaded(const std::vector<RasterTriangle>& triangles, int tileSize, unsigned int threadCount);

  private:
    int width;
    int height;
    std::vector<Color> pixels;
    std::vector<float> depthBuffer;
};
