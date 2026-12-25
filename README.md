# Animal Crossing Linux ARM

A native Linux AArch64 port of Animal Crossing for the GameCube, for handhelds that run
[PortMaster](https://portmaster.games). The game is built from
[Nookery](https://github.com/flyngmt/Nookery), the PC port of the
[ac-decomp](https://github.com/ACreTeam/ac-decomp) decompilation, and draws with
[Starlet](https://github.com/Producdevity/starlet), a GameCube and Wii compatibility layer, through
OpenGL ES 3.1. This project is not affiliated with Nintendo.

<p align="center"><img src="docs/screenshot.jpg" alt="Animal Crossing running on a handheld" width="480"></p>

No game data is distributed. You need your own copy of Animal Crossing (USA, game ID GAFE01,
revision 0) as an ISO, GCM, RVZ or CISO image. The PortMaster package and its player notes are in
[packaging/ports/animalcrossing](packaging/ports/animalcrossing/README.md).

## Features

On top of Nookery, the port adds:

- Rendering through Starlet, because Nookery's WebGPU renderer doesn't run on these handhelds.
- The [sbc-port-overlay](https://github.com/Producdevity/sbc-port-overlay) menu (Menu button) with
  performance readouts and a Game page: frame rate Auto, 60 or 30 (the game logic always runs at
  60 Hz; Auto draws 30 frames per second when 60 does not fit), always-fast text and Hold L for
  instant text.
- Hold L for instant text, based on the turbo text of Dia's
  [ACGC-PC-Port](https://github.com/Dia2809/ACGC-PC-Port).
- Handheld controller defaults: face buttons by their Nintendo labels, and L on both the left
  shoulder and the left trigger.
- On dual-screen devices, the town map, date and Bells on the second screen, with touch to select
  an acre. On single-screen devices this stays off.

## Source layout

- `third_party/nookery`: Nookery, pinned and never edited (`third_party/nookery.lock.json` records
  it and its Aurora and borealis submodules).
- `third_party/starlet`, `third_party/sbc-port-overlay`: Starlet and the overlay, pinned.
- `patches/aurora/series`: the Aurora patches. `starlet/<file>` entries are Starlet's
  `integrations/aurora/<file>`.
- `patches/nookery`: the port's changes to Nookery's files, applied in the order of `series`.
- `src`: the port's own sources, compiled into the game through `src/port.cmake`.
- `tools/prepare_nookery.py`: exports the pinned tree to the build directory and applies both
  series; CMake runs it on every configure.
- `docker/Dockerfile`, `tools/build-docker.sh`: the build environment and the build.
- `packaging/ports/animalcrossing`, `tools/package-portmaster.sh`: the PortMaster package.

## Build

Requirements: Docker on an AArch64 host (an Apple silicon Mac works), Git and Python 3.9+. Clone
with the submodules:

```sh
git clone --recurse-submodules <repository URL>
```

The package bundles the SDL3 library of PortMaster-MV-New's Dusklight port (see
[Third-party notices](THIRD_PARTY_NOTICES.md)). Point the packager at a
[PortMaster-MV-New](https://github.com/PortsMaster-MV/PortMaster-MV-New) checkout, or at a copy of
`ports/dusklight/dusklight/libs.aarch64/libSDL3.so.0` from commit `81edfadc`:

```sh
PORTMASTER_MV_DIR=DIR tools/build-docker.sh
# or
SDL3_SHIM=FILE tools/build-docker.sh
```

The first run builds the `ac-linux-arm-build:bullseye-libcxx` image from `docker/Dockerfile`
(Debian 11, glibc 2.31, LLVM 19 with libc++), then configures and builds in `build/aarch64` and
writes the package to `dist/animalcrossing` and `dist/animalcrossing.zip`. The first build fetches
and compiles SDL3, Dawn and the other dependencies, which takes a while. `JOBS` sets the parallel
jobs (default 5; Docker Desktop with 8 GB of memory swaps with more). `--no-package` stops after the
build.

`-DNOOKERY_SOURCE_DIR=DIR` builds against a Nookery working tree instead of the prepared one.

### Profile-guided optimization

Release builds use a profile from a training run on a device. The profile flags apply to the game,
Aurora, borealis, Starlet and the overlay, not to the fetched dependencies, so all modes share
`build/aarch64` and switching rebuilds only the game side. Build and package the instrumented game:

```sh
PROFILE_TRAINING=1 DIST_DIR=dist/pgo-gen tools/build-docker.sh --pgo-generate
```

Install that package, launch it with `ACGC_PROFILE_SECONDS=N` and `LLVM_PROFILE_FILE=FILE.profraw`
in the launcher's environment, and play; after N seconds the game writes the profile and exits.
Merge the `.profraw` files in the build image with
`/usr/lib/llvm-19/bin/llvm-profdata merge -o FILE.profdata ...`, then build the release:

```sh
tools/build-docker.sh --pgo-use FILE.profdata
```

The build warns about each file with functions that changed since the profile (`profile data may be out
of date`); those functions are compiled without it. The profile stays out of the repository. The
package's `VERSION` says whether a build used one.

## Package

The packager ships `packaging/ports/animalcrossing/animalcrossing/programs.list`, the Starlet
program list recorded on devices: the launcher seeds it into the shader cache so those shaders build
before they are first drawn. `screenshot.jpg` and `cover.jpg` (640x480) in
`packaging/ports/animalcrossing` are device captures and stay out of the repository; the package
includes them when present.

## Updating Nookery

```sh
tools/update-nookery.sh            # pin origin/master and reapply patches/nookery
tools/update-nookery.sh --export   # write the refreshed patches back
```

The first command fetches, pins the new revision in the submodule and the lock file, and replays the
series in `build/nookery-refresh`, one commit per patch. When a patch conflicts, resolve it there,
commit it and run `tools/update-nookery.sh --continue`. When the new pin moves Aurora, Starlet's
`integrations/aurora` patch has to support that Aurora revision first. Build, test on a device and
commit the pin together with the patches.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).

## Licenses

This project is licensed under the GNU General Public License v3.0; see [LICENSE](LICENSE). The
decompilation is CC0-1.0, Nookery's port layer and FixNES are MIT, Aurora, borealis and
sbc-port-overlay are MIT, Starlet is GPL-3.0 and SDL is zlib; see
[third-party notices](THIRD_PARTY_NOTICES.md).
