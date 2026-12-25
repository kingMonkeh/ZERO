#include <algorithm>
#include <atomic>
#include <limits>
#include "Framebuffer.h"

Framebuffer::Framebuffer(int width, int height, unsigned int maxThreads) : 
  width(width), 
  height(height), 
  pixels(width * height),
  depthBuffer(width * height, std::numeric_limits<float>::infinity()),
  threadPool(maxThreads) {}

void Framebuffer::setPixel(int x, int y, Color color) {
  if (x < 0 || x >= this->width || y < 0 || y >= this->height) {
    return;
  }

  int index = y * this->width + x;
  this->pixels[index] = color;
}

void Framebuffer::clear(Color color) {
    for (size_t i = 0; i < this->pixels.size(); i++) {
        this->pixels[i] = color;
        this->depthBuffer[i] = std::numeric_limits<float>::infinity();
    }
}

int Framebuffer::getWidth() const {
    return this->width;
}

int Framebuffer::getHeight() const {
    return this->height;
}

const Color* Framebuffer::getPixels() const {
    return pixels.data();
}

static int edgeFunction(
  int ax, int ay,
  int bx, int by,
  int px, int py
) {
  // Vector AB
  int AB_x = bx - ax;
  int AB_y = by - ay;
  // Vector AP
  int AP_x = px - ax;
  int AP_y = py - ay;
  return AB_x * AP_y - AB_y * AP_x;
}

void Framebuffer::drawTriangleTile(
    const RasterTriangle& triangle,
    int tileMinX,
    int tileMinY,
    int tileMaxX,
    int tileMaxY,
    RasterStats& stats,
    const ShadingContext& shadingContext
) {
  int x0 = static_cast<int>(triangle.a.x);
  int y0 = static_cast<int>(triangle.a.y);
  int x1 = static_cast<int>(triangle.b.x);
  int y1 = static_cast<int>(triangle.b.y);
  int x2 = static_cast<int>(triangle.c.x);
  int y2 = static_cast<int>(triangle.c.y);

  int min_x = std::min({x0, x1, x2});
  int max_x = std::max({x0, x1, x2});
  int min_y = std::min({y0, y1, y2});
  int max_y = std::max({y0, y1, y2});

  // Restrict bounding box with respect to associated tile
  min_x = std::max({min_x, tileMinX, 0});
  max_x = std::min({max_x, tileMaxX, this->width - 1});
  min_y = std::max({min_y, tileMinY, 0});
  max_y = std::min({max_y, tileMaxY, this->height - 1});

  // Precompute edge function values
  int AB_x = x1 - x0;
  int BC_x = x2 - x1;
  int CA_x = x0 - x2;

  int AB_y = y1 - y0;
  int BC_y = y2 - y1;
  int CA_y = y0 - y2;

  int sideABRow = edgeFunction(x0, y0, x1, y1, min_x, min_y);
  int sideBCRow = edgeFunction(x1, y1, x2, y2, min_x, min_y);
  int sideCARow = edgeFunction(x2, y2, x0, y0, min_x, min_y);

  // Figure out which side P3 is on relative to P1 -> P2
  int orientation = edgeFunction(x0, y0, x1, y1, x2, y2);
  if (orientation == 0) return;
  for (int y = min_y; y <= max_y; y++) {
    int sideAB = sideABRow;
    int sideBC = sideBCRow;
    int sideCA = sideCARow;

    for (int x = min_x; x <= max_x; x++) {
      #ifdef ENABLE_BENCHMARKING
      stats.pixelsTested++;
      #endif
      bool inside = false;

      // The point must be on the same side matching the orientation
      if (orientation > 0) {
        inside = sideAB >= 0 && sideBC >= 0 && sideCA >= 0;
      }
      else {
        inside = sideAB <= 0 && sideBC <= 0 && sideCA <= 0;
      }

      if (inside) {
        #ifdef ENABLE_BENCHMARKING
        stats.pixelsCovered++;
        #endif

        float alpha = static_cast<float>(sideBC) / orientation;
        float beta  = static_cast<float>(sideCA) / orientation;
        float gamma = static_cast<float>(sideAB) / orientation;

        float depth = 1.0f / (alpha / triangle.zA + beta / triangle.zB + gamma / triangle.zC);
        
        int bufferIndex = y * width + x;
        if (depth < this->depthBuffer[bufferIndex]) {
          #ifdef ENABLE_BENCHMARKING
          stats.pixelsPassedDepth++;
          #endif

          float lambdaA = alpha * depth / triangle.zA;
          float lambdaB = beta * depth / triangle.zB;
          float lambdaC = gamma * depth / triangle.zC;

          Vec2 uv = triangle.uvA * lambdaA + triangle.uvB * lambdaB + triangle.uvC * lambdaC;

          Color baseColor = triangle.material->albedo;
          if (triangle.material->texture.has_value()) {
            baseColor = triangle.material->texture->sampleNearest(uv.x, uv.y);
          }

          LightingResult lighting = triangle.lighting;
          if (shadingContext.mode == ShadingMode::Phong) {
            Vec3 normal = (triangle.normalA * lambdaA + triangle.normalB * lambdaB + triangle.normalC * lambdaC).normalized();
            Vec3 worldPosition = triangle.worldA * lambdaA + triangle.worldB * lambdaB + triangle.worldC * lambdaC;
            Vec3 cameraDirection = (shadingContext.cameraPosition - worldPosition).normalized();
            lighting = calculateIllumination(normal, cameraDirection, *triangle.material, shadingContext.scene);
          }

          Color finalColor = applyIllumination(baseColor, lighting);

          depthBuffer[bufferIndex] = depth;
          setPixel(x, y, finalColor);
        }
      }

      sideAB -= AB_y;
      sideBC -= BC_y;
      sideCA -= CA_y;
    }

    sideABRow += AB_x;
    sideBCRow += BC_x;
    sideCARow += CA_x;
  }
}

RasterStats Framebuffer::drawTriangle(const RasterTriangle& triangle, const ShadingContext& shadingContext) {
  RasterStats stats;
  drawTriangleTile(
    triangle,
    0, 0, width - 1, height - 1,
    stats,
    shadingContext
  );
  return stats;
}

RasterStats Framebuffer::drawTrianglesMultithreaded (
  const std::vector<RasterTriangle>& triangles, int tileSize, unsigned int threadCount, const ShadingContext& shadingContext
) {

  int totalTilesX = (this->width + tileSize - 1) / tileSize;
  int totalTilesY = (this->height + tileSize - 1) / tileSize;
  int totalTiles = totalTilesX * totalTilesY;
  
  std::vector<std::vector<size_t>> tileBins (totalTiles);

  // Add triangle to corresponding tile bins
  for (size_t triangleIndex = 0; triangleIndex < triangles.size(); triangleIndex++) {
    const RasterTriangle& triangle = triangles[triangleIndex];

    int x0 = static_cast<int>(triangle.a.x);
    int y0 = static_cast<int>(triangle.a.y);
    int x1 = static_cast<int>(triangle.b.x);
    int y1 = static_cast<int>(triangle.b.y);
    int x2 = static_cast<int>(triangle.c.x);
    int y2 = static_cast<int>(triangle.c.y);

    int min_x = std::min({x0, x1, x2});
    int max_x = std::max({x0, x1, x2});
    int min_y = std::min({y0, y1, y2});
    int max_y = std::max({y0, y1, y2});

    min_x = std::max({min_x, 0});
    max_x = std::min({max_x, this->width - 1});
    min_y = std::max({min_y, 0});
    max_y = std::min({max_y, this->height - 1});

    int firstTileX = min_x / tileSize;
    int firstTileY = min_y / tileSize;
    int lastTileX = max_x / tileSize;
    int lastTileY = max_y / tileSize;

    for (int tileY = firstTileY; tileY <= lastTileY; tileY++) {
      for (int tileX = firstTileX; tileX <= lastTileX; tileX++) {
        tileBins[totalTilesX * tileY + tileX].push_back(triangleIndex);
      }
    }
  }

  // Multithreading
  std::atomic<int> nextTile {0};

  threadCount = std::min({threadCount, threadPool.getThreadCount(), static_cast<unsigned int>(totalTiles)});

  std::vector<RasterStats> workerStats(threadCount);

  for (int i = 0; i < threadCount; i++) {
    threadPool.enqueue([&, i]() {
      RasterStats& stats = workerStats[i];

      while (true) {
        int tileIndex = nextTile.fetch_add(1);

        if (tileIndex >= totalTiles) {
          break;
        }

        int tileX = tileIndex % totalTilesX;
        int tileY = tileIndex / totalTilesX;
        int tileMinX = tileX * tileSize;
        int tileMinY = tileY * tileSize;
        int tileMaxX = std::min(tileMinX + tileSize - 1, this->getWidth() - 1);
        int tileMaxY = std::min(tileMinY + tileSize - 1, this->getHeight() - 1);
        for (size_t triangleIndex : tileBins[tileIndex]) {
          const RasterTriangle& triangle = triangles[triangleIndex];
          drawTriangleTile(
            triangle,
            tileMinX, tileMinY, tileMaxX, tileMaxY,
            stats,
            shadingContext
          );
        }
      }
    });
  }

  threadPool.wait();

  RasterStats totalStats;

  for (const RasterStats& stats : workerStats) {
    totalStats.add(stats);
  }

  return totalStats;

}

void Framebuffer::resize(int width, int height) {
  this->width = width;
  this->height = height;

  pixels.resize(width * height);
  depthBuffer.resize(width * height, std::numeric_limits<float>::infinity());

  clear(Color{});
}
