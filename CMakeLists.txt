
cmake_minimum_required(VERSION 3.20)

project(ZERO
    VERSION 0.1.0
    LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# --------------------------------
# Dependencies
# --------------------------------

include(FetchContent)

# Build SDL2 as a static library
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)

# Download SDL2
FetchContent_Declare(
    SDL2
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-2.32.10
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(SDL2)

# --------------------------------
# Shared
# --------------------------------

set(ZERO_RENDERER_SOURCES
    src/Loading/STLLoader.cpp
    src/Rendering/Camera.cpp
    src/Rendering/Clipping.cpp
    src/Rendering/Culling.cpp
    src/Rendering/Framebuffer.cpp
    src/Rendering/Renderer.cpp
    src/Math/Vec3.cpp
)

# --------------------------------
# ZERO Engine
# --------------------------------

add_executable(ZERO
    src/main.cpp
    src/Rendering/DebugOverlay.cpp
    src/Benchmarking/BenchmarkScenes.cpp
    ${ZERO_RENDERER_SOURCES}
)

# --------------------------------
# ZERO Benchmark
# --------------------------------

add_executable(ZERO_Benchmark
    src/Benchmarking/BenchmarkMain.cpp
    src/Benchmarking/BenchmarkRunner.cpp
    src/Benchmarking/BenchmarkScenes.cpp
    ${ZERO_RENDERER_SOURCES}
)

# --------------------------------
# Benchmark Instrumentation
# --------------------------------

option(ENABLE_BENCHMARKING "Enable benchmark instrumentation and logging" OFF)

if(ENABLE_BENCHMARKING)
    target_sources(ZERO PRIVATE
        src/Rendering/BenchmarkLogger.cpp
    )

    target_compile_definitions(ZERO PRIVATE ENABLE_BENCHMARKING)
endif()

# Link SDL2
if(TARGET SDL2::SDL2main)
    target_link_libraries(ZERO PRIVATE SDL2::SDL2main)
endif()

target_link_libraries(ZERO PRIVATE SDL2::SDL2-static)
