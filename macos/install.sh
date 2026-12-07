#!/bin/sh
set -eu

if [ "$(uname -s)" != Darwin ]; then
    printf '%s\n' 'Этот установщик предназначен для macOS. На Linux запусти ./install.sh из корня проекта.' >&2
    exit 1
fi

if ! xcode-select -p >/dev/null 2>&1; then
    printf '%s\n' 'Сначала установи Command Line Tools через xcode-select --install.' >&2
    exit 1
fi

HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
exec "$HERE/../install.sh" "$@"
