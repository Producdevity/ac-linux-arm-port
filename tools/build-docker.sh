#!/bin/bash
# Builds the port for Linux AArch64 in the bullseye build container and packages it.
# Usage: tools/build-docker.sh [--pgo-generate | --pgo-use FILE.profdata] [--no-package]
# Environment: BUILD_DIR (default build/aarch64), DIST_DIR (default dist), JOBS (default 5), IMAGE
# (default ac-linux-arm-build:bullseye-libcxx, built when missing), BUILD_TYPE (default
# RelWithDebInfo), and the packager's SDL3_SHIM or PORTMASTER_MV_DIR.
set -euo pipefail

root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
: "${IMAGE:=ac-linux-arm-build:bullseye-libcxx}"
: "${BUILD_DIR:=$root/build/aarch64}"
: "${DIST_DIR:=$root/dist}"
: "${JOBS:=5}"
: "${BUILD_TYPE:=RelWithDebInfo}"

profile_args=(-DACGC_PROFILE_GENERATE=OFF -DACGC_PROFILE_USE=)
package=yes
while [ $# -gt 0 ]; do
    case "$1" in
        --pgo-generate)
            profile_args=(-DACGC_PROFILE_GENERATE=ON -DACGC_PROFILE_USE=)
            shift
            ;;
        --pgo-use)
            [ -f "${2:-}" ] || {
                echo "--pgo-use needs a .profdata file" >&2
                exit 2
            }
            profile=$(cd "$(dirname "$2")" && pwd)/$(basename "$2")
            profile_args=(-DACGC_PROFILE_GENERATE=OFF "-DACGC_PROFILE_USE=/profile/$(basename "$profile")")
            shift 2
            ;;
        --no-package)
            package=no
            shift
            ;;
        *)
            echo "usage: $0 [--pgo-generate | --pgo-use FILE.profdata] [--no-package]" >&2
            exit 2
            ;;
    esac
done

for dir in third_party/nookery/extern/aurora third_party/starlet/third_party/zstd third_party/sbc-port-overlay; do
    [ -n "$(ls -A "$root/$dir" 2> /dev/null)" ] || {
        echo "$dir is empty; run git submodule update --init --recursive" >&2
        exit 1
    }
done
if ! docker image inspect "$IMAGE" > /dev/null 2>&1; then
    docker build --target build -t "$IMAGE" "$root/docker"
fi
mkdir -p "${BUILD_DIR:?}"

mounts=(-v "$root:/src:ro" -v "$BUILD_DIR:/build")
[ -n "${profile:-}" ] && mounts+=(-v "$(dirname "$profile"):/profile:ro")
docker run --rm "${mounts[@]}" -e JOBS="$JOBS" -e BUILD_TYPE="$BUILD_TYPE" \
    "$IMAGE" bash /src/tools/container-build.sh ${profile_args[@]+"${profile_args[@]}"}

if [ "$package" = yes ]; then
    "$root/tools/package-portmaster.sh" "$BUILD_DIR" "$DIST_DIR"
fi
