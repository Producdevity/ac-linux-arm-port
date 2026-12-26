# Third-party notices

The PortMaster package ships every license named here in `animalcrossing/licenses/`.

## Nookery and ac-decomp

The `third_party/nookery` dependency is Nookery, https://github.com/flyngmt/Nookery, at the
revision recorded in `third_party/nookery.lock.json` and the submodule. The port's changes to it
are the patches in `patches/nookery`, applied to a generated copy at build time. Its license,
retained in `third_party/nookery/LICENSE` and shipped as `licenses/LICENSE.nookery.txt`, covers
three parts:

- the decompilation from https://github.com/ACreTeam/ac-decomp, dedicated under CC0 1.0
  Universal;
- the PC port layer (`pc/` and the `TARGET_PC` additions to decompilation files), MIT License,
  Copyright (c) 2026 FlyingMeta;
- FixNES (`pc/lib/fixnes`), MIT License, Copyright (c) 2017 FIX94.

Game data comes from the player's disc and is not covered by these licenses.

## Aurora and borealis

Nookery's `extern/aurora` (https://github.com/encounter/aurora, Copyright (c) 2022 Luke Street)
and `extern/borealis` (Copyright (c) 2026 Luke Street) are licensed under the MIT License and
shipped as `licenses/LICENSE.aurora.txt` and `licenses/LICENSE.borealis.txt`. The Aurora patches
listed in `patches/aurora/series` come from Starlet's `integrations/aurora`.

## Starlet

The game draws through Starlet, the GameCube and Wii compatibility layer in `third_party/starlet`,
licensed under the GNU General Public License, version 3, and shipped as
`licenses/LICENSE.starlet.txt`. Starlet links the Zstandard decompressor from its
`third_party/zstd` submodule.

## sbc-port-overlay

The settings menu and performance overlay is https://github.com/Producdevity/sbc-port-overlay in
`third_party/sbc-port-overlay`, MIT License, Copyright (c) 2026 Producdevity, shipped as
`licenses/LICENSE.sbc-port-overlay.txt`. It includes the Spleen font
(https://github.com/fcambus/spleen), BSD 2-Clause License, shipped as `licenses/LICENSE.spleen.txt`.

## SDL3

The package ships `libs.aarch64/libSDL3.so.0` from PortMaster-MV-New
(https://github.com/PortsMaster-MV/PortMaster-MV-New), commit
`81edfadc97ef2620ca0dd7a8fe25cd1d2172be60`, file
`ports/dusklight/dusklight/libs.aarch64/libSDL3.so.0`. It is an SDL3 build whose `sdl2` drivers
pass video, audio and input to the firmware's SDL2. SDL is licensed under the zlib License,
shipped as `licenses/LICENSE.SDL.txt`.

## Fonts

`res/fonts` contains Open Sans, SIL Open Font License 1.1, shipped as `licenses/LICENSE.OpenSans.txt`,
and Material Symbols, Apache-2.0, shipped as `licenses/LICENSE.MaterialSymbols.txt`. Nookery's menus
use them.

## Statically linked libraries

The build fetches these at pinned versions and links them into the game binary:

| Library | License | Package file |
|--|--|--|
| LLVM libc++ and libc++abi | Apache-2.0 WITH LLVM-exception | `LICENSE.libcxx.txt` |
| Dawn, with Abseil | BSD 3-Clause; Abseil Apache-2.0 | `LICENSE.dawn.txt`, `LICENSE.abseil.txt` |
| nod | MIT or Apache-2.0 | `LICENSE.nod.txt` |
| {fmt} | MIT | `LICENSE.fmt.txt` |
| xxHash | BSD 2-Clause | `LICENSE.xxhash.txt` |
| Zstandard | BSD 3-Clause | `LICENSE.zstd.txt` |
| SQLite | Public domain | none |
| Tracy | BSD 3-Clause | `LICENSE.tracy.txt` |
| Dear ImGui | MIT | `LICENSE.imgui.txt` |
| RmlUi | MIT | `LICENSE.rmlui.txt` |
| JSON for Modern C++ | MIT | `LICENSE.nlohmann_json.txt` |
| cxxopts | MIT | `LICENSE.cxxopts.txt` |

## System libraries

SDL2, OpenGL ES, FreeType, libpng, zlib and the C runtime come from the device and are not
shipped.
