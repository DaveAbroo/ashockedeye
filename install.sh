#!/bin/sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
PREFIX=${PREFIX:-"$HOME/.local"}
case "$PREFIX" in
    /*) ;;
    *) printf '%s\n' 'PREFIX должен быть абсолютным путём.' >&2; exit 1 ;;
esac
DEST="$PREFIX/share/ashockedeye"
BUILD=$(mktemp -d "${TMPDIR:-/tmp}/ashockedeye.XXXXXX")
trap 'rm -rf "$BUILD"' EXIT HUP INT TERM
"${CXX:-c++}" -std=c++17 -O3 -DNDEBUG -Wall -Wextra -Wpedantic "$HERE/eye.cpp" -o "$BUILD/eye"
mkdir -p "$DEST/assets" "$PREFIX/bin"
install -m 644 "$HERE/assets/eye.pgm" "$DEST/assets/eye.pgm"
install -m 755 "$BUILD/eye" "$DEST/eye.new"
mv -f "$DEST/eye.new" "$DEST/eye"
ln -sf "$DEST/eye" "$PREFIX/bin/ashockedeye"
printf 'Установлено: %s/bin/ashockedeye\n' "$PREFIX"
case ":$PATH:" in
    *":$PREFIX/bin:"*) ;;
    *) printf 'Добавь %s/bin в PATH или запускай программу по полному пути.\n' "$PREFIX" ;;
esac
