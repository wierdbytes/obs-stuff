#!/bin/bash
# Build, test and install the plugin for the current user.
# Arguments go to the cmake configure step.
set -euo pipefail
cd "$(dirname "$0")"

cmake -B build "$@"
cmake --build build --parallel
ctest --test-dir build --output-on-failure
cmake --install build --prefix "${XDG_CONFIG_HOME:-$HOME/.config}/obs-studio/plugins"
