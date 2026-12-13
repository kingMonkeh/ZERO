
#include "BenchmarkLogger.h"

#include <iomanip>
#include <iostream>

void BenchmarkLogger::startRecording(const std::string& filename) {
    outputFile.open(filename);

    outputFile
        << "frame_time_ms,"
        << "fps,"
        << "multithreaded,"
        << "thread_count,"
        << "tile_size,"
        << "triangle_count,"
        << "culled_count,"
        << "pixels_tested,"
        << "pixels_covered,"
        << "pixels_passed_depth\n";

    std::cout << "Benchmark recording started: " << filename << '\n';
}

void BenchmarkLogger::recordFrame(
    float frameTime,
    bool multiThreaded,
    unsigned int threadCount,
    int tileSize,
    int triangleCount,
    int culledCount,
    const RasterStats& rasterStats
) {
    float fps = 1000.0f / frameTime;

    outputFile
        << std::fixed << std::setprecision(3)
        << frameTime << ','
        << fps << ','
        << (multiThreaded ? "true" : "false") << ','
        << threadCount << ','
        << tileSize << ','
        << triangleCount << ','
        << culledCount << ','
        << rasterStats.pixelsTested << ','
        << rasterStats.pixelsCovered << ','
        << rasterStats.pixelsPassedDepth << '\n';
}

void BenchmarkLogger::stopRecording() {
    outputFile.close();

    std::cout << "Benchmark recording stopped.\n";
}

bool BenchmarkLogger::isRecording() const {
    return outputFile.is_open();
}
