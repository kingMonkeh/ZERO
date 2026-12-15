#ifdef ENABLE_BENCHMARKING
#include <chrono>
#include "Rendering/BenchmarkLogger.h"
#endif

#include <SDL.h>
#include <algorithm>
#include <iostream>
#include <vector>
#include "Benchmarking/BenchmarkScenes.h"
#include "Loading/STLLoader.h"
#include "Geometry/Cube.h"
#include "Geometry/Mesh.h"
#include "Geometry/Scene.h"
#include "Geometry/SceneObject.h"
#include "Geometry/Sphere.h"
#include "Math/Transform.h"
#include "Math/Vec3.h"
#include "Math/Utils.h"
#include "Rendering/Framebuffer.h"
#include "Rendering/Camera.h"
#include "Rendering/Clipping.h"
#include "Rendering/Culling.h"
#include "Rendering/DebugOverlay.h"
#include "Rendering/Renderer.h"
#include "Rendering/RenderConfig.h"
#include "Rendering/Lighting/Lambertian.h"

int main(int argc, char* argv[])
{
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return 1;
    }

    int window_width = 1280;
    int window_height = 720;
    SDL_Window* window = SDL_CreateWindow(
        "ZERO Engine",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        window_width,
        window_height,
        SDL_WINDOW_SHOWN
    );

    if (!window)
    {
        std::cerr << "Window creation failed: " << SDL_GetError() << '\n';
        SDL_Quit();
        return 1;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(
        window,
        -1,
        SDL_RENDERER_SOFTWARE
    );

    SDL_Texture* texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_RGB24,
        SDL_TEXTUREACCESS_STREAMING,
        window_width,
        window_height
    );

    std::vector<BenchmarkScene> scenes = createBenchmarkScenes();
    scenes.insert(scenes.begin(), createDefaultScene());
    size_t activeSceneIndex = 0;
    BenchmarkScene& activeScene = scenes[activeSceneIndex];

    Framebuffer framebuffer (window_width, window_height);

    std::cout << "Framebuffer created: "
              << framebuffer.getWidth() << "x"
              << framebuffer.getHeight() << '\n';

    RenderConfig renderConfig {true, 8, 64};

    bool running = true;
    SDL_Event event;
    Uint64 previousCounter = SDL_GetPerformanceCounter();
    DebugOverlay debugOverlay;

    #ifdef ENABLE_BENCHMARKING
    BenchmarkLogger benchmarkLogger;
    #endif

    while (running) {
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = false;
            }

            if (event.type == SDL_KEYDOWN && event.key.repeat == 0) {
                switch (event.key.keysym.sym) {
                    case SDLK_n:
                        activeSceneIndex = (activeSceneIndex + 1) % scenes.size();
                        break;
                    case SDLK_m:
                        renderConfig.multiThreaded = !renderConfig.multiThreaded;
                        break;

                    #ifdef ENABLE_BENCHMARKING
                    case SDLK_b:
                        if (benchmarkLogger.isRecording()) {
                            benchmarkLogger.stopRecording();
                        }
                        else {
                            auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
                                std::chrono::system_clock::now().time_since_epoch()
                            ).count();

                            std::string filename = "benchmarks/benchmark_" + std::to_string(timestamp) + ".csv";
                            benchmarkLogger.startRecording(filename);
                        }
                        break;
                    #endif

                    case SDLK_PLUS:
                    case SDLK_EQUALS:
                        renderConfig.threadCount = std::min(32u, renderConfig.threadCount + 1);
                        break;

                    case SDLK_MINUS:
                        renderConfig.threadCount = std::max(1u, renderConfig.threadCount - 1);
                        break;
                    
                    case SDLK_LEFTBRACKET:
                        renderConfig.tileSize = std::max(8, renderConfig.tileSize / 2);
                        break;

                    case SDLK_RIGHTBRACKET:
                        renderConfig.tileSize = std::min(256, renderConfig.tileSize * 2);
                        break;
                }
            }
        }

        BenchmarkScene& activeScene = scenes[activeSceneIndex];

        // Compute delta time
        Uint64 currentCounter = SDL_GetPerformanceCounter();
        float deltaTime = static_cast<float>(currentCounter - previousCounter) / SDL_GetPerformanceFrequency();
        previousCounter = currentCounter;

        // Read keyboard input

        const Uint8* keyboardState = SDL_GetKeyboardState(nullptr);
        Vec3 movement{0, 0, 0};
        if (keyboardState[SDL_SCANCODE_W]) movement.z += 1;
        if (keyboardState[SDL_SCANCODE_S]) movement.z -= 1;
        if (keyboardState[SDL_SCANCODE_A]) movement.x -= 1;
        if (keyboardState[SDL_SCANCODE_D]) movement.x += 1;
        if (keyboardState[SDL_SCANCODE_SPACE]) movement.y += 1;
        if (keyboardState[SDL_SCANCODE_LSHIFT]) movement.y -= 1;

        if (movement.length() > 0.0f) {
            movement = movement.normalized();
        }

        activeScene.camera.move(movement * 5.0f * deltaTime);

        Vec3 rotation{0, 0, 0};
        if (keyboardState[SDL_SCANCODE_I]) rotation.x -= 1;
        if (keyboardState[SDL_SCANCODE_K]) rotation.x += 1;
        if (keyboardState[SDL_SCANCODE_J]) rotation.y -= 1;
        if (keyboardState[SDL_SCANCODE_L]) rotation.y += 1;

        activeScene.camera.rotateBy(rotation * 1.5f * deltaTime);

        RenderStats renderStats = renderScene(framebuffer, activeScene.scene, activeScene.camera, renderConfig);

        // Compute Debug Stats
        debugOverlay.update(deltaTime);
        debugOverlay.render(framebuffer, renderConfig.multiThreaded, renderConfig.threadCount, renderConfig.tileSize);

        // Display framebuffer
        SDL_UpdateTexture(
          texture,
          nullptr,
          framebuffer.getPixels(),
          window_width * sizeof(Color)
        );

        SDL_RenderClear(renderer);
        SDL_RenderCopy(renderer, texture, nullptr, nullptr);
        SDL_RenderPresent(renderer);

        #ifdef ENABLE_BENCHMARKING
        if (benchmarkLogger.isRecording()) {
            benchmarkLogger.recordFrame(
                deltaTime * 1000.0f,
                renderConfig.multiThreaded,
                renderConfig.threadCount,
                renderConfig.tileSize,
                renderStats.triangleCount,
                renderStats.culledCount,
                renderStats.rasterStats
            );
        }
        #endif
    }

    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;

}
