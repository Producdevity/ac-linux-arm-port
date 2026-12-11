#!/bin/bash
# Runs inside the build image (AArch64 Debian 11, glibc 2.31, LLVM 19 with libc++).
# Mounts: /src this repository (read-only), /build the build directory.
# Arguments are passed to CMake.
set -euo pipefail

LLVM=/usr/lib/llvm-19/bin
LLVM_LIB=/usr/lib/llvm-19/lib
git config --global --add safe.directory '*'
export CARGO_HOME=/build/cargo

paths="-fmacro-prefix-map=/src/= -fmacro-prefix-map=/build/="

# Dawn stays linked but is never initialised (Starlet draws); its backends are off.
cmake -S /src -B /build -G Ninja \
  -DCMAKE_BUILD_TYPE="${BUILD_TYPE:-RelWithDebInfo}" \
  -DCMAKE_C_COMPILER=$LLVM/clang -DCMAKE_CXX_COMPILER=$LLVM/clang++ \
  -DCMAKE_LINKER_TYPE=LLD \
  -DCMAKE_C_FLAGS="$paths" -DCMAKE_CXX_FLAGS="-stdlib=libc++ -fexperimental-library $paths" -DCMAKE_EXE_LINKER_FLAGS=-nostdlib++ \
  -DCMAKE_CXX_STANDARD_LIBRARIES="$LLVM_LIB/libc++.a $LLVM_LIB/libc++experimental.a $LLVM_LIB/libc++abi.a" \
  -DCMAKE_C_FLAGS_RELWITHDEBINFO="-O2 -g1 -DNDEBUG" -DCMAKE_CXX_FLAGS_RELWITHDEBINFO="-O2 -g1 -DNDEBUG" \
  -DAURORA_SDL3_PROVIDER=vendor -DAURORA_SDL3_LINKAGE=shared \
  -DSDL_X11_XTEST=OFF \
  -DAURORA_DAWN_PROVIDER=vendor -DAURORA_DAWN_LINKAGE=static \
  -DDAWN_ENABLE_VULKAN=OFF -DDAWN_ENABLE_DESKTOP_GL=OFF -DDAWN_ENABLE_OPENGLES=OFF -DDAWN_ENABLE_NULL=ON \
  -DDAWN_USE_X11=OFF -DBOREALIS_HTTP_BACKEND=none \
  -DFETCHCONTENT_BASE_DIR=/build/deps \
  "$@"

cmake --build /build --target acgc -j "${JOBS:-5}"
# The symbol table stays: crash reports in log.txt name the functions.
strip --strip-debug -o /build/bin/Nookery.stripped /build/bin/Nookery
# libc++ is linked statically; the packager ships its licence from the image.
cp /usr/share/doc/libc++-19-dev/copyright /build/bin/LICENSE.libcxx.txt
