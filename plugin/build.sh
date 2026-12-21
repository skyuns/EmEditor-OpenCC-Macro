#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

echo "[1/3] Compiling Win32 resources (BoostCVT_Plugin.rc -> BoostCVT_Plugin.res)..."
x86_64-w64-mingw32-windres BoostCVT_Plugin.rc -O coff -o BoostCVT_Plugin.res

echo "[2/3] Cross-compiling BoostCVT_Plugin.dll (x86_64 Windows, C++17, fully static)..."
x86_64-w64-mingw32-g++ \
    -O3 -std=c++17 -Wall -Wextra \
    -shared -mwindows -static -static-libgcc -static-libstdc++ \
    -Wl,--enable-stdcall-fixup -Wl,--kill-at -Wl,--gc-sections -s \
    BoostCVT_Plugin.cpp BoostCVT_Plugin.res exports.def \
    -o BoostCVT_Plugin.dll \
    -luser32 -lkernel32

echo "[3/3] Verifying PE64 binary..."
ls -lh BoostCVT_Plugin.dll
file BoostCVT_Plugin.dll
echo "=== DLL Dependencies ==="
x86_64-w64-mingw32-objdump -p BoostCVT_Plugin.dll | grep "DLL Name:"
echo "=== Export Table ==="
x86_64-w64-mingw32-objdump -p BoostCVT_Plugin.dll | awk '/\[Ordinal\/Name Pointer\] Table/,/^$/'
