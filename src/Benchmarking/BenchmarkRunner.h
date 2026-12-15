#pragma once

#include "BenchmarkScenes.h"
#include "../Rendering/RenderConfig.h"
#include <iosfwd>
#include <vector>

class BenchmarkRunner {
  private:
    int warmupFrames;
    int measuredFrames;

    std::vector<RenderConfig> createConfigurations() const;
    void runScene(const BenchmarkScene& scene, const RenderConfig& config, std::ofstream& output);

  public:
    BenchmarkRunner(int warmupFrames = 30, int measuredFrames = 300);
    void run();
};

