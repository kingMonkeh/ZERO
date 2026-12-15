#pragma once

struct RenderConfig {
  bool multiThreaded = false;
  unsigned int threadCount = 1;
  int tileSize = 32;
};
