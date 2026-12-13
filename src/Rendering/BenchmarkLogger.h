#pragma once

#include <fstream>
#include <string>
#include "Framebuffer.h"

class BenchmarkLogger {
  private:
    std::ofstream outputFile;

  public:
    void startRecording(const std::string& filename);

    void recordFrame(
      float frameTime,
      bool multiThreaded,
      unsigned int threadCount,
      int tileSize,
      int triangleCount,
      int culledCount,
      const RasterStats& rasterStats
    );

    void stopRecording();

    bool isRecording() const;
};
