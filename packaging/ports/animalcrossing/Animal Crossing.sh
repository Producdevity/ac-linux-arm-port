#!/bin/bash

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}

if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi

source "$controlfolder/control.txt"
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/animalcrossing"
cd "$GAMEDIR" || exit 1
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1
# Testers send log.txt; this names the package and device even when the game never starts.
echo "Package $(cat VERSION), $DEVICE_NAME ($DEVICE_CPU, ${DEVICE_RAM} GB), $CFW_NAME $CFW_VERSION, kernel $(uname -r)"

mkdir -p gamefiles
shopt -s nullglob nocaseglob
discs=(gamefiles/*.iso gamefiles/*.gcm gamefiles/*.rvz gamefiles/*.ciso)
shopt -u nocaseglob
if [ ${#discs[@]} -eq 0 ]; then
  pm_message "No Animal Crossing disc image found in animalcrossing/gamefiles."
  sleep 5
  pm_finish
  exit 1
fi
echo "Disc: ${discs[0]}"

# Settings, saves and the shader cache stay inside the port folder.
export XDG_DATA_HOME="$GAMEDIR/runtime"
cache="$XDG_DATA_HOME/Nookery/starlet"
mkdir -p "$cache" conf
# A new binary may build different shaders: drop the compiled ones, keep the program list.
if [ -f "$XDG_DATA_HOME/.binary-stamp" ] && [ "animalcrossing.${DEVICE_ARCH}" -nt "$XDG_DATA_HOME/.binary-stamp" ]; then
  echo "New build: clearing the shader cache."
  find "$cache" -mindepth 1 -maxdepth 1 ! -name programs.list -exec rm -rf {} +
fi
touch "$XDG_DATA_HOME/.binary-stamp"
# The packaged list names the shaders to build before they are first drawn; the game adds to it.
[ -f "$cache/programs.list" ] || cp programs.list "$cache/programs.list"
# The overlay menu opens with Menu (Guide); its settings are saved in conf/overlay.ini.
[ -f conf/overlay.ini ] || cp overlay.default.ini conf/overlay.ini

# AmberELEC's GO-Super Gamepad mapping (R36S) puts Guide on the right stick button and leaves FN
# unmapped, so the overlay menu cannot open from FN. PortMaster's own entry for the pad maps both;
# SDL keeps the last mapping given for a controller.
if [ "$CFW_NAME" = AmberELEC ] && grep ',GO-Super Gamepad,' <<< "$sdl_controllerconfig" | grep -qv 'rightstick:'; then
  pm_pad=$(grep -m1 ',GO-Super Gamepad,' "$controlfolder/gamecontrollerdb.txt")
  [ -n "$pm_pad" ] && sdl_controllerconfig="$sdl_controllerconfig"$'\n'"$pm_pad"
fi
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
# The game maps face buttons by their Nintendo labels. muOS' retro layout already reports the
# button labelled A as SDL "a", so keep SDL positions there.
muos_map=/opt/muos/device/config/input/sdlmap
if [ -z "${NOOKERY_FACE_BUTTONS:-}" ] && [ -r "$muos_map/modern/a" ] && [ -r "$muos_map/retro/a" ]; then
  muos_retro_a=$(cat "$muos_map/retro/a")
  if [ "$muos_retro_a" != "$(cat "$muos_map/modern/a")" ] && [[ "$sdl_controllerconfig" == *"a:b${muos_retro_a},"* ]]; then
    export NOOKERY_FACE_BUTTONS=positional
  fi
fi

export LD_LIBRARY_PATH="$GAMEDIR/libs.${DEVICE_ARCH}:$LD_LIBRARY_PATH"
# The bundled SDL3 passes video, audio and input to the firmware's SDL2 through its "sdl2" driver.
export SDL_VIDEODRIVER=sdl2
[ "$CFW_NAME" = ROCKNIX ] && export SDL3SHIM_SDL2_VIDEODRIVER=wayland
export AURORA_RENDERER=starlet
export STARLET_OVERLAY_NAME="Animal Crossing"
export STARLET_OVERLAY_AUTHOR="Producdevity"

$ESUDO chmod +x "$GAMEDIR/animalcrossing.${DEVICE_ARCH}"
$GPTOKEYB "animalcrossing.${DEVICE_ARCH}" &
pm_platform_helper "$GAMEDIR/animalcrossing.${DEVICE_ARCH}"
# Starlet draws without RmlUi, so the disc goes on the command line instead of the launcher menu.
./animalcrossing.${DEVICE_ARCH} --disc "${discs[0]}"

pm_finish
