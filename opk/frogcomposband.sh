#!/bin/sh
# FrogComposband+ RetroFW 2.3+ (RS-97 Plus) launcher — SDL 2.30.11 + Vivante GC200
HERE="$(dirname "$0")"
cd "$HERE" || exit 1

export LD_LIBRARY_PATH="$HERE/libs:${LD_LIBRARY_PATH}"
export ANGBAND_PATH="$HERE/lib"
export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-retrofw}"
export HOME="${HOME:-/home/retrofw}"

# Prefer external SD card (/media/RETROFW) for persistent saves/prefs;
# fall back cleanly if unavailable (e.g. headless test or custom mount).
if [ -d "/media/RETROFW" ] && [ -w "/media/RETROFW" ]; then
    SAVE_ROOT="/media/RETROFW/.frogcomposband"
    OLD_ROOT="${HOME}/.frogcomposband"
    if [ ! -d "$SAVE_ROOT" ] && [ -d "$OLD_ROOT" ]; then
        mkdir -p "$SAVE_ROOT" 2>/dev/null
        cp -a "$OLD_ROOT"/* "$SAVE_ROOT"/ 2>/dev/null || true
    fi
    if [ ! -d "$SAVE_ROOT" ] && [ -d "/media/data/local/home/.frogcomposband" ]; then
        mkdir -p "$SAVE_ROOT" 2>/dev/null
        cp -a /media/data/local/home/.frogcomposband/* "$SAVE_ROOT"/ 2>/dev/null || true
    fi
else
    SAVE_ROOT="${HOME}/.frogcomposband"
fi

mkdir -p "$SAVE_ROOT/save" "$SAVE_ROOT/user" "$SAVE_ROOT/apex" \
         "$SAVE_ROOT/bone" "$SAVE_ROOT/data" 2>/dev/null

LOG_FILE="$SAVE_ROOT/frogcomposband.log"
if ! touch "$LOG_FILE" 2>/dev/null; then
    LOG_FILE="/tmp/frogcomposband.log"
fi

exec ./frogcomposband.bin -msdl \
  -dsave="$SAVE_ROOT/save" \
  -duser="$SAVE_ROOT/user" \
  -dapex="$SAVE_ROOT/apex" \
  -dbone="$SAVE_ROOT/bone" \
  -ddata="$SAVE_ROOT/data" \
  "$@" 2>"$LOG_FILE"
