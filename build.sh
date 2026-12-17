#!/bin/bash
set -e

uv tool install cmake
export PATH="$HOME/.local/bin:$PATH"

if [ ! -f emsdk/emsdk ]; then
  rm -rf emsdk
  git clone --depth 1 https://github.com/emscripten-core/emsdk.git
fi
./emsdk/emsdk install latest
./emsdk/emsdk activate latest
source ./emsdk/emsdk_env.sh

emcmake cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target ZERO -j
