#pragma once

#include "Lighting/ShadingContext.h"

struct RenderConfig {
  bool multiThreaded = false;
  bool useSIMD = false;
  unsigned int threadCount = 1;
  int tileSize = 32;
  ShadingMode shadingMode = ShadingMode::Flat;
};
