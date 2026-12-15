#ifdef ENABLE_BENCHMARKING
#include <chrono>
#include "Rendering/BenchmarkLogger.h"
#endif

#include <SDL.h>
#include <algorithm>
#include <iostream>
#include <vector>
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

    Framebuffer framebuffer (window_width, window_height);

    float cameraNearPlane = 0.1f;
    Vec3 cameraPosition {3, 3, 0};
    Vec3 cameraRotation {0, 0, 0};
    Camera camera (90.0f, cameraNearPlane, cameraPosition, cameraRotation);

    Color red = {255, 0, 0};
    Color blue = {0, 255, 0};
    Color green = {0, 0, 255};
    Color white = {255, 255, 255};

    Scene scene;
    scene.ambientLight = {white, 0.12f};
    scene.directionalLights.push_back({Vec3{0, 1, -1}.normalized(), white});
    scene.objects.push_back({createCube(), {0, 0, 5}, {toRadians(270.0f), toRadians(30.0f), 0}, {1.0f, 1.0f, 1.0f}, {{255, 0, 0}}});
    scene.objects.push_back({createCube(), {5, 0, 5}, {toRadians(255.0f), 0, 0}, {1.0f, 1.0f, 1.0f}, {{0, 255, 0}}});
    scene.objects.push_back({createCube(), {-3, 0, 5}, {toRadians(270.0f), 0, 0}, {1.0f, 1.0f, 1.0f}, {{0, 0, 255}}});
    scene.objects.push_back({createSphere(), {3, 0, 8}, {0, 0, 0}, {1.0f, 1.0f, 1.0f}, {255, 255, 0}});
    scene.objects.push_back({loadBinarySTL("assets/porolick.stl", true), {0, 0, 25}, {toRadians(270.0f), toRadians(180.0f), toRadians(0.0f)}, {0.1f, 0.1f, 0.1f}, {{255, 0, 0}, 0.5f, 32.0f}});

    std::cout << "Framebuffer created: "
              << framebuffer.getWidth() << "x"
              << framebuffer.getHeight() << '\n';

    int tileSize = 32;
    bool multiThreaded = true;
    unsigned int threadCount = 4;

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
                    case SDLK_m:
                        multiThreaded = !multiThreaded;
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
                        threadCount = std::min(32u, threadCount + 1);
                        break;

                    case SDLK_MINUS:
                        threadCount = std::max(1u, threadCount - 1);
                        break;
                    
                    case SDLK_LEFTBRACKET:
                        tileSize = std::max(8, tileSize / 2);
                        break;

                    case SDLK_RIGHTBRACKET:
                        tileSize = std::min(256, tileSize * 2);
                        break;
                }
            }
        }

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

        camera.move(movement * 5.0f * deltaTime);

        Vec3 rotation{0, 0, 0};
        if (keyboardState[SDL_SCANCODE_I]) rotation.x -= 1;
        if (keyboardState[SDL_SCANCODE_K]) rotation.x += 1;
        if (keyboardState[SDL_SCANCODE_J]) rotation.y -= 1;
        if (keyboardState[SDL_SCANCODE_L]) rotation.y += 1;

        camera.rotateBy(rotation * 1.5f * deltaTime);

        // Render scene

        framebuffer.clear(white);

        int culled = 0;
        int triangleCount = 0;

        std::vector<RasterTriangle> rasterTriangles;
        for (const SceneObject& object : scene.objects) {

            const Mesh& mesh = object.mesh;
            std::vector<Vec3> transformedVertices;

            for (const Vec3& vertex : mesh.vertices) {
                Vec3 scaled = scale(vertex, object.scale);
                Vec3 rotated = rotateX(scaled, object.rotation.x);
                rotated = rotateY(rotated, object.rotation.y);
                rotated = rotateZ(rotated, object.rotation.z);
                Vec3 translated = translate(rotated, object.position);
                transformedVertices.push_back(translated);
            }

            for (const Triangle& triangle : mesh.triangles) {

                const Vec3& a = transformedVertices[triangle.a];
                const Vec3& b = transformedVertices[triangle.b];
                const Vec3& c = transformedVertices[triangle.c];

                Triangle3D worldSpaceTriangle {a, b, c};

                Triangle3D cameraSpaceTriangle {
                    camera.worldToCamera(a),
                    camera.worldToCamera(b),
                    camera.worldToCamera(c)
                };

                // Back-face culling - {0, 0, 0} represents camera position after worldToCamera transformation
                if (isBackFacing(cameraSpaceTriangle.a, cameraSpaceTriangle.b, cameraSpaceTriangle.c, {0, 0, 0})) {
                    culled++;
                    continue;
                }

                // Lighting
                Vec3 normal = worldSpaceTriangle.getNormal();
                Vec3 triangleSurfaceCenter = worldSpaceTriangle.getMiddle();
                Vec3 cameraDirection = (camera.getPosition() - triangleSurfaceCenter).normalized();
                LightingResult lighting = calculateIllumination(normal, cameraDirection, object.material, scene);
                Color finalColor = applyIllumination(object.material.albedo, lighting);

                std::vector<Triangle3D> clippedTriangles = clipTriangleAgainstNearPlane(cameraSpaceTriangle, camera.getNearPlane());

                for (const Triangle3D& clippedTriangle : clippedTriangles) {
                    triangleCount++;
                    Vec2 p1_projected = camera.project(clippedTriangle.a, window_width, window_height);
                    Vec2 p2_projected = camera.project(clippedTriangle.b, window_width, window_height);
                    Vec2 p3_projected = camera.project(clippedTriangle.c, window_width, window_height);

                    rasterTriangles.push_back({
                        p1_projected, p2_projected, p3_projected,
                        clippedTriangle.a.z, clippedTriangle.b.z, clippedTriangle.c.z,
                        finalColor
                    });
                }

            }

        }

        RasterStats rasterStats;
        if (multiThreaded) {
            rasterStats = framebuffer.drawTrianglesMultithreaded(rasterTriangles, tileSize, threadCount);
        }
        else {
            for (const RasterTriangle& triangle : rasterTriangles) {
                RasterStats triangleStats = framebuffer.drawTriangle(
                    triangle.a, triangle.b, triangle.c,
                    triangle.zA, triangle.zB, triangle.zC,
                    triangle.color
                );

                rasterStats.add(triangleStats);
            }
        }

        // Compute Debug Stats
        debugOverlay.update(deltaTime);
        debugOverlay.render(framebuffer, multiThreaded, threadCount, tileSize);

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
                multiThreaded,
                threadCount,
                tileSize,
                triangleCount,
                culled,
                rasterStats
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
