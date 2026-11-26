# Build environment: AArch64 Debian 11 (glibc 2.31, the oldest the supported firmware ships)
# with LLVM 19 and LLVM's C++ library.
#
# Stage "base" matches the Dusklight port's dusk-ab:bullseye image. Bullseye's libstdc++ 10 lacks
# C++20 pieces Aurora and Nookery use (std::bit_cast, atomic wait/notify, <chrono> calendar types,
# std::ranges algorithms), so stage "build" adds libc++, which the build links statically, and
# the profile runtime and llvm-profdata for profile-guided optimization.
FROM --platform=linux/arm64 debian:bullseye AS base

RUN printf '%s\n' 'deb http://archive.debian.org/debian bullseye main' \
      'deb http://archive.debian.org/debian-security bullseye-security main' > /etc/apt/sources.list \
 && rm -f /etc/apt/sources.list.d/*
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      build-essential git curl ca-certificates python3 python3-pip ninja-build pkg-config file \
      libsdl2-dev libgles2-mesa-dev libegl1-mesa-dev libpng-dev zlib1g-dev libfreetype6-dev \
      libjpeg62-turbo-dev libssl-dev gnupg \
 && rm -rf /var/lib/apt/lists/*
RUN curl -sSf https://apt.llvm.org/llvm-snapshot.gpg.key | gpg --dearmor -o /usr/share/keyrings/llvm.gpg \
 && echo 'deb [signed-by=/usr/share/keyrings/llvm.gpg] http://apt.llvm.org/bullseye/ llvm-toolchain-bullseye-19 main' \
      > /etc/apt/sources.list.d/llvm.list \
 && apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends clang-19 lld-19 \
 && rm -rf /var/lib/apt/lists/*
RUN pip3 install --no-cache-dir cmake==3.31.6
ENV RUSTUP_HOME=/opt/rustup CARGO_HOME=/opt/cargo PATH=/opt/cargo/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
RUN curl -sSf https://sh.rustup.rs | sh -s -- -y --no-modify-path --profile minimal --default-toolchain 1.91.0

FROM base AS build
RUN apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends libc++-19-dev libc++abi-19-dev \
      libclang-rt-19-dev llvm-19 \
 && rm -rf /var/lib/apt/lists/*
