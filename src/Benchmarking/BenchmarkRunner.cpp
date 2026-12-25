#include "BenchmarkRunner.h"
#include "BenchmarkScenes.h"
#include "../Rendering/Renderer.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <sstream>
#include <vector>

static std::string getShadingModeName(ShadingMode mode) {
    switch (mode) {
        case ShadingMode::Flat:
            return "flat";
        case ShadingMode::Phong:
            return "phong";
    }
}

static std::string getTimestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t time = std::chrono::system_clock::to_time_t(now);

    std::tm* localTime = std::localtime(&time);

    std::ostringstream timestamp;
    timestamp << std::put_time(localTime, "%Y%m%d_%H%M%S");

    return timestamp.str();
}

static double getPercentile (std::vector<double> sortedFrameTimes, double percentile) {
    double position = percentile * (sortedFrameTimes.size() - 1);
    size_t lowerIndex = static_cast<size_t>(position);
    size_t upperIndex = std::min(lowerIndex + 1, sortedFrameTimes.size() - 1);
    double fraction = position - lowerIndex;
    return sortedFrameTimes[lowerIndex] + fraction * (sortedFrameTimes[upperIndex] - sortedFrameTimes[lowerIndex]);
}

BenchmarkRunner::BenchmarkRunner(int warmupFrames, int measuredFrames)
    : warmupFrames(warmupFrames), measuredFrames(measuredFrames) 
{

}

std::vector<RenderConfig> BenchmarkRunner::createConfigurations () const {
    std::vector<RenderConfig> configurations;

    const std::vector<ShadingMode> shadingModes = {
        ShadingMode::Flat,
        ShadingMode::Phong
    };

    const std::vector<bool> simdModes = {false, true};
    const std::vector<unsigned int> threadCounts = {2, 4, 8, 16};
    const std::vector<int> tileSizes = {16, 32, 64};

    for (ShadingMode mode : shadingModes) {
        for (bool useSIMD : simdModes) {

            // Single-threaded baseline
            configurations.push_back({
                false, useSIMD, 1, 32, mode
            });

            // Multithreaded configurations
            for (int tileSize : tileSizes) {
                for (unsigned int threadCount : threadCounts) {
                    configurations.push_back({
                        true, useSIMD, threadCount, tileSize, mode
                    });
                }
            }
        }
    }

    return configurations;
}

void BenchmarkRunner::runScene(const BenchmarkScene& benchmarkScene, const RenderConfig& config, std::ofstream& output) {
    const int width = 1280;
    const int height = 720;
    Framebuffer framebuffer (width, height, config.threadCount);

    for (int i = 0; i < warmupFrames; i++) {
        renderScene(framebuffer, benchmarkScene.scene, benchmarkScene.camera, config);
    }

    double totalFrameTime = 0.0;
    std::vector<double> frameTimes;
    frameTimes.reserve(measuredFrames);
    for (int i = 0; i < measuredFrames; i++) {
        auto start = std::chrono::steady_clock::now();
        renderScene(framebuffer, benchmarkScene.scene, benchmarkScene.camera, config);
        auto end = std::chrono::steady_clock::now();
        double frameTime = std::chrono::duration<double, std::milli>(end - start).count();
        totalFrameTime += frameTime;
        frameTimes.push_back(frameTime);
    }

    std::sort(frameTimes.begin(), frameTimes.end());
    double p50FrameTime = getPercentile(frameTimes, 0.50);
    double p95FrameTime = getPercentile(frameTimes, 0.95);
    double p99FrameTime = getPercentile(frameTimes, 0.99);
    double minFrameTime = frameTimes.front();
    double maxFrameTime = frameTimes.back();

    double averageFrameTime = totalFrameTime / measuredFrames;
    double averageFPS = 1000.0 / averageFrameTime;

    double squaredDifferences = 0.0;
    for (double frameTime : frameTimes) {
        double difference = frameTime - averageFrameTime;
        squaredDifferences += difference * difference;
    }

    double standardDeviation = std::sqrt(
        squaredDifferences / frameTimes.size()
    );

    output << benchmarkScene.name << ','
        << getShadingModeName(config.shadingMode) << ','
        << (config.multiThreaded ? "true" : "false") << ','
        << (config.useSIMD ? "true" : "false") << ','
        << config.threadCount << ','
        << config.tileSize << ','
        << warmupFrames << ','
        << measuredFrames << ','
        << std::fixed << std::setprecision(4)
        << averageFrameTime << ','
        << averageFPS << ','
        << p50FrameTime << ','
        << p95FrameTime << ','
        << p99FrameTime << ','
        << minFrameTime << ','
        << maxFrameTime << ','
        << standardDeviation << '\n';

    output.flush();
}

void BenchmarkRunner::run() {
    std::filesystem::create_directories("benchmarks");
    std::string filename = "benchmarks/benchmark_" + getTimestamp() + ".csv";
    std::ofstream output (filename);

    output << "scene,shading_mode,multithreaded,simd,thread_count,tile_size,"
        << "warmup_frames,measured_frames,"
        << "avg_frame_time_ms,avg_fps,"
        << "p50_frame_time_ms,p95_frame_time_ms,p99_frame_time_ms,"
        << "min_frame_time_ms,max_frame_time_ms,"
        << "std_dev_frame_time_ms\n";

    std::vector<BenchmarkScene> scenes = createBenchmarkScenes();
    std::vector<RenderConfig> configurations = createConfigurations();

    for (const BenchmarkScene& scene : scenes) {
        for (const RenderConfig& config : configurations) {
            runScene(scene, config, output);
        }
    }

    output.close();
}
