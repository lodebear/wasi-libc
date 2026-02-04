#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OPENSSL_WASM_ROOT="${OPENSSL_WASM_ROOT:-${ROOT}/../openssl-wasm}"
SYSROOT="${WASI_SYSROOT:-${ROOT}/sysroot-monocp}"
PRECOMPILED="${OPENSSL_WASM_ROOT}/precompiled"

if [[ ! -d "${PRECOMPILED}" ]]; then
  echo "OpenSSL WASM precompiled directory not found at ${PRECOMPILED}."
  echo "Clone https://github.com/jedisct1/openssl-wasm into ${OPENSSL_WASM_ROOT} or set OPENSSL_WASM_ROOT."
  exit 1
fi

if [[ ! -d "${SYSROOT}" ]]; then
  echo "Sysroot not found at ${SYSROOT}. Build wasi-libc first."
  exit 1
fi

mkdir -p "${SYSROOT}/include" "${SYSROOT}/lib/wasm32-wasip1"

rm -rf "${SYSROOT}/include/openssl"
cp -R "${PRECOMPILED}/include/openssl" "${SYSROOT}/include/"
cp -f "${PRECOMPILED}/lib/libssl.a" "${SYSROOT}/lib/wasm32-wasip1/"
cp -f "${PRECOMPILED}/lib/libcrypto.a" "${SYSROOT}/lib/wasm32-wasip1/"

echo "Installed OpenSSL headers/libs into ${SYSROOT}"
