#include <algorithm>
#include <atomic>
#include <limits>
#include <cmath>
#include <simde/x86/sse2.h>
#include "Framebuffer.h"
#include "../Math/Vec3SIMD.h"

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

  float invOrientation = 1.0f / static_cast<float>(orientation);
  float invZA = 1.0f / triangle.zA;
  float invZB = 1.0f / triangle.zB;
  float invZC = 1.0f / triangle.zC;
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

        float depthDenominator = static_cast<float>(sideBC) * invZA + static_cast<float>(sideCA) * invZB + static_cast<float>(sideAB) * invZC;
        float depth = static_cast<float>(orientation) / depthDenominator;
        
        int bufferIndex = y * width + x;
        if (depth < this->depthBuffer[bufferIndex]) {
          #ifdef ENABLE_BENCHMARKING
          stats.pixelsPassedDepth++;
          #endif

          float lambdaA = static_cast<float>(sideBC) * depth * invOrientation * invZA;
          float lambdaB = static_cast<float>(sideCA) * depth * invOrientation * invZB;
          float lambdaC = static_cast<float>(sideAB) * depth * invOrientation * invZC;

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

void Framebuffer::drawTriangleTileSIMD(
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

  float invOrientation = 1.0f / static_cast<float>(orientation);
  float invZA = 1.0f / triangle.zA;
  float invZB = 1.0f / triangle.zB;
  float invZC = 1.0f / triangle.zC;

  simde__m128i one = simde_mm_set1_epi32(1);
  simde__m128i negative_one = simde_mm_set1_epi32(-1);
  simde__m128 orientationVector = simde_mm_set1_ps(static_cast<float>(orientation));
  simde__m128 invZAVector = simde_mm_set1_ps(invZA);
  simde__m128 invZBVector = simde_mm_set1_ps(invZB);
  simde__m128 invZCVector = simde_mm_set1_ps(invZC);
  simde__m128 invOrientationVector = simde_mm_set1_ps(invOrientation);

  simde__m128 uvAXVector = simde_mm_set1_ps(triangle.uvA.x);
  simde__m128 uvAYVector = simde_mm_set1_ps(triangle.uvA.y);

  simde__m128 uvBXVector = simde_mm_set1_ps(triangle.uvB.x);
  simde__m128 uvBYVector = simde_mm_set1_ps(triangle.uvB.y);

  simde__m128 uvCXVector = simde_mm_set1_ps(triangle.uvC.x);
  simde__m128 uvCYVector = simde_mm_set1_ps(triangle.uvC.y);

  Vec3SIMD normalA {
    simde_mm_set1_ps(triangle.normalA.x), simde_mm_set1_ps(triangle.normalA.y), simde_mm_set1_ps(triangle.normalA.z)
  };
  Vec3SIMD normalB {
    simde_mm_set1_ps(triangle.normalB.x), simde_mm_set1_ps(triangle.normalB.y), simde_mm_set1_ps(triangle.normalB.z)
  };
  Vec3SIMD normalC {
    simde_mm_set1_ps(triangle.normalC.x), simde_mm_set1_ps(triangle.normalC.y), simde_mm_set1_ps(triangle.normalC.z)
  };

  Vec3SIMD worldA {
    simde_mm_set1_ps(triangle.worldA.x), simde_mm_set1_ps(triangle.worldA.y), simde_mm_set1_ps(triangle.worldA.z)
  };
  Vec3SIMD worldB {
    simde_mm_set1_ps(triangle.worldB.x), simde_mm_set1_ps(triangle.worldB.y), simde_mm_set1_ps(triangle.worldB.z)
  };
  Vec3SIMD worldC {
    simde_mm_set1_ps(triangle.worldC.x), simde_mm_set1_ps(triangle.worldC.y), simde_mm_set1_ps(triangle.worldC.z)
  };

  Vec3SIMD cameraPosition {
    simde_mm_set1_ps(shadingContext.cameraPosition.x), simde_mm_set1_ps(shadingContext.cameraPosition.y), simde_mm_set1_ps(shadingContext.cameraPosition.z)
  };

  for (int y = min_y; y <= max_y; y++) {
    simde__m128i sideAB = simde_mm_setr_epi32(sideABRow, sideABRow - AB_y, sideABRow - 2 * AB_y, sideABRow - 3 * AB_y);
    simde__m128i sideBC = simde_mm_setr_epi32(sideBCRow, sideBCRow - BC_y, sideBCRow - 2 * BC_y, sideBCRow - 3 * BC_y);
    simde__m128i sideCA = simde_mm_setr_epi32(sideCARow, sideCARow - CA_y, sideCARow - 2 * CA_y, sideCARow - 3 * CA_y);

    for (int x = min_x; x + 3 <= max_x; x += 4) {
      simde__m128i insideAB;
      simde__m128i insideBC;
      simde__m128i insideCA;

      // The point must be on the same side matching the orientation
      if (orientation > 0) {
        insideAB = simde_mm_cmpgt_epi32(sideAB, negative_one);
        insideBC = simde_mm_cmpgt_epi32(sideBC, negative_one);
        insideCA = simde_mm_cmpgt_epi32(sideCA, negative_one);
      }
      else {
        insideAB = simde_mm_cmpgt_epi32(one, sideAB);
        insideBC = simde_mm_cmpgt_epi32(one, sideBC);
        insideCA = simde_mm_cmpgt_epi32(one, sideCA);
      }

      simde__m128i inside = simde_mm_and_si128(simde_mm_and_si128(insideAB, insideBC), insideCA);

      int insideMask = simde_mm_movemask_ps(simde_mm_castsi128_ps(inside));

      #ifdef ENABLE_BENCHMARKING
      for (int lane = 0; lane < 4 && x + lane <= max_x; lane++) {
          stats.pixelsTested++;
      }
      #endif

      if (insideMask != 0) {
        simde__m128 sideABFloat = simde_mm_cvtepi32_ps(sideAB);
        simde__m128 sideBCFloat = simde_mm_cvtepi32_ps(sideBC);
        simde__m128 sideCAFloat = simde_mm_cvtepi32_ps(sideCA);
        
        simde__m128 depthDenominator = simde_mm_add_ps(
          simde_mm_add_ps(simde_mm_mul_ps(sideBCFloat, invZAVector), simde_mm_mul_ps(sideCAFloat, invZBVector)),
          simde_mm_mul_ps(sideABFloat, invZCVector)
        );

        simde__m128 depth = simde_mm_div_ps(orientationVector, depthDenominator);

        int bufferIndex = y * width + x;
        simde__m128 existingDepth = simde_mm_loadu_ps(this->depthBuffer.data() + bufferIndex);

        simde__m128 depthComparison = simde_mm_cmplt_ps(depth, existingDepth);
        int depthMask = simde_mm_movemask_ps(depthComparison);

        simde__m128 lambdaA = simde_mm_mul_ps(
          simde_mm_mul_ps(simde_mm_mul_ps(sideBCFloat, depth), invOrientationVector),
          invZAVector
        );

        simde__m128 lambdaB = simde_mm_mul_ps(
          simde_mm_mul_ps(simde_mm_mul_ps(sideCAFloat, depth), invOrientationVector),
          invZBVector
        );

        simde__m128 lambdaC = simde_mm_mul_ps(
          simde_mm_mul_ps(
            simde_mm_mul_ps(sideABFloat, depth),
            invOrientationVector
          ),
          invZCVector
        );

        simde__m128 uvX = simde_mm_add_ps(
          simde_mm_add_ps(
            simde_mm_mul_ps(uvAXVector, lambdaA),
            simde_mm_mul_ps(uvBXVector, lambdaB)
          ),
          simde_mm_mul_ps(uvCXVector, lambdaC)
        );

        simde__m128 uvY = simde_mm_add_ps(
          simde_mm_add_ps(
            simde_mm_mul_ps(uvAYVector, lambdaA),
            simde_mm_mul_ps(uvBYVector, lambdaB)
          ),
          simde_mm_mul_ps(uvCYVector, lambdaC)
        );

        LightingResultSIMD lightingSIMD;

        if (shadingContext.mode == ShadingMode::Phong) {
          Vec3SIMD normal = (normalA * lambdaA + normalB * lambdaB + normalC * lambdaC).normalized();
          Vec3SIMD worldPosition = worldA * lambdaA + worldB * lambdaB + worldC * lambdaC;
          Vec3SIMD cameraDirection = (cameraPosition - worldPosition).normalized();

          lightingSIMD = calculateIlluminationSIMD(normal, cameraDirection, *triangle.material, shadingContext.scene);
        }
        else {
          const LightingResult& lighting = triangle.lighting;
          lightingSIMD.diffuse = {simde_mm_set1_ps(lighting.diffuse.r), simde_mm_set1_ps(lighting.diffuse.g), simde_mm_set1_ps(lighting.diffuse.b)};
          lightingSIMD.specular = {simde_mm_set1_ps(lighting.specular.r), simde_mm_set1_ps(lighting.specular.g), simde_mm_set1_ps(lighting.specular.b)};
        }

        float depthValues[4];
        float uvXValues[4];
        float uvYValues[4];

        simde_mm_storeu_ps(depthValues, depth);
        simde_mm_storeu_ps(uvXValues, uvX);
        simde_mm_storeu_ps(uvYValues, uvY);

        float albedoR[4] = {};
        float albedoG[4] = {};
        float albedoB[4] = {};
        const auto& sRGBLookupTable = getSRGBToLinearTable();

        int validMask = insideMask & depthMask;

        for (int lane = 0; lane < 4; lane++) {
          if (!(validMask & (1 << lane))) continue;

          Color baseColor = triangle.material->albedo;
          if (triangle.material->texture.has_value()) {
            baseColor = triangle.material->texture->sampleNearest(uvXValues[lane], uvYValues[lane]);
          }

          albedoR[lane] = sRGBLookupTable[baseColor.r];
          albedoG[lane] = sRGBLookupTable[baseColor.g];
          albedoB[lane] = sRGBLookupTable[baseColor.b];
        }

        Vec3SIMD albedo {simde_mm_loadu_ps(albedoR), simde_mm_loadu_ps(albedoG), simde_mm_loadu_ps(albedoB)};
        Vec3SIMD finalLinear = applyIlluminationSIMD(albedo, lightingSIMD);

        float finalR[4];
        float finalG[4];
        float finalB[4];

        simde_mm_storeu_ps(finalR, finalLinear.x);
        simde_mm_storeu_ps(finalG, finalLinear.y);
        simde_mm_storeu_ps(finalB, finalLinear.z);

        for (int lane = 0; lane < 4; lane++) {
          if (!(insideMask & (1 << lane))) continue;

          #ifdef ENABLE_BENCHMARKING
          stats.pixelsCovered++;
          #endif

          if (!(validMask & (1 << lane))) continue;
          
          #ifdef ENABLE_BENCHMARKING
          stats.pixelsPassedDepth++;
          #endif

          Color finalColor {linearToSRGB(finalR[lane]), linearToSRGB(finalG[lane]), linearToSRGB(finalB[lane])};

          float pixelDepth = depthValues[lane];
          int pixelBufferIndex = bufferIndex + lane;
          depthBuffer[pixelBufferIndex] = pixelDepth;
          setPixel(x + lane, y, finalColor);
        }
      }

      sideAB = simde_mm_add_epi32(sideAB, simde_mm_set1_epi32(-4 * AB_y));
      sideBC = simde_mm_add_epi32(sideBC, simde_mm_set1_epi32(-4 * BC_y));
      sideCA = simde_mm_add_epi32(sideCA, simde_mm_set1_epi32(-4 * CA_y));
    }

    sideABRow += AB_x;
    sideBCRow += BC_x;
    sideCARow += CA_x;
  }

  int pixelCount = max_x - min_x + 1;
  int simdPixelCount = (pixelCount / 4) * 4;
  int tailStartX = min_x + simdPixelCount;
  if (tailStartX <= max_x) {
    drawTriangleTile(
      triangle,
      tailStartX,
      min_y,
      max_x,
      max_y,
      stats,
      shadingContext
    );
  }
}

RasterStats Framebuffer::drawTriangle(const RasterTriangle& triangle, const ShadingContext& shadingContext, bool useSIMD) {
  RasterStats stats;
  if (useSIMD) {
    drawTriangleTileSIMD(
      triangle,
      0, 0, width - 1, height - 1,
      stats,
      shadingContext
    );
  }
  else {
    drawTriangleTile(
      triangle,
      0, 0, width - 1, height - 1,
      stats,
      shadingContext
    );
  }
  return stats;
}

RasterStats Framebuffer::drawTrianglesMultithreaded (
  const std::vector<RasterTriangle>& triangles, int tileSize, unsigned int threadCount, const ShadingContext& shadingContext, bool useSIMD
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
          if (useSIMD) {
            drawTriangleTileSIMD(
              triangle,
              tileMinX, tileMinY, tileMaxX, tileMaxY,
              stats,
              shadingContext
            );
          }
          else {
            drawTriangleTile(
              triangle,
              tileMinX, tileMinY, tileMaxX, tileMaxY,
              stats,
              shadingContext
            );
          }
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
