#!/bin/bash
# Build the plugin and install it for the current user.
set -euo pipefail
cd "$(dirname "$0")"

mkdir -p build
read -ra cflags < <(pkg-config --cflags libobs libavcodec libavutil)
read -ra libs < <(pkg-config --libs libobs libavcodec libavutil)
gcc -O2 -Wall -fPIC -shared "${cflags[@]}" obs-v4l2m2m.c -o build/obs-v4l2m2m.so "${libs[@]}"

# install replaces the file instead of writing into it, so a running OBS keeps
# the old version until it is restarted.
install -Dm755 build/obs-v4l2m2m.so \
  "${XDG_CONFIG_HOME:-$HOME/.config}/obs-studio/plugins/obs-v4l2m2m/bin/64bit/obs-v4l2m2m.so"
