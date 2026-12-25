# Animal Crossing

A native port of Animal Crossing for the GameCube, built from
[Nookery](https://github.com/flyngmt/Nookery), the PC port of the
[ac-decomp](https://github.com/ACreTeam/ac-decomp) decompilation. The game draws through
[Starlet](https://github.com/Producdevity/starlet) with OpenGL ES 3.1. This project is not affiliated
with Nintendo.

No game data is included. You need your own copy of Animal Crossing.

## Installation

1. Dump your own Animal Crossing disc (USA, game ID `GAFE01`, revision 0) and keep it as `.iso`,
   `.gcm`, `.rvz` or `.ciso`.
2. Install the port, then copy the disc image into `animalcrossing/gamefiles/`. The
   `animalcrossing` folder sits in your ports folder, next to the `Animal Crossing.sh` launcher. On
   muOS it is `ports/animalcrossing` at the top of the card, while the launcher is in `ROMS/Ports`,
   and with two cards PortMaster uses the second one. Any filename works; the launcher uses the
   first image it finds.
3. Launch Animal Crossing from the Ports list.

## Saves and settings

Saves, settings and the shader cache are in `animalcrossing/runtime/`. Back up that folder to keep
your town. The first run of a new build compiles shaders again, so the first minutes can stutter.

## Overlay

Press Menu (Guide) to open the overlay: frame rate, CPU and GPU load and memory, and a Game page
with the frame rate (Auto, 60 or 30), always-fast text, Hold L for instant text, Solo Nookington's
(it can open without a visitor from another town) and No Resetti. Its settings are saved in
`animalcrossing/conf/overlay.ini`.

## Controls

Buttons follow the Nintendo layout: A is the right face button, B the bottom, X the top and Y the
left.

| Button | GameCube control |
|--|--|
| A, B, X, Y | A, B, X, Y (Nintendo layout) |
| L1 / L2 | L |
| R2 | R |
| R1 | Z |
| Left stick | Control stick |
| Right stick | C stick |
| D-pad | D-pad |
| Start | Start |
| Menu | Overlay menu |
| Select + Start | Exit |

## Troubleshooting

`animalcrossing/log.txt` describes the last launch, including the reason when the game stops.
Include it when you report a problem.

## Notes

- Requires OpenGL ES 3.1 and glibc 2.31 or newer.
- Nookery's launcher menu and settings window are not available under Starlet.

## Thanks

- [Nookery](https://github.com/flyngmt/Nookery): the PC port (MIT) by FlyingMeta, with FixNES (MIT).
- [ac-decomp](https://github.com/ACreTeam/ac-decomp): the decompilation (CC0).
- [Aurora](https://github.com/encounter/aurora): the GameCube SDK layer (MIT).
- Dia's [ACGC-PC-Port](https://github.com/Dia2809/ACGC-PC-Port): Hold L for instant text is based
  on its turbo text.
- Starlet (GPL-3.0), sbc-port-overlay (MIT) and SDL (zlib).
