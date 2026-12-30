#!/bin/sh
# Tests the UI on a PC. With a folder name it also writes a picture of every screen.
set -e
cd "$(dirname "$0")/../.."
bin=$(mktemp)
trap 'rm -f "$bin"' EXIT
g++ -std=c++11 -Wall -Wextra -fsanitize=address,undefined -o "$bin" test/host/test_ui.cpp \
  src/canvas.cpp src/assets.cpp src/octoprint.cpp src/hub.cpp src/fake_octo.cpp
[ -n "$1" ] && mkdir -p "$1"
"$bin" $1
