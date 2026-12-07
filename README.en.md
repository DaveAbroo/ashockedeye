# ashockedeye — animated ASCII eye

[Русский](README.md) · [macOS edition](macos/README.en.md)

A full-screen terminal animation of an eye with thick mascara lashes. The eye looks straight ahead and to either side, the pupil dilates and contracts, and the eye occasionally blinks twice.

Each blink lasts about 0.38 seconds. The lids close faster than they open, and the lashes follow the curve of each lid as it moves over the iris. The gaze shifts quickly and then holds between movements.

## Terminal recordings

Each clip shows seven seconds of the running program, recorded at 30 frames per second. The first clip uses the terminal profile's background.

| Terminal background · `ashockedeye` | Black · `ashockedeye -b` |
| --- | --- |
| [![Animation with the terminal background](docs/demos/default.gif)](docs/demos/default.gif) | [![Animation on black](docs/demos/black.gif)](docs/demos/black.gif) |
| **White · `ashockedeye -w`** | **Gray · `ashockedeye -g`** |
| [![Animation on white](docs/demos/white.gif)](docs/demos/white.gif) | [![Animation on gray](docs/demos/gray.gif)](docs/demos/gray.gif) |

## Install on Arch Linux

You'll need Git and a C++17 compiler. Install them with `sudo pacman -S --needed git gcc` on Arch Linux or `sudo apt install git g++` on Debian and Ubuntu.

```sh
git clone https://github.com/DaveAbroo/ashockedeye.git
cd ashockedeye
./install.sh
```

The installer runs without `sudo`. It puts the program and texture in `~/.local/share/ashockedeye` and the command in `~/.local/bin/ashockedeye`. If `~/.local/bin` is missing from your `PATH`, add `export PATH="$HOME/.local/bin:$PATH"` to `~/.bashrc` or `~/.zshrc` and open a new terminal. Set `PREFIX=/absolute/path` to install elsewhere or `CXX=g++` to select a compiler.

To update, run `git pull` and then `./install.sh` again from the checkout. For Apple Silicon and Intel Macs, see the [separate macOS guide](macos/README.en.md).

## Run

After installation, run `ashockedeye` from any directory. The animation fills the current terminal and adapts to window size. The default mode preserves your terminal profile's background, including transparency. Use a smaller terminal font to show more detail, or adjust `--cell-aspect` if the eye looks stretched. Its default value of `0.5` is the ratio of a character cell's width to its height.

| Command | Background |
| --- | --- |
| `ashockedeye` | Terminal profile background |
| `ashockedeye -b` | Black |
| `ashockedeye -w` | White |
| `ashockedeye -g` | Gray |

Black uses light characters. White and gray use dark characters with an adjusted density ramp. The flags set explicit colors, and the terminal's original colors return when you quit. You can combine a background flag with a speed setting, for example `ashockedeye -b --fps 120`. If you give several background flags, the last one wins.

To run without installing, use `./run.sh` from the checkout, for example `./run.sh -w`.

The default limit is 240 frames per second. The actual display rate depends on your terminal and monitor. On a laptop you can lower the limit with `--fps 120` or `--fps 60`. Use `--fps 0` for uncapped rendering, which can fully occupy one CPU core. Run `ashockedeye --stats` to show the frame counter and controls, or `ashockedeye --help` to see the available options.

- **Space** pauses or resumes the animation.
- **Q**, **Esc**, or **Ctrl+C** quits.
- **+** or **−** changes the frame rate limit in steps of 60.

## Build and test

`./run.sh` builds the program on first use and rebuilds it when the source changes. The resulting `eye` executable needs `assets/eye.pgm` next to it in the `assets` directory. The terminal integration test uses Python 3.

```sh
./run.sh --benchmark --width 240 --height 80 --frames 1500
python3 tests/smoke.py
c++ -std=c++17 -O2 tests/motion.cpp -o tests/motion-test
./tests/motion-test assets/eye.pgm
```

The benchmark measures ASCII frame calculation alone. `--stats` reports the rate of the render and terminal output loop. Your monitor's refresh rate is separate from both measurements.

The renderer uses monochrome ASCII, interpolated texture sampling, perspective changes in the iris, and separate layers for the skin, lids, and lashes. It writes changed portions of each row and supports synchronized terminal output. When you quit, it restores the cursor, the previous screen, and input settings.

The texture `assets/eye.pgm` is derived from a supplied Shutterstock reference photo, ID 2791829663. The original photo remains the property of its rights holder. This repository grants no license to that photo.
