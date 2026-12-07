#!/bin/sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if [ ! -x "$HERE/eye" ] || [ "$HERE/eye.cpp" -nt "$HERE/eye" ]; then
    c++ -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Wpedantic "$HERE/eye.cpp" -o "$HERE/eye.build"
    mv "$HERE/eye.build" "$HERE/eye"
fi
exec "$HERE/eye" "$@"
