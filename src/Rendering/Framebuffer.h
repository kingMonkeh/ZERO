#pragma once

#include "../Math/Vec2.h"
#include "Lighting/Lambertian.h"
#include "Color.h"
#include <cstdint>
#include <vector>

struct RasterTriangle {
  Vec2 a, b, c;
  float zA, zB, zC;
  Vec2 uvA, uvB, uvC;
  Color albedo;
  const Texture* texture;
  LightingResult lighting;
};

struct RasterStats {
  uint64_t pixelsTested = 0;
  uint64_t pixelsCovered = 0;
  uint64_t pixelsPassedDepth = 0;

  void add(const RasterStats& other) {
      pixelsTested += other.pixelsTested;
      pixelsCovered += other.pixelsCovered;
      pixelsPassedDepth += other.pixelsPassedDepth;
  }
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
        const RasterTriangle& triangle,
        int tileMinX,
        int tileMinY,
        int tileMaxX,
        int tileMaxY,
        RasterStats& stats
    );
    RasterStats drawTriangle(const RasterTriangle& triangle);
    RasterStats drawTrianglesMultithreaded(const std::vector<RasterTriangle>& triangles, int tileSize, unsigned int threadCount);

  private:
    int width;
    int height;
    std::vector<Color> pixels;
    std::vector<float> depthBuffer;
};
