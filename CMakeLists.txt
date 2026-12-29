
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

# SIMDE
FetchContent_Declare(
    simde
    GIT_REPOSITORY https://github.com/simd-everywhere/simde.git
    GIT_TAG v0.8.2
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR unused
)

FetchContent_MakeAvailable(simde)

# Build SDL2 as a static library
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)

if(EMSCRIPTEN)
    set(SDL_PTHREADS ON CACHE BOOL "" FORCE)
endif()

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
    src/External/stb_image.cpp
    src/Geometry/Mesh.cpp
    src/Loading/GLBLoader.cpp
    src/Loading/STLLoader.cpp
    src/Rendering/Camera.cpp
    src/Rendering/Clipping.cpp
    src/Rendering/Culling.cpp
    src/Rendering/Framebuffer.cpp
    src/Rendering/Renderer.cpp
    src/Rendering/ThreadPool.cpp
    src/Math/Mat4.cpp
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

if(EMSCRIPTEN)
    set_target_properties(ZERO PROPERTIES
        SUFFIX ".html"
    )
    target_compile_options(ZERO PRIVATE 
        -fexceptions
        -pthread
        -msimd128
    )
    target_link_options(ZERO PRIVATE 
        -fexceptions
        -pthread
        "--shell-file"
        "${CMAKE_SOURCE_DIR}/web/shell.html"
        "--preload-file"
        "${CMAKE_SOURCE_DIR}/assets@/assets"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sINITIAL_MEMORY=134217728"
        "-sPTHREAD_POOL_SIZE=16"
        "-sPTHREADS_DEBUG=1"
    )
    # Relink when the custom shell template changes.
    set_property(TARGET ZERO APPEND PROPERTY LINK_DEPENDS
        "${CMAKE_SOURCE_DIR}/web/shell.html"
    )
endif()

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

# SIMDe
target_include_directories(ZERO PRIVATE
    ${simde_SOURCE_DIR}
)

target_include_directories(ZERO_Benchmark PRIVATE
    ${simde_SOURCE_DIR}
)
