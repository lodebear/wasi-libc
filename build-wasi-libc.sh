#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
: "${WASI_SDK_PATH:?Set WASI_SDK_PATH to wasi-sdk 35}"
WASI_TARGET="${WASI_TARGET:-wasm32-wasip2}"
BUILD_DIR="${WASI_BUILD_DIR:-$ROOT/build-${WASI_TARGET#wasm32-}}"
SYSROOT="${WASI_SYSROOT:-$ROOT/sysroot-${WASI_TARGET#wasm32-}}"
CC="$WASI_SDK_PATH/bin/clang"

cmake -S "$ROOT" -B "$BUILD_DIR" \
  -DCMAKE_C_COMPILER="$CC" \
  -DCMAKE_AR="$WASI_SDK_PATH/bin/llvm-ar" \
  -DCMAKE_RANLIB="$WASI_SDK_PATH/bin/llvm-ranlib" \
  -DWASM_COMPONENT_LD_EXECUTABLE="$WASI_SDK_PATH/bin/wasm-component-ld" \
  -DBUILTINS_LIB="$("$CC" --target="$WASI_TARGET" --print-libgcc-file-name)" \
  -DCMAKE_C_FLAGS="-ffile-prefix-map=$ROOT=/src/wasi-libc -ffile-prefix-map=$BUILD_DIR=/build/wasi-libc" \
  -DTARGET_TRIPLE="$WASI_TARGET" \
  -DCMAKE_INSTALL_PREFIX="$SYSROOT" \
  -DBUILD_TESTS=OFF

cmake --build "$BUILD_DIR" --parallel "${JOBS:-8}"
cmake --install "$BUILD_DIR"

# wasi-libc supplies the C headers and libraries. qpdf and Tesseract also
# need the SDK's C++ headers, libc++/libc++abi and exception runtime.
if [[ "$WASI_TARGET" == wasm32-wasip2 ]]; then
  SDK_ROOT="$WASI_SDK_PATH/share/wasi-sysroot"
  for dir in include/c++ "include/$WASI_TARGET/eh" "lib/$WASI_TARGET/eh" "lib/$WASI_TARGET/noeh"; do
    mkdir -p "$SYSROOT/$dir"
    cp -R "$SDK_ROOT/$dir/." "$SYSROOT/$dir/"
  done
fi
echo "Installed $WASI_TARGET sysroot to $SYSROOT"
