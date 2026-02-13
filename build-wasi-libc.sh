#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
WASI_SDK_PATH="${WASI_SDK_PATH:-${WASI_SDK_ROOT:-}}"
WASI_TARGET="${WASI_TARGET:-wasm32-wasip2}"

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

case "${WASI_TARGET}" in
  wasm32-wasip1)
    DEFAULT_BUILD_DIR="${ROOT}/build-wasip1"
    DEFAULT_INSTALL_DIR="${ROOT}/sysroot-wasip1"
    ;;
  wasm32-wasip2)
    DEFAULT_BUILD_DIR="${ROOT}/build-wasip2"
    DEFAULT_INSTALL_DIR="${ROOT}/sysroot-wasip2"
    ;;
  *)
    DEFAULT_BUILD_DIR="${ROOT}/build-${WASI_TARGET}"
    DEFAULT_INSTALL_DIR="${ROOT}/sysroot-${WASI_TARGET}"
    ;;
esac

BUILD_DIR="${WASI_BUILD_DIR:-${DEFAULT_BUILD_DIR}}"
INSTALL_DIR="${WASI_SYSROOT:-${DEFAULT_INSTALL_DIR}}"

cmake -S "${ROOT}" -B "${BUILD_DIR}" \
  -DCMAKE_C_COMPILER="${CC}" \
  -DCMAKE_AR="${AR}" \
  -DCMAKE_RANLIB="${RANLIB}" \
  -DTARGET_TRIPLE="${WASI_TARGET}" \
  -DCMAKE_INSTALL_PREFIX="${INSTALL_DIR}" \
  -DBUILD_TESTS=OFF

cmake --build "${BUILD_DIR}" -j
cmake --install "${BUILD_DIR}"

echo "Installed ${WASI_TARGET} sysroot to ${INSTALL_DIR}"
