#!/bin/sh
# Tests the UI and the OctoPrint link on a PC, both at the same time.
# With a folder name it also writes a picture of every screen.
# Needs one "pio run" before, for the PNG decoder of LovyanGFX.
set -e
cd "$(dirname "$0")/../.."
lgfx=.pio/libdeps/tdisplay/LovyanGFX/src
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
[ -n "$1" ] && mkdir -p "$1"
opt="-Wall -Wextra -fsanitize=address,undefined"
ui="src/canvas.cpp src/assets.cpp src/octoprint.cpp src/hub.cpp"
(g++ -std=c++11 $opt -o "$dir/ui" test/host/test_ui.cpp $ui src/fake_octo.cpp && "$dir/ui" $1) & a=$!
(
  for f in lgfx_pngle lgfx_miniz; do gcc -O1 -w -c -o "$dir/$f.o" "$lgfx/lgfx/utility/$f.c"; done
  g++ -std=c++11 $opt -isystem "$lgfx" -o "$dir/client" test/host/test_client.cpp $ui \
    src/octo_client.cpp src/octo_tracker.cpp src/json_scan.cpp src/file_store.cpp src/thumb.cpp "$dir"/*.o -pthread && "$dir/client" "$dir"
) & b=$!
bad=0
wait $a || bad=1
wait $b || bad=1
exit $bad
