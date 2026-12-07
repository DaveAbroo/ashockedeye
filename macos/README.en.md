# ashockedeye for macOS

[Русский](README.md)

ashockedeye is a full-screen ASCII eye animation for Terminal.app. It uses the same controls and background flags as the Arch Linux edition. The installer builds the program for your Mac, whether it uses Intel or Apple Silicon.

## Terminal.app recording

The animation with a black background (`ashockedeye -b --fps 60`). Captured as continuous video in Terminal.app on a macOS 15 virtual machine and converted to a 30 fps GIF.

[![ashockedeye animation in Terminal.app on macOS](../docs/demos/macos-terminal.gif)](../docs/demos/macos-terminal.gif)

## Install

If you don't already have Apple's Command Line Tools, run `xcode-select --install` and wait for installation to finish. Download `ashockedeye-macos.tar.gz` from the [macOS release](https://github.com/DaveAbroo/ashockedeye/releases/tag/macos-v1.0.2), extract it, and run these commands from the extracted folder:

```sh
./macos/install.sh && export PATH="$HOME/.local/bin:$PATH"
ashockedeye
```

To install from Git, clone the repository first and run the same commands from the checkout:

```sh
git clone https://github.com/DaveAbroo/ashockedeye.git
cd ashockedeye
```

The installer builds with Apple Clang and installs to `~/.local` without `sudo`. On a standard zsh setup it adds `~/.local/bin` to your zsh configuration once. The `export` command above makes `ashockedeye` available in the current window immediately. If you use a different shell or set a custom `PREFIX`, add the installation's `bin` directory to your shell's `PATH`.

## Run in Terminal.app

| Command | Background |
| --- | --- |
| `ashockedeye` | Current terminal profile |
| `ashockedeye -b` | Black |
| `ashockedeye -w` | White |
| `ashockedeye -g` | Gray |

The animation opens in the current terminal window. Terminal.app defaults to **60 fps** to reduce skipped frames during blinks. Other terminals default to 240 fps. You can choose a different limit with `--fps 120` or `--fps 240`.

Press **Space** to pause, **Q**, **Esc**, or **Ctrl+C** to quit, and **+** or **−** to change the frame rate limit. Use `--cell-aspect` to adjust the eye's proportions for your terminal font.

The `-w` flag adjusts character density for dark text on a light background. Use `xterm-256color` as the terminal type in your profile. The program uses the 256-color palette when Terminal.app doesn't advertise 24-bit color support.

## Set a transparent background

1. Open **Terminal → Settings → Profiles** and select the profile you use.
2. Open **Text**, click **Color & Effects** under **Background**, and lower **Opacity**. Adjust **Blur** to taste.
3. Run `ashockedeye` without a background flag to use your profile's transparency.

See [Apple's Terminal profile settings](https://support.apple.com/en-ng/guide/terminal/trmltxt/mac) for details.
