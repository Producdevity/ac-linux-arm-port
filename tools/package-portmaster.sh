#!/bin/bash
# Builds the PortMaster port folder and an installable animalcrossing.zip from a build directory
# of tools/build-docker.sh.
#
# The game loads libSDL3.so.0 from libs.aarch64. The package ships the SDL3 build of
# PortMaster-MV-New's Dusklight port, whose "sdl2" drivers pass video, audio and input to the
# firmware's SDL2; Aurora's own SDL3 has no driver that reaches the panel on these devices.
# SDL3_SHIM=FILE names a copy of that library, or PORTMASTER_MV_DIR a PortMaster-MV-New checkout
# that has commit $SHIM_COMMIT. The library's SHA-256 must match $SHIM_SHA256.
# Usage: [SDL3_SHIM=FILE | PORTMASTER_MV_DIR=DIR] tools/package-portmaster.sh BUILD_DIR OUTPUT_DIR
set -euo pipefail

SHIM_COMMIT=81edfadc97ef2620ca0dd7a8fe25cd1d2172be60
SHIM_PATH=ports/dusklight/dusklight/libs.aarch64/libSDL3.so.0
SHIM_SHA256=a4e016fcf82e2f3f4479f69c8c0ef8af559e3ad818e077014958e00fbbe8215d

if [ $# -ne 2 ]; then
    echo "usage: [SDL3_SHIM=FILE | PORTMASTER_MV_DIR=DIR] $0 BUILD_DIR OUTPUT_DIR" >&2
    exit 2
fi
root=$(cd "$(dirname "$0")/.." && pwd)
build=$(cd "$1" && pwd)
mkdir -p "$2"
out=$(cd "$2" && pwd)
port="$out/animalcrossing"
name=animalcrossing

[ -f "$build/bin/Nookery.stripped" ] || { echo "missing $build/bin/Nookery.stripped; run tools/build-docker.sh" >&2; exit 1; }
profile=none
if grep -q '^ACGC_PROFILE_GENERATE:BOOL=ON' "$build/CMakeCache.txt"; then
    [ "${PROFILE_TRAINING:-}" = 1 ] || { echo "$build is an instrumented build; set PROFILE_TRAINING=1 to package it for a training run" >&2; exit 1; }
    profile=instrumented
elif grep -q '^ACGC_PROFILE_USE:FILEPATH=.' "$build/CMakeCache.txt"; then
    profile=pgo
fi

stage=$(mktemp -d)
trap 'rm -rf "${stage:?}"' EXIT
shim="$stage/libSDL3.so.0"
if [ -n "${SDL3_SHIM:-}" ]; then
    cp "$SDL3_SHIM" "$shim"
elif [ -n "${PORTMASTER_MV_DIR:-}" ]; then
    git -C "$PORTMASTER_MV_DIR" show "$SHIM_COMMIT:$SHIM_PATH" > "$shim"
else
    echo "set SDL3_SHIM or PORTMASTER_MV_DIR (see the README)" >&2
    exit 1
fi
actual=$(shasum -a 256 "$shim" | cut -d' ' -f1)
[ "$actual" = "$SHIM_SHA256" ] || { echo "libSDL3.so.0 has SHA-256 $actual, expected $SHIM_SHA256" >&2; exit 1; }

rm -rf "${port:?}" "${out:?}/$name.zip"
cp -R "$root/packaging/ports/$name" "$port"
# PortMaster ships scripts without the executable bit; the launcher sets it at run time.
chmod 644 "$port/Animal Crossing.sh"
cp "$build/bin/Nookery.stripped" "$port/$name/$name.aarch64"
cp -R "$build/bin/res" "$port/$name/res"
mkdir "$port/$name/libs.aarch64" "$port/$name/gamefiles" "$port/$name/licenses"
cp "$shim" "$port/$name/libs.aarch64/libSDL3.so.0"
printf 'Copy your own Animal Crossing disc image (USA, GAFE01, revision 0) here: .iso, .gcm, .rvz or .ciso.\n' \
    > "$port/$name/gamefiles/README.txt"

nookery=$(git -C "$root/third_party/nookery" describe --tags --always)
starlet=$(git -C "$root/third_party/starlet" rev-parse --short=7 HEAD)
overlay=$(git -C "$root/third_party/sbc-port-overlay" rev-parse --short=7 HEAD)
version=$(git -C "$root" describe --tags --always --dirty)
case "$profile" in
    pgo) build_kind="PGO" ;;
    instrumented) build_kind="instrumented for PGO training" ;;
    *) build_kind="no PGO" ;;
esac
# The launcher prints this, so a log names the package even when the game never ran.
echo "$version (Nookery $nookery, Starlet $starlet, sbc-port-overlay $overlay, $build_kind)" > "$port/$name/VERSION"

licenses="$port/$name/licenses"
cp "$root/LICENSE" "$licenses/LICENSE.animalcrossing.txt"
cp "$root/third_party/nookery/LICENSE" "$licenses/LICENSE.nookery.txt"
cp "$root/third_party/nookery/extern/aurora/LICENSE" "$licenses/LICENSE.aurora.txt"
cp "$root/third_party/nookery/extern/borealis/LICENSE" "$licenses/LICENSE.borealis.txt"
cp "$root/third_party/starlet/LICENSE" "$licenses/LICENSE.starlet.txt"
cp "$root/third_party/sbc-port-overlay/LICENSE" "$licenses/LICENSE.sbc-port-overlay.txt"
cp "$root/third_party/sbc-port-overlay/vendor/spleen/LICENSE" "$licenses/LICENSE.spleen.txt"
deps="$build/deps"
cp "$deps/sdl-src/LICENSE.txt" "$licenses/LICENSE.SDL.txt"
cp "$build/bin/LICENSE.libcxx.txt" "$licenses/LICENSE.libcxx.txt"
cp "$deps/dawn-src/LICENSE" "$licenses/LICENSE.dawn.txt"
cp "$deps/dawn-src/third_party/abseil-cpp/LICENSE" "$licenses/LICENSE.abseil.txt"
cat "$deps/aurora_nod-src/LICENSE-MIT" "$deps/aurora_nod-src/LICENSE-APACHE" > "$licenses/LICENSE.nod.txt"
cp "$deps/fmt-src/LICENSE" "$licenses/LICENSE.fmt.txt"
cp "$deps/xxhash-src/LICENSE" "$licenses/LICENSE.xxhash.txt"
cp "$deps/zstd-src/LICENSE" "$licenses/LICENSE.zstd.txt"
cp "$deps/tracy-src/LICENSE" "$licenses/LICENSE.tracy.txt"
cp "$deps/imgui-src/LICENSE.txt" "$licenses/LICENSE.imgui.txt"
cp "$deps/rmlui-src/LICENSE.txt" "$licenses/LICENSE.rmlui.txt"
cp "$deps/nlohmann_json-src/LICENSE.MIT" "$licenses/LICENSE.nlohmann_json.txt"
cp "$deps/cxxopts-src/LICENSE" "$licenses/LICENSE.cxxopts.txt"
cp "$root/THIRD_PARTY_NOTICES.md" "$licenses/THIRD_PARTY_NOTICES.md"

# The catalogue images are device captures of the game, kept out of the repository.
for image in screenshot.jpg cover.jpg; do
    [ -f "$root/packaging/ports/$name/$image" ] || echo "note: no packaging/ports/$name/$image; the package has no catalogue image" >&2
done

# PortMaster's release zips keep the launcher at the root and move the catalogue
# files into the port folder, with the README renamed after the port.
zip_root="$stage/zip"
mkdir "$zip_root"
cp "$port/Animal Crossing.sh" "$zip_root/"
cp -R "$port/$name" "$zip_root/$name"
cp "$port/port.json" "$port/gameinfo.xml" "$zip_root/$name/"
for image in screenshot.jpg cover.jpg; do
    [ ! -f "$port/$image" ] || cp "$port/$image" "$zip_root/$name/"
done
cp "$port/README.md" "$zip_root/$name/$name.md"
(cd "$zip_root" && COPYFILE_DISABLE=1 zip -qrX9 "$out/$name.zip" "Animal Crossing.sh" "$name")
echo "$port"
echo "$out/$name.zip"
