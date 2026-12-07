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
USER_SHELL=${SHELL:-/bin/zsh}
if [ "${PREFIX:-"$HOME/.local"}" != "$HOME/.local" ] || [ "${USER_SHELL##*/}" != zsh ]; then
    exec "$HERE/../install.sh" "$@"
fi

PATH="$PATH:$HOME/.local/bin" "$HERE/../install.sh" "$@"

# Register the command for new zsh sessions without duplicating the PATH entry.
ZSHRC="${ZDOTDIR:-$HOME}/.zshrc"
MARKER='# ashockedeye: user commands'
if ! grep -Fqx "$MARKER" "$ZSHRC" 2>/dev/null; then
    if ! cat >> "$ZSHRC" <<'EOF'

# ashockedeye: user commands
case ":$PATH:" in
    *":$HOME/.local/bin:"*) ;;
    *) export PATH="$HOME/.local/bin:$PATH" ;;
esac
EOF
    then
        printf 'Не удалось обновить %s. Добавь ~/.local/bin в PATH вручную.\n' "$ZSHRC" >&2
        exit 1
    fi
fi

case ":$PATH:" in
    *":$HOME/.local/bin:"*) ;;
    *) printf '%s\n' 'Открой новый терминал или выполни export PATH="$HOME/.local/bin:$PATH" в текущем окне.' ;;
esac
