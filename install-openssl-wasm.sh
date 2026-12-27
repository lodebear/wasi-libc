#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OPENSSL_WASM_ROOT="${OPENSSL_WASM_ROOT:-$ROOT/../openssl-wasm}"
WASI_TARGET="${WASI_TARGET:-wasm32-wasip2}"
SYSROOT="${WASI_SYSROOT:-$ROOT/sysroot-${WASI_TARGET#wasm32-}}"
case "$WASI_TARGET" in
  wasm32-wasip2) PRECOMPILED="$OPENSSL_WASM_ROOT/precompiled-wasip2" ;;
  wasm32-wasip1) PRECOMPILED="$OPENSSL_WASM_ROOT/precompiled" ;;
  *) echo "Unsupported OpenSSL target: $WASI_TARGET" >&2; exit 1 ;;
esac

if [[ ! -f "$SYSROOT/lib/$WASI_TARGET/libc.a" ]]; then
  echo "Build wasi-libc for $WASI_TARGET first." >&2
  exit 1
fi
if [[ ! -f "$PRECOMPILED/lib/libssl.a" || ! -f "$PRECOMPILED/lib/libcrypto.a" || ! -d "$PRECOMPILED/include/openssl" ]]; then
  echo "Run $OPENSSL_WASM_ROOT/build-wasi-sdk.sh for $WASI_TARGET first." >&2
  exit 1
fi

rm -rf "$SYSROOT/include/openssl"
cp -R "$PRECOMPILED/include/openssl" "$SYSROOT/include/"
cp "$PRECOMPILED/lib/"{libssl,libcrypto}.a "$SYSROOT/lib/$WASI_TARGET/"
echo "Installed OpenSSL into $SYSROOT for $WASI_TARGET"
