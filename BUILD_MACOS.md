# Building bitrex on macOS

This guide covers building bitrex from source on macOS, with Apple's Clang, and CMake and Qt 6 from
the [Homebrew](https://brew.sh) package manager. It works the same on Apple silicon and Intel Macs.

- [Requirements](#requirements)
- [1. Install the dependencies](#1-install-the-dependencies)
- [2. Get the source code](#2-get-the-source-code)
- [3. Build](#3-build)
- [4. Run](#4-run)
- [Differences on macOS](#differences-on-macos)
- [Build options](#build-options)
- [Updating and rebuilding](#updating-and-rebuilding)
- [Troubleshooting](#troubleshooting)

## Requirements

- A version of macOS that Homebrew supports
- The Xcode Command Line Tools, which provide Apple's Clang, Git and `make`
- Homebrew
- CMake 3.22 or newer, and Qt 6.2 or newer with the Qt Widgets and Qt Multimedia modules, both from
  Homebrew

The full Xcode app isn't needed, but it works too if it is installed.

## 1. Install the dependencies

### Command Line Tools

Install the Xcode Command Line Tools, if they aren't installed yet:

```sh
xcode-select --install
```

A window asks you to confirm the install. If the tools are already installed, the command says so.

### Homebrew

If Homebrew isn't installed, install it with the command on [brew.sh](https://brew.sh). When it
finishes, it prints the commands that add Homebrew to your shell's `PATH`: run them, then open a
new Terminal window. Check that it works:

```sh
brew --version
```

### CMake and Qt

```sh
brew install cmake qtbase qtmultimedia
```

Homebrew splits Qt 6 into one package per module. `qtbase` provides Qt Core, Qt Gui, Qt Widgets and
Qt Network, and `qtmultimedia` provides Qt Multimedia, which plays bitrex's audio. Homebrew's `qt`
package installs every Qt module and works too, but it is much larger.

## 2. Get the source code

Clone the repository and enter it:

```sh
git clone https://github.com/briskycola/gbemu.git bitrex
cd bitrex
```

The commands in the rest of this guide run from this folder, the repository root.

## 3. Build

bitrex builds in Release, which is optimized for playing games, or Debug, which is for debugging the
emulator. Release is the default.

Every command in this guide configures and builds the `build` folder, with the options for that
build on `cmake -B build`. A build folder keeps the options it was configured with, so to change
them on a folder you've already configured, add `--fresh` to `cmake -B build`:

```sh
cmake -B build --fresh -DCMAKE_BUILD_TYPE=Debug
```

To keep several builds side by side, use another folder name in both commands instead of `build`,
such as `build-debug`.

### Release build

Configure the `build` folder, then build it:

```sh
cmake -B build
cmake --build build --parallel
```

The app is created at `build/bitrex.app`. Release builds are compiled with `-O2`.

### Debug build

Configure the `build` folder with `-DCMAKE_BUILD_TYPE=Debug`, then build it:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel
```

The app is created at `build/bitrex.app`. Debug builds are compiled with `-g -Og`, which keeps them
debuggable while still fast enough to play.

### Other build types

CMake's other two build types work the same way, with `-DCMAKE_BUILD_TYPE`:

- **RelWithDebInfo** is optimized like Release, and also has debug information, for debugging at
  full speed. It is compiled with `-O2 -g`.
- **MinSizeRel** is optimized for a smaller app. It is compiled with `-Os`.

For example, for RelWithDebInfo:

```sh
cmake -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build --parallel
```

## 4. Run

Open the app from the repository root:

```sh
open build/bitrex.app
```

You can also double-click `bitrex.app` in the `build` folder in Finder. While it runs, bitrex has an
icon in the Dock; right-click it and choose **Options > Keep in Dock** to start it from there.

To start a game straight away, run the program inside the app with the ROM's path:

```sh
./build/bitrex.app/Contents/MacOS/bitrex path/to/game.gbc
```

Like on Linux, bitrex then starts a copy of itself and returns at once, so Terminal gets its prompt
back, and closing Terminal doesn't close bitrex.

The app uses the Qt that Homebrew installed, so it runs on the Mac that built it as long as
Homebrew's Qt stays installed. You can move it to the Applications folder. See
[Usage](README.md#usage) in the README for how to open games, set up the BIOS files, and change the
settings.

## Differences on macOS

bitrex follows the Mac's conventions, so a few things are in different places than the README
describes:

- **Settings** is in the **bitrex** menu, as **Settings…** (or **Preferences…** on older macOS), and
  opens with Cmd+,. **Quit bitrex** (Cmd+Q) is in the same menu, in place of **File > Exit**.
- Shortcuts written with Ctrl in the README use Cmd: **Pause** is Cmd+P, **Reset** is Cmd+R, and
  **Go To** in the debugger is Cmd+G.
- **Full Screen** is Ctrl+Cmd+F instead of F11. The green button in the window's title bar also
  makes it full screen.
- The debugger's function keys (F2 to F12) control the Mac's brightness, volume and media on most
  Mac keyboards. Hold **Fn** while pressing them, or turn on **Use F1, F2, etc. keys as standard
  function keys** in **System Settings > Keyboard > Keyboard Shortcuts > Function Keys**.
- The Mac's **delete** key is the Game Boy's Select by default (Backspace in the README), and
  **return** is Start (Enter).
- Settings are saved in `~/Library/Preferences/bitrex/settings.json`.

## Build options

These options go on `cmake -B build`, and can be combined with each other and with
`-DCMAKE_BUILD_TYPE`. To add an option to a folder you've already configured, add `--fresh` too.

### Use Ninja

[Ninja](https://ninja-build.org/) builds faster than Make. Install it with `brew install ninja`,
then configure with `-G Ninja`:

```sh
cmake -B build -G Ninja
cmake --build build
```

Ninja builds in parallel by default.

### Use Xcode

CMake can make an Xcode project, if the full Xcode app is installed:

```sh
cmake -B build-xcode -G Xcode
open build-xcode/bitrex.xcodeproj
```

Choose the `bitrex` scheme to build and run it from Xcode. From the command line, an Xcode build
folder builds Debug by default; add `--config Release` to `cmake --build` for Release. The app is
then created at `build-xcode/Release/bitrex.app`.

### Editor support

Every build folder made with Make or Ninja contains `compile_commands.json`, which lists how each
source file is compiled. Editors and tools such as clangd, Visual Studio Code, Qt Creator, CLion and
Neovim use it for code completion and navigation. Point your editor to the build folder, or link
the file into the repository root:

```sh
ln -s build/compile_commands.json .
```

Qt Creator and CLion can also open `CMakeLists.txt` directly as a project, and configure and build
bitrex themselves.

## Updating and rebuilding

To update to the latest source code, pull the changes and build again. CMake rebuilds only what
changed:

```sh
git pull
cmake --build build --parallel
```

To start a build folder over, delete it and configure it again:

```sh
rm -rf build
cmake -B build
cmake --build build --parallel
```

To update CMake and Qt, update Homebrew's packages, then start the build folder over:

```sh
brew upgrade
```

## Troubleshooting

### "No CMAKE_CXX_COMPILER could be found"

The Command Line Tools aren't installed, or are broken after a macOS update. Install them again:

```sh
xcode-select --install
```

If that says they are already installed but CMake still finds no compiler, reset them with
`sudo xcode-select --reset`, then start the build folder over.

### "command not found: brew" or "command not found: cmake"

Homebrew isn't on your shell's `PATH`. Add it, for this Terminal window and every new one:

```sh
eval "$(/opt/homebrew/bin/brew shellenv)"
echo 'eval "$(/opt/homebrew/bin/brew shellenv)"' >> ~/.zprofile
```

On an Intel Mac, Homebrew is in `/usr/local` instead: use `/usr/local/bin/brew` in both commands.

### CMake can't find Qt 6

CMake stops with `Could not find a package configuration file provided by "Qt6"`. Make sure
`qtbase` and `qtmultimedia` are installed, as in [CMake and Qt](#cmake-and-qt). If they are, point
CMake to Homebrew and start the build folder over:

```sh
cmake -B build --fresh -DCMAKE_PREFIX_PATH="$(brew --prefix)"
```

### macOS asks whether bitrex may accept incoming network connections

The **Link** menu's link cable plays over the network, so the macOS firewall asks when bitrex hosts
a game. Click **Allow** to let another player connect. A new build is a different app to the
firewall, so it may ask again after rebuilding.

### There is no sound

Check that bitrex isn't muted and uses the right output device, on the **Audio** page of
**Settings…**, and that the Mac's volume is up.
