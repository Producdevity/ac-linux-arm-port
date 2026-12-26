# Animal Crossing Linux ARM

Animal Crossing (GameCube) running natively on Linux ARM handhelds through
[PortMaster](https://portmaster.games). The game code is
[Nookery](https://github.com/flyngmt/Nookery), the PC port of the
[ac-decomp](https://github.com/ACreTeam/ac-decomp) decompilation. Nookery's WebGPU renderer doesn't run
on these handhelds, so [Starlet](https://github.com/Producdevity/starlet) draws the game with OpenGL ES
3.1.

<p align="center"><img src="docs/screenshot.jpg" alt="Animal Crossing running on a handheld" width="480"></p>

You need your own copy of the game: USA (`GAFE01`, revision 0) as an ISO, GCM, RVZ or CISO image.
Install steps and controls are in the
[package README](packaging/ports/animalcrossing/README.md).

This is an unofficial fan project, not affiliated with Nintendo.

## Features

The port adds to Nookery:

- A [settings menu and performance overlay](https://github.com/Producdevity/sbc-port-overlay) with a
  Game page for the frame rate, always-fast text, Hold L for instant text, Solo Nookington's and No
  Resetti.
- Hold L for instant text, based on the turbo text of Dia's
  [ACGC-PC-Port](https://github.com/Dia2809/ACGC-PC-Port).
- Handheld controls: face buttons by their Nintendo labels, and L on both L1 and L2.
- On devices with two screens, the town map, date and Bells on the second screen.

## Layout

- `third_party/nookery`: Nookery, pinned and never edited. `third_party/nookery.lock.json` records its
  revision and those of its Aurora and borealis submodules.
- `third_party/starlet`, `third_party/sbc-port-overlay`: Starlet and the overlay, pinned.
- `patches/aurora/series`: the Aurora patches. `starlet/<file>` entries are Starlet's
  `integrations/aurora/<file>`.
- `patches/nookery`: the port's changes to Nookery's files, applied in the order of `series`.
- `src`: the port's own sources, compiled into the game through `src/port.cmake`.
- `tools/prepare_nookery.py`: exports the pinned tree to the build directory and applies both
  series. CMake runs it on every configure.
- `docker/Dockerfile`, `tools/build-docker.sh`: the build environment and the build.
- `packaging/ports/animalcrossing`: the PortMaster launcher and package files.
- `tools/package-portmaster.sh`: builds the PortMaster zip.

## Build

You need Docker on an AArch64 host (an Apple silicon Mac works), Git and Python 3.9+. Clone with the
submodules:

```sh
git clone --recurse-submodules https://github.com/Producdevity/ac-linux-arm-port.git
```

The package includes the SDL3 library of PortMaster-MV-New's Dusklight port (see the
[third-party notices](THIRD_PARTY_NOTICES.md)). Give the build a
[PortMaster-MV-New](https://github.com/PortsMaster-MV/PortMaster-MV-New) checkout, or a copy of
`ports/dusklight/dusklight/libs.aarch64/libSDL3.so.0` from commit `81edfadc`:

```sh
PORTMASTER_MV_DIR=DIR tools/build-docker.sh
# or
SDL3_SHIM=FILE tools/build-docker.sh
```

The first run builds the image `ac-linux-arm-build:bullseye-libcxx` from `docker/Dockerfile` (Debian
11, glibc 2.31, LLVM 19 with libc++), then fetches and compiles SDL3, Dawn and the other dependencies.
The build is in `build/aarch64` and the package in `dist/animalcrossing` and `dist/animalcrossing.zip`.

| Option | Effect |
|--|--|
| `JOBS=N` | Parallel jobs. The default is 5; more makes Docker Desktop swap with 8 GB of memory |
| `--no-package` | Stops after the build |
| `-DNOOKERY_SOURCE_DIR=DIR` (CMake) | Builds a Nookery working tree instead of the prepared one |

### Profile-guided optimization

Release builds use a profile from a run on a device. It covers the game, Aurora, borealis, Starlet and
the overlay. The fetched dependencies are built without it, so switching between normal and profile
builds in `build/aarch64` doesn't rebuild them.

1. Build and package the instrumented game:

   ```sh
   PROFILE_TRAINING=1 DIST_DIR=dist/pgo-gen tools/build-docker.sh --pgo-generate
   ```

2. Install that package. Set `ACGC_PROFILE_SECONDS=N` and `LLVM_PROFILE_FILE=FILE.profraw` in the
   launcher and play. After N seconds the game writes the profile and exits.
3. Merge the `.profraw` files in the build image with
   `/usr/lib/llvm-19/bin/llvm-profdata merge -o FILE.profdata ...`.
4. Build the release:

   ```sh
   tools/build-docker.sh --pgo-use FILE.profdata
   ```

The build warns about each file with functions that changed since the profile (`profile data may be out
of date`). Those functions are compiled without it. Don't commit the profile. The package's `VERSION`
says whether a build used one.

### Shader list

The package ships `packaging/ports/animalcrossing/animalcrossing/programs.list`, the shaders recorded on
devices. The launcher copies it into the shader cache, so the game builds those shaders before it first
draws them.

## Package

`tools/build-docker.sh` packages the build. To package an existing one:

```sh
tools/package-portmaster.sh build/aarch64 dist
```

It takes `SDL3_SHIM` or `PORTMASTER_MV_DIR` like the build. The package's `screenshot.jpg` and
`cover.jpg` (640x480) are not in the repository. Put them in `packaging/ports/animalcrossing` to include
them.

## Updating Nookery

```sh
tools/update-nookery.sh            # pin origin/master and reapply patches/nookery
tools/update-nookery.sh --export   # write the refreshed patches back
```

The first command pins the new revision in the submodule and the lock file, and replays the series in
`build/nookery-refresh`, one commit per patch. When a patch conflicts, resolve it there, commit it and
run `tools/update-nookery.sh --continue`.

When the new pin moves Aurora, Starlet's `integrations/aurora` patch has to support that Aurora revision
first. Build, test on a device and commit the pin together with the patches.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

GPL-3.0, see [LICENSE](LICENSE). The decompilation is CC0-1.0. Nookery's port layer, FixNES, Aurora,
borealis and sbc-port-overlay are MIT, Starlet is GPL-3.0 and SDL is zlib. Details are in
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
