## Notes

Thanks to FlyingMeta for [Nookery](https://github.com/flyngmt/Nookery), the PC port this one is built
on (MIT, with FixNES, MIT), and to everyone who worked on the
[ac-decomp](https://github.com/ACreTeam/ac-decomp) decompilation (CC0) and
[Aurora](https://github.com/encounter/aurora), the GameCube SDK layer (MIT). Hold L for instant text is
based on the turbo text of Dia's [ACGC-PC-Port](https://github.com/Dia2809/ACGC-PC-Port). The package
also contains [Starlet](https://github.com/Producdevity/starlet) (GPL-3.0), which draws the game,
[sbc-port-overlay](https://github.com/Producdevity/sbc-port-overlay) (MIT) and SDL (zlib).

This is an unofficial fan project, not affiliated with Nintendo. Report problems as a
[GitHub issue](https://github.com/Producdevity/ac-linux-arm-port/issues) and attach
`animalcrossing/log.txt` from the run where it happened.

The port needs OpenGL ES 3.1 and glibc 2.31 or newer. Nookery's launcher menu and settings window are
not available.

## Installation

1. Dump your own Animal Crossing disc (USA, `GAFE01`, revision 0) and keep it as `.iso`, `.gcm`, `.rvz`
   or `.ciso`.
2. Copy it into `animalcrossing/gamefiles`. The `animalcrossing` folder is in your ports folder, next
   to the `Animal Crossing.sh` launcher. On muOS it is `ports/animalcrossing` at the top of the card
   that PortMaster installed to (the second card if there are two), and the launcher is in
   `ROMS/Ports`. Any filename works; the launcher uses the first image it finds.
3. Launch Animal Crossing.

The game builds its shaders again after an update, so the first minutes can stutter.

## Saves

Saves and settings are in `animalcrossing/runtime`. Back up that folder to keep your town.

## Controls

Buttons follow the Nintendo layout: A is the right face button, B the bottom, X the top and Y the left.

| Button | GameCube control |
|--|--|
| A, B, X, Y | A, B, X, Y |
| L1, L2 | L |
| R2 | R |
| R1 | Z |
| D-Pad | D-Pad |
| Left stick | Control stick |
| Right stick | C stick |
| Start | Start |
| Menu (Guide) | Settings menu and performance overlay |
| Start + Select | Quit |

## Options

The settings menu has a Game page, saved in `animalcrossing/conf/overlay.ini`:

- **Frame rate**: Auto, 60 or 30. Auto draws 30 frames per second when 60 doesn't fit. The game runs at
  full speed in every mode.
- **Always fast text**: show all dialogue at fast speed.
- **Hold L for instant text**: holding L shows the rest of the page at once.
- **Solo Nookington's**: Nookington's can open without a visitor from another town.
- **No Resetti**: Mr. Resetti stays away after you quit without saving.

## Second screen

On a handheld with two screens, the second screen shows the town map, date and Bells. Touch the map to
select an acre. **Town map** on the Game page turns it off.

## Compile

Source and build instructions:
[ac-linux-arm-port](https://github.com/Producdevity/ac-linux-arm-port) (GPL-3.0).
