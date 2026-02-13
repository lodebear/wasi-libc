#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
OPENSSL_WASM_ROOT="${OPENSSL_WASM_ROOT:-${ROOT}/../openssl-wasm}"
WASI_TARGET="${WASI_TARGET:-wasm32-wasip2}"

case "${WASI_TARGET}" in
  wasm32-wasip1)
    DEFAULT_SYSROOT="${ROOT}/sysroot-wasip1"
    ;;
  wasm32-wasip2)
    DEFAULT_SYSROOT="${ROOT}/sysroot-wasip2"
    ;;
  *)
    DEFAULT_SYSROOT="${ROOT}/sysroot-${WASI_TARGET}"
    ;;
esac

SYSROOT="${WASI_SYSROOT:-${DEFAULT_SYSROOT}}"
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

mkdir -p "${SYSROOT}/include" "${SYSROOT}/lib/${WASI_TARGET}"

rm -rf "${SYSROOT}/include/openssl"
cp -R "${PRECOMPILED}/include/openssl" "${SYSROOT}/include/"
cp -f "${PRECOMPILED}/lib/libssl.a" "${SYSROOT}/lib/${WASI_TARGET}/"
cp -f "${PRECOMPILED}/lib/libcrypto.a" "${SYSROOT}/lib/${WASI_TARGET}/"

echo "Installed OpenSSL headers/libs into ${SYSROOT} for ${WASI_TARGET}"
