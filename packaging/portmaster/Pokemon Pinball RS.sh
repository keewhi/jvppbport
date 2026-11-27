#!/bin/bash
# PortMaster launcher for JVPPBPort (Pokémon Pinball: Ruby & Sapphire).
# Put this file in your ports folder with the jvppbport folder next to it,
# and your own US ROM (any name ending in .gba) in the jvppbport folder.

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

source $controlfolder/control.txt
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

GAMEDIR="/$directory/ports/jvppbport"
CONFDIR="$GAMEDIR/conf"
mkdir -p "$CONFDIR"
cd "$GAMEDIR"
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1

# Save, settings and the data taken from the ROM live in conf/.
export JVPPBPORT_DATA_DIR="$CONFDIR"
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"

# The first time: take the game data from the ROM in this folder.
if [ ! -f "$CONFDIR/gamedata.bin" ]; then
  ROM="$(ls "$GAMEDIR"/*.gba "$GAMEDIR"/*.GBA 2>/dev/null | head -n 1)"
  if [ -z "$ROM" ]; then
    echo "No ROM found. Copy your own US Pokemon Pinball: Ruby & Sapphire ROM (.gba) into $GAMEDIR and start again."
    pm_finish
    exit 1
  fi
  export JVPPBPORT_ROM="$ROM"
  echo "Taking game data from $ROM (once; the ROM can be deleted afterwards)"
fi

# Select + Start quits (PortMaster's hotkey); the game itself reads the controller.
$GPTOKEYB "jvppbport" &
pm_platform_helper "$GAMEDIR/jvppbport"
./jvppbport

pm_finish
