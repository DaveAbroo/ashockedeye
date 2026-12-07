# ashockedeye для macOS

Полноэкранный ASCII-глаз для Terminal.app. Анимация, управление и четыре режима фона такие же, как в версии для Arch Linux. Установщик собирает программу для архитектуры твоего Mac, Intel или Apple Silicon.

## Установка

Если на Mac ещё нет Command Line Tools, запусти `xcode-select --install` и дождись окончания установки. Затем скачай архив `ashockedeye-macos.tar.gz` из [релиза для macOS](https://github.com/DaveAbroo/ashockedeye/releases/tag/macos-v1.0.0), распакуй его и в распакованной папке запусти `./macos/install.sh`.

Из репозитория устанавливается той же командой:

```sh
git clone https://github.com/DaveAbroo/ashockedeye.git
cd ashockedeye
./macos/install.sh
```

Скрипт использует Apple Clang из Command Line Tools и устанавливает программу в `~/.local`. Если команда `ashockedeye` не найдена, добавь строку `export PATH="$HOME/.local/bin:$PATH"` в `~/.zshrc` и открой новый терминал. Разовый запуск по полному пути тоже доступен через `~/.local/bin/ashockedeye`.

## Запуск в Terminal.app

| Команда | Фон |
| --- | --- |
| `ashockedeye` | Фон текущего профиля |
| `ashockedeye -b` | Чёрный |
| `ashockedeye -w` | Белый |
| `ashockedeye -g` | Серый |

В обычном запуске Terminal.app сохраняет цвета профиля. Для светлого профиля флаг `-w` также подстраивает плотность символов под тёмный текст. В профиле Terminal.app используй тип терминала `xterm-256color`. Если приложение не сообщает о поддержке 24-битного цвета, используются цвета из палитры на 256 цветов.

Пробел ставит анимацию на паузу. Для выхода нажми **Q**, **Esc** или **Ctrl+C**. Можно ограничить частоту через `--fps 60` или `--fps 120`. Если из-за шрифта пропорции глаза отличаются, отрегулируй `--cell-aspect`.
