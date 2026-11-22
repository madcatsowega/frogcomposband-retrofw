#!/bin/sh
# FrogComposband RetroFW launcher
HERE="$(dirname "$0")"
cd "$HERE" || exit 1

export LD_LIBRARY_PATH="$HERE/libs:${LD_LIBRARY_PATH}"
export ANGBAND_PATH="$HERE/lib"
export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-fbcon}"
export SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-dsp}"
export HOME="${HOME:-/media/data/local/home}"

SAVE_ROOT="${HOME}/.frogcomposband"
mkdir -p "$SAVE_ROOT/save" "$SAVE_ROOT/user" "$SAVE_ROOT/apex" \
         "$SAVE_ROOT/bone" "$SAVE_ROOT/data" 2>/dev/null

exec ./frogcomposband.bin -msdl \
  -dsave="$SAVE_ROOT/save" \
  -duser="$SAVE_ROOT/user" \
  -dapex="$SAVE_ROOT/apex" \
  -dbone="$SAVE_ROOT/bone" \
  -ddata="$SAVE_ROOT/data" \
  "$@"
