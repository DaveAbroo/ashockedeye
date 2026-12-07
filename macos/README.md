# ashockedeye для macOS

[English](README.en.md)

Полноэкранный ASCII-глаз для Terminal.app. Анимация, управление и четыре режима фона такие же, как в версии для Arch Linux. Установщик собирает программу для архитектуры твоего Mac, Intel или Apple Silicon.

## Запись из Terminal.app

Анимация с чёрным фоном (`ashockedeye -b`) в штатном Terminal.app на виртуальной машине с macOS 15.

[![Анимация ashockedeye в Terminal.app на macOS](../docs/demos/macos-terminal.gif)](../docs/demos/macos-terminal.gif)

## Установка

Если на Mac ещё нет Command Line Tools, запусти `xcode-select --install` и дождись окончания установки. Затем скачай архив `ashockedeye-macos.tar.gz` из [релиза для macOS](https://github.com/DaveAbroo/ashockedeye/releases/tag/macos-v1.0.1), распакуй его и выполни в распакованной папке:

```sh
./macos/install.sh && export PATH="$HOME/.local/bin:$PATH"
ashockedeye
```

Для установки из репозитория сначала скачай исходники, затем выполни те же команды:

```sh
git clone https://github.com/DaveAbroo/ashockedeye.git
cd ashockedeye
```

Скрипт собирает программу через Apple Clang и устанавливает её в `~/.local` без `sudo`. При обычной установке для zsh скрипт один раз добавляет `~/.local/bin` в настройки оболочки, чтобы `ashockedeye` работала в новых окнах. Команда `export` выше добавляет её и в текущее окно. Если ты используешь другую оболочку или свой `PREFIX`, добавь каталог `bin` выбранного места установки в `PATH` этой оболочки.

## Запуск в Terminal.app

| Команда | Фон |
| --- | --- |
| `ashockedeye` | Фон текущего профиля |
| `ashockedeye -b` | Чёрный |
| `ashockedeye -w` | Белый |
| `ashockedeye -g` | Серый |

Команда сразу запускает анимацию во весь текущий терминал. Для прозрачного фона открой **Terminal → Настройки → Профили → Текст → Фон**, нажми на цвет фона и уменьши непрозрачность. Запускай `ashockedeye` без флагов, чтобы сохранить этот фон. `ashockedeye -b` выбирает чёрный фон. [Настройки Terminal.app в справке Apple](https://support.apple.com/en-ng/guide/terminal/trmltxt/mac).

Для светлого профиля флаг `-w` подстраивает плотность символов под тёмный текст. В профиле Terminal.app используй тип терминала `xterm-256color`. Если терминал не сообщает о поддержке 24-битного цвета, программа использует палитру на 256 цветов.

Пробел ставит анимацию на паузу. Для выхода нажми **Q**, **Esc** или **Ctrl+C**. Можно ограничить частоту через `--fps 60` или `--fps 120`. Если из-за шрифта пропорции глаза отличаются, отрегулируй `--cell-aspect`.
