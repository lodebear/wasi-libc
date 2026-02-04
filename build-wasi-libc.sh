#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WASI_SDK_PATH="${WASI_SDK_PATH:-${WASI_SDK_ROOT:-}}"

if [[ -z "${WASI_SDK_PATH}" ]]; then
  echo "Set WASI_SDK_PATH (or WASI_SDK_ROOT) to your wasi-sdk install."
  exit 1
fi

CC="${WASI_SDK_PATH}/bin/clang"
AR="${WASI_SDK_PATH}/bin/llvm-ar"
RANLIB="${WASI_SDK_PATH}/bin/llvm-ranlib"

if [[ ! -x "${CC}" ]]; then
  echo "clang not found at ${CC}"
  exit 1
fi

BUILD_DIR="${ROOT}/build-monocp"
INSTALL_DIR="${ROOT}/sysroot-monocp"

cmake -S "${ROOT}" -B "${BUILD_DIR}" \
  -DCMAKE_C_COMPILER="${CC}" \
  -DCMAKE_AR="${AR}" \
  -DCMAKE_RANLIB="${RANLIB}" \
  -DTARGET_TRIPLE=wasm32-wasip1 \
  -DCMAKE_INSTALL_PREFIX="${INSTALL_DIR}" \
  -DBUILD_TESTS=OFF

cmake --build "${BUILD_DIR}" -j
cmake --install "${BUILD_DIR}"

echo "Installed sysroot to ${INSTALL_DIR}"
