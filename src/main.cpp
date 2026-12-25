#ifdef ENABLE_BENCHMARKING
#include <chrono>
#include "Rendering/BenchmarkLogger.h"
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#include <SDL.h>
#include <algorithm>
#include <iostream>
#include <vector>
#include "Benchmarking/BenchmarkScenes.h"
#include "Loading/GLBLoader.h"
#include "Loading/STLLoader.h"
#include "Geometry/Cube.h"
#include "Geometry/Mesh.h"
#include "Geometry/Scene.h"
#include "Geometry/MeshInstance.h"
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
#include "Rendering/Lighting/ShadingContext.h"

constexpr unsigned int MAX_THREADS = 16;

struct AppState {
    int windowWidth;
    int windowHeight;

    SDL_Window* window;
    SDL_Renderer* renderer;
    SDL_Texture* texture;

    std::vector<BenchmarkScene> scenes;
    size_t activeSceneIndex = 0;

    Framebuffer framebuffer;
    RenderConfig renderConfig {false, false, 8, 64, ShadingMode::Flat};

    bool running = true;
    Uint64 previousCounter;

    DebugOverlay debugOverlay;

    #ifdef ENABLE_BENCHMARKING
    BenchmarkLogger benchmarkLogger;
    #endif

    AppState(
        int width,
        int height,
        SDL_Window* sdlWindow,
        SDL_Renderer* sdlRenderer,
        SDL_Texture* sdlTexture
    )
        : windowWidth(width),
          windowHeight(height),
          window(sdlWindow),
          renderer(sdlRenderer),
          texture(sdlTexture),
          scenes(createBenchmarkScenes()),
          framebuffer(width, height, MAX_THREADS),
          previousCounter(SDL_GetPerformanceCounter())
    {
        std::cout << "Framebuffer created: " << framebuffer.getWidth() << "x" << framebuffer.getHeight() << '\n';
    }
};

void resizeApp (AppState* app, int width, int height) {
    if (width <= 0 || height <= 0) return;

    SDL_Texture* newTexture = SDL_CreateTexture(
        app->renderer,
        SDL_PIXELFORMAT_RGB24,
        SDL_TEXTUREACCESS_STREAMING,
        width,
        height
    );

    SDL_DestroyTexture(app->texture);
    app->texture = newTexture;

    app->windowWidth = width;
    app->windowHeight = height;
    app->framebuffer.resize(width, height);
}

void mainLoop (void* arg) {
    AppState* app = static_cast<AppState*>(arg);

    SDL_Event event;

    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            app->running = false;
        }

        if (event.type == SDL_WINDOWEVENT &&
            (event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
             event.window.event == SDL_WINDOWEVENT_RESIZED)) {
            resizeApp(app, event.window.data1, event.window.data2);
        }

        if (event.type == SDL_KEYDOWN && event.key.repeat == 0) {
            switch (event.key.keysym.sym) {
                case SDLK_o:
                    app->renderConfig.useSIMD = !app->renderConfig.useSIMD;
                    break;
                case SDLK_p:
                    app->renderConfig.shadingMode =
                        app->renderConfig.shadingMode == ShadingMode::Flat ? ShadingMode::Phong : ShadingMode::Flat;
                    break;
                case SDLK_n:
                    app->activeSceneIndex = (app->activeSceneIndex + 1) % app->scenes.size();
                    break;
                case SDLK_m:
                    app->renderConfig.multiThreaded = !app->renderConfig.multiThreaded;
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
                    app->renderConfig.threadCount = std::min(MAX_THREADS, app->renderConfig.threadCount + 1);
                    break;

                case SDLK_MINUS:
                    app->renderConfig.threadCount = std::max(1u, app->renderConfig.threadCount - 1);
                    break;
                
                case SDLK_LEFTBRACKET:
                    app->renderConfig.tileSize = std::max(8, app->renderConfig.tileSize / 2);
                    break;

                case SDLK_RIGHTBRACKET:
                    app->renderConfig.tileSize = std::min(256, app->renderConfig.tileSize * 2);
                    break;
            }
        }
    }

    BenchmarkScene& activeScene = app->scenes[app->activeSceneIndex];

    // Compute delta time
    Uint64 currentCounter = SDL_GetPerformanceCounter();
    float deltaTime = static_cast<float>(currentCounter - app->previousCounter) / SDL_GetPerformanceFrequency();
    app->previousCounter = currentCounter;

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

    RenderStats renderStats = renderScene(app->framebuffer, activeScene.scene, activeScene.camera, app->renderConfig);

    // Compute Debug Stats
    app->debugOverlay.update(deltaTime);
    app->debugOverlay.render(
        app->framebuffer, app->renderConfig.multiThreaded, app->renderConfig.useSIMD, app->renderConfig.threadCount, app->renderConfig.tileSize
    );

    // Display framebuffer
    SDL_UpdateTexture(
        app->texture,
        nullptr,
        app->framebuffer.getPixels(),
        app->windowWidth * sizeof(Color)
    );

    SDL_RenderClear(app->renderer);
    SDL_RenderCopy(app->renderer, app->texture, nullptr, nullptr);
    SDL_RenderPresent(app->renderer);

    #ifdef ENABLE_BENCHMARKING
    if (benchmarkLogger.isRecording()) {
        benchmarkLogger.recordFrame(
            deltaTime * 1000.0f,
            app->renderConfig.multiThreaded,
            app->renderConfig.threadCount,
            app->renderConfig.tileSize,
            renderStats.triangleCount,
            renderStats.culledCount,
            renderStats.rasterStats
        );
    }
    #endif
}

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
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE
    );

    if (!window) {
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

    static AppState app(
        window_width,
        window_height,
        window,
        renderer,
        texture
    );

    #ifdef __EMSCRIPTEN__
        emscripten_set_main_loop_arg(
            mainLoop,
            &app,
            0,
            1
        );
    #else
        while (app.running) {
            mainLoop(&app);
        }

        SDL_DestroyTexture(texture);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
    #endif

    return 0;

}
