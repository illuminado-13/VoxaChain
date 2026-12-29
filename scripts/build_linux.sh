#!/usr/bin/env bash
set -euo pipefail

BUILD_DIR="${1:-build}"
BUILD_TYPE="${2:-Release}"

echo "==> Configurando VoxaChain ($BUILD_TYPE)..."
cmake -B "$BUILD_DIR" -G Ninja \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DVOXACHAIN_BUILD_SUITE=ON \
    -DVOXACHAIN_BUILD_STANDALONE=OFF \
    -DVOXACHAIN_BUILD_TESTS=ON

echo "==> Compilando tests y suite VST3..."
cmake --build "$BUILD_DIR" --parallel

echo "==> Ejecutando pruebas DSP..."
ctest --test-dir "$BUILD_DIR" --output-on-failure

echo "==> Listo. Artefactos VST3 en $BUILD_DIR/*_artefacts/$BUILD_TYPE/VST3/"
