#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."

cmake -S . -B build-server \
  -DCMAKE_BUILD_TYPE=Release \
  -DLEGACYSTRIKE_BUILD_CLIENT=OFF \
  -DLEGACYSTRIKE_BUILD_SERVER=ON

cmake --build build-server --parallel

echo "Server built: ./build-server/legacystrike_server"
