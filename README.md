<a id="readme-top"></a>

<!-- PROJECT SHIELDS -->
[![Contributors][contributors-shield]][contributors-url]
[![Forks][forks-shield]][forks-url]
[![Stargazers][stars-shield]][stars-url]
[![Issues][issues-shield]][issues-url]
[![License][license-shield]][license-url]

<!-- PROJECT LOGO -->
<br />
<div align="center">
  <a href="https://github.com/briskycola/gbemu">
    <img src="Images/bitrex_banner.png" alt="bitrex — Game Boy and Game Boy Color emulator" width="520">
  </a>

  <p align="center">
    A Game Boy and Game Boy Color emulator written in C++17, with a Qt 6 desktop frontend and a
    built-in debugger.
    <br />
    <a href="#usage"><strong>Explore the docs »</strong></a>
    <br />
    <br />
    <a href="#screenshots">Screenshots</a>
    &middot;
    <a href="https://github.com/briskycola/gbemu/issues/new?labels=bug">Report Bug</a>
    &middot;
    <a href="https://github.com/briskycola/gbemu/issues/new?labels=enhancement">Request Feature</a>
  </p>
</div>

<!-- TABLE OF CONTENTS -->
## Table of Contents

1. [About The Project](#about-the-project)
   - [Features](#features)
   - [Screenshots](#screenshots)
   - [Built With](#built-with)
2. [Getting Started](#getting-started)
   - [Download](#download)
   - [Prerequisites](#prerequisites)
   - [Building](#building)
   - [Running](#running)
3. [Usage](#usage)
   - [Opening games](#opening-games)
   - [Save states](#save-states)
   - [Unsupported cartridges](#unsupported-cartridges)
   - [BIOS (boot ROMs)](#bios-boot-roms)
   - [Settings](#settings)
   - [Keyboard controls](#keyboard-controls)
   - [Debugger](#debugger)
   - [Assistant](#assistant)
4. [Project Structure](#project-structure)
5. [Contributing](#contributing)
6. [License](#license)
7. [Acknowledgments](#acknowledgments)

<!-- ABOUT THE PROJECT -->
## About The Project

bitrex is a Game Boy and Game Boy Color emulator written in C++17, with a Qt 6 desktop frontend
for Linux, macOS and Windows. It emulates the CPU, memory, cartridges, timer, graphics, input,
audio and the Super Game Boy, and comes with a debugger for looking inside the games it runs.

Emulation coverage is still evolving, so compatibility varies by game.

### Features

- **Game Boy and Game Boy Color** games, plus Super Game Boy borders
- **Cartridge controllers:** ROM-only, MBC1, MBC2, MBC3 and MBC5
- **Battery saves:** cartridge RAM is saved next to the ROM, while you play
- **Save states** to save and load the game at any moment
- **Stereo audio** through Qt Multimedia, with a choice of output device
- **Video settings:** window size, scaling, Game Boy color palettes, and full screen
- **Hardware setting** to run every game on the original Game Boy (DMG)
- **Remappable keyboard controls**
- **Pause, reset and fast-forward**
- **Link cable** play with another bitrex over the network
- **Debugger** with breakpoints, watchpoints, conditions, symbols, stepping, and views of the code,
  registers, memory and stack
- **AI assistant** in the debugger, connected to any OpenAI-compatible model, that can inspect the
  game, press its buttons, step through code and reset it

<p align="right">(<a href="#readme-top">back to top</a>)</p>

### Screenshots

<table>
  <tr>
    <th colspan="2">Pokémon Crystal</th>
    <th colspan="2">The Legend of Zelda: Oracle of Seasons</th>
  </tr>
  <tr>
    <td><img src="Images/pokemon_crystal_1.png" alt="Pokémon Crystal title screen" width="200"></td>
    <td><img src="Images/pokemon_crystal_2.png" alt="Pokémon Crystal gameplay" width="200"></td>
    <td><img src="Images/oracle_of_seasons_1.png" alt="Oracle of Seasons title screen" width="200"></td>
    <td><img src="Images/oracle_of_seasons_2.png" alt="Oracle of Seasons gameplay" width="200"></td>
  </tr>
  <tr>
    <th colspan="2">Super Mario Land 2: 6 Golden Coins</th>
    <th colspan="2">Wario Land 3</th>
  </tr>
  <tr>
    <td><img src="Images/super_mario_land_1.png" alt="Super Mario Land 2 title screen" width="200"></td>
    <td><img src="Images/super_mario_land_2.png" alt="Super Mario Land 2 gameplay" width="200"></td>
    <td><img src="Images/wario_land_3_1.png" alt="Wario Land 3 title screen" width="200"></td>
    <td><img src="Images/wario_land_3_2.png" alt="Wario Land 3 gameplay" width="200"></td>
  </tr>
  <tr>
    <th colspan="2">Mario Tennis</th>
    <th colspan="2">Metal Gear Solid</th>
  </tr>
  <tr>
    <td><img src="Images/mario_tennis_1.png" alt="Mario Tennis title screen" width="200"></td>
    <td><img src="Images/mario_tennis_2.png" alt="Mario Tennis gameplay" width="200"></td>
    <td><img src="Images/metal_gear_solid_1.png" alt="Metal Gear Solid title screen" width="200"></td>
    <td><img src="Images/metal_gear_solid_2.png" alt="Metal Gear Solid gameplay" width="200"></td>
  </tr>
  <tr>
    <th colspan="2">Rayman</th>
    <th colspan="2">Tomb Raider</th>
  </tr>
  <tr>
    <td><img src="Images/rayman_1.png" alt="Rayman title screen" width="200"></td>
    <td><img src="Images/rayman_2.png" alt="Rayman gameplay" width="200"></td>
    <td><img src="Images/tomb_raider_1.png" alt="Tomb Raider title screen" width="200"></td>
    <td><img src="Images/tomb_raider_2.png" alt="Tomb Raider gameplay" width="200"></td>
  </tr>
</table>

<p align="right">(<a href="#readme-top">back to top</a>)</p>

### Built With

* [![C++][CPP-badge]][CPP-url]
* [![Qt][Qt-badge]][Qt-url]
* [![CMake][CMake-badge]][CMake-url]

<p align="right">(<a href="#readme-top">back to top</a>)</p>

<!-- GETTING STARTED -->
## Getting Started

### Download

Get bitrex from the [Releases page](https://github.com/briskycola/gbemu/releases):

| System | File | Needs |
| --- | --- | --- |
| Linux on Intel or AMD | `bitrex-...-linux-x86_64.tar.gz` | Qt 6.4 or newer, such as on Ubuntu 24.04 or Debian 12 |
| Linux on ARM | `bitrex-...-linux-arm64.tar.gz` | The same, on a 64-bit system |
| macOS | `bitrex-...-macos-universal.tar.gz` | macOS 13 or newer, on Apple silicon or Intel |
| Windows on Intel or AMD | `bitrex-...-windows-x86_64.zip` | 64-bit Windows 10 (version 1809) or newer |
| Windows on ARM | `bitrex-...-windows-arm64.zip` | Windows 11 |

On Windows and macOS, Qt is included. On Linux, bitrex uses your distribution's Qt, so that it looks
like your other apps. Install it first:

| Distribution | Command |
| --- | --- |
| Ubuntu, Debian | `sudo apt install libqt6multimediawidgets6 qt6-wayland` |
| Fedora | `sudo dnf install qt6-qtmultimedia` |
| Arch Linux | `sudo pacman -S --needed qt6-base qt6-multimedia qt6-multimedia-ffmpeg` |
| openSUSE Tumbleweed | `sudo zypper install libQt6Widgets6 libQt6Multimedia6` |

Extract the file, then:

- **Linux:** run `./bitrex` in the extracted folder.
- **macOS:** move `bitrex.app` to Applications and open it. bitrex isn't signed with an Apple
  developer account, so macOS blocks it the first time. To allow it, open **System Settings >
  Privacy & Security** and click **Open Anyway**.
- **Windows:** run `bitrex.exe` in the extracted folder. If SmartScreen shows a warning, as bitrex
  isn't signed, click **More info > Run anyway**. Keep the files in the folder together: bitrex
  needs them to run.

Before playing, you also need to choose a [BIOS](#bios-boot-roms).

To build bitrex yourself instead, such as for an older Linux, go on to the next section.

### Prerequisites

To build bitrex, you need:

- A C++17 compiler: GCC, Clang, Apple Clang or MSVC
- CMake 3.22 or newer
- Qt 6.2 or newer, with the Qt Widgets and Qt Multimedia modules

### Building

The build guide for each system covers what to install, and how to make a Release build (optimized,
for playing games) or a Debug build (for debugging the emulator):

| System | Guide |
| --- | --- |
| ![Linux][Linux-badge] | [Building on Linux](BUILD_LINUX.md), with your distribution's packages |
| ![macOS][macOS-badge] | [Building on macOS](BUILD_MACOS.md), with Homebrew |
| ![Windows][Windows-badge] | [Building on Windows](BUILD_WINDOWS.md), with Visual Studio 2026 or MSYS2 UCRT64 |

Once the dependencies are installed, a Release build is the same everywhere:

```sh
git clone https://github.com/briskycola/gbemu.git bitrex
cd bitrex
cmake -B build
cmake --build build --parallel
```

### Running

Start the program the build made. Where it is depends on your system:

| System | Command |
| --- | --- |
| Linux | `./build/bitrex` |
| macOS | `open build/bitrex.app` |
| Windows (MSYS2 UCRT64 shell) | `./build/bitrex.exe` |
| Windows (MSVC) | `.\build\Release\bitrex.exe` |

bitrex is used entirely through its windows and takes no command line arguments: open games with
**File > Open ROM...**, as in [Opening games](#opening-games).

bitrex starts a copy of itself that runs on its own and returns right away, so the shell gets its
prompt back. The copy doesn't depend on the terminal: closing the terminal doesn't close bitrex,
and bitrex prints nothing to it.

On Linux, `cmake --install` also adds bitrex to your applications menu. See
[Install](BUILD_LINUX.md#5-install) in the Linux guide.

> [!NOTE]
> On macOS, Settings is in the **bitrex** menu and shortcuts use Cmd in place of Ctrl. See
> [Differences on macOS](BUILD_MACOS.md#differences-on-macos).

<p align="right">(<a href="#readme-top">back to top</a>)</p>

<!-- USAGE -->
## Usage

### Opening games

Use **File > Open ROM...** to browse for a `.gb`, `.gbc`, or `.sgb` file. Double-click a folder to
enter it, or type a path into the bar at the top of the browser and press Enter. Double-click a
ROM or select it and click **Open** to start it. The game pauses while the browser is open.
**File > Close ROM** saves battery-backed RAM and stops the game.

When a game starts, its title, the console it runs on, its cartridge type, and its ROM and RAM
sizes show over the picture for 3 seconds.

The **Emulation** menu pauses the game (**Pause**, Ctrl+P) and restarts it as if the console were
switched off and on (**Reset**, Ctrl+R). **View > Full Screen** (F11) shows only the picture;
Escape leaves it.

When the cartridge has battery-backed RAM, bitrex stores it in a `.battery` file next to the ROM.
For example, `game.gb` uses `game.gb.battery`. It is written shortly after the game saves, and again
when the game closes. If it can't be written, bitrex says so, and asks before closing a game with
unsaved progress.

**Help > About bitrex** shows the version, which is useful in a bug report.

**View > Serial** opens a window with the bytes the game sends through the serial port (the link
cable). Test ROMs, such as Blargg's, print their results there.

### Save states

A save state keeps the whole game as it is at that moment, even where the game itself can't save.
The **Emulation** menu has:

| Command | What it does |
| --- | --- |
| **Save State** (Ctrl+S) | Saves to a `.savestate` file next to the ROM, such as `game.gb.savestate`, replacing the last one |
| **Load State** (Ctrl+L) | Loads that file |
| **Save State As...** and **Load State From...** | Use a file you choose, to keep more than one |

A state only loads in the game it was made in, running on the same console (such as Game Boy Color),
and a later version of bitrex may not load it. Save states are off while linked to another player,
and while the game is paused in the debugger.

> [!WARNING]
> Loading a state also brings back the cartridge RAM from when it was made, which then replaces the
> game's `.battery` save. Progress saved in the game since then is lost.

### Unsupported cartridges

Games on MBC6, MBC7, MMM01, HuC3, TAMA5 and Pocket Camera cartridges don't run yet. bitrex names the
cartridge type when you open one. HuC1 games run, without their infrared port.

### BIOS (boot ROMs)

> [!IMPORTANT]
> bitrex does not include any BIOS. Every game starts by running a real boot ROM, which you supply
> yourself.

You need a 256-byte Game Boy (DMG) BIOS and, for Game Boy Color games, a 2304-byte Game Boy Color
BIOS. Open **Settings > Settings...** and, on the **BIOS** page, use **Browse** to choose the
**GB BIOS file** and **GBC BIOS file**. If a game needs a BIOS that hasn't been chosen, bitrex
offers to open Settings when the game is opened.

### Settings

**Settings > Settings...** has these pages:

| Page | What it sets |
| --- | --- |
| **Emulation** | The hardware: **Automatic** runs Game Boy Color games as a Game Boy Color, Super Game Boy games on a Super Game Boy, and everything else as a Game Boy. **Game Boy (DMG) for every game** runs every game on the original Game Boy, which some test ROMs (such as the OAM corruption tests) need. Also the fast-forward speed (2× to 8×), and whether the game pauses while another window is active. |
| **BIOS** | The Game Boy and Game Boy Color boot ROMs. |
| **Video** | The window size (1× to 8× the Game Boy's screen, 3× by default), how the picture is scaled (fit the window, whole multiples only, or stretched), the colors original Game Boy games are shown in (gray, green, or Game Boy Pocket), and whether the Super Game Boy border is shown. Video settings take effect straight away. |
| **Audio** | The output device (**System default** follows the device your system uses), the volume, and mute. If the chosen device is unplugged, the system default plays until it is plugged back in. |
| **Input** | The keyboard controls. |
| **Assistant** | The debugger's assistant: an OpenAI-compatible server, model, and API key. See [Assistant](#assistant). |

Settings are saved as JSON in `settings.json` in your user configuration folder:

| System | Folder |
| --- | --- |
| Linux | `~/.config/bitrex` |
| macOS | `~/Library/Preferences/bitrex` |
| Windows | `%LOCALAPPDATA%\bitrex` |

### Keyboard controls

The default keys are below. To change them, open the **Input** page in Settings, click a button,
and press the new key (Escape cancels). **Restore Defaults** puts these back.

| Game Boy button | Keyboard |
| --- | --- |
| D-pad | W, A, S, D |
| A | P |
| B | O |
| Select | Backspace |
| Start | Enter |
| Fast-forward (hold) | Space |

### Debugger

**View > Debugger** (F12) opens the CPU debugger, laid out like BGB's: the disassembly (in RGBDS
syntax) top left, the registers top right, memory bottom left, and the stack bottom right. While
it is paused, registers can be changed, and memory can be changed at any time by typing hex
digits over a byte. Clicking the left edge of the disassembly toggles a breakpoint, and
double-clicking a stack entry shows that address. Breakpoints stay set when the window is closed;
closing it while paused lets the game go on.

Addresses show their bank, like BGB: `ROM5:4000` is `$4000` in ROM bank 5, and `BOOT:0000` is the
boot ROM. Games switch ROM banks in and out at `$4000`-`$7FFF`, so a breakpoint pauses only in the
bank it was set in, unless it is set for any bank.

The **Breakpoints** tab lists breakpoints and watchpoints, and adds, changes, and removes them. A
watchpoint pauses after the game reads or writes an address, or any address in a range, and the
status line says which instruction did it and what it read or wrote. Either can have a condition,
such as `a == $05`, `[hl] != 0 && zf`, or for a watchpoint `value >= $80`: registers, flags (`zf`,
`nf`, `hf`, `cf`), `ime`, `[address]` for memory, `==` `!=` `<` `<=` `>` `>=`, `&&`, `||`, and `!`.

**Load Symbols** reads labels from a symbol file, as RGBDS writes them (`rgblink -n game.sym`). A
file with the ROM's name and `.sym` next to the ROM is loaded when the game is opened. Labels show
in the disassembly, and **Go To** and the breakpoint dialog take them in place of addresses.

| Key (in the debugger) | Command |
| --- | --- |
| F9 | Run |
| Esc | Break: pause before the next instruction |
| F7 | Step into |
| F8 | Step over a call |
| Shift+F8 | Step out of the current subroutine |
| F6 | Step frame: run to the end of the frame, playing its sound (hold it for slow motion) |
| F4 | Run to the cursor |
| F2 | Toggle a breakpoint at the cursor |
| Ctrl+G | Go to an address or label |

<p align="right">(<a href="#readme-top">back to top</a>)</p>

### Assistant

The debugger's **Assistant** tab is a chat with a language model that can look at the running
game and act on it. Ask it things like "what is the code at the cursor doing?", "find where my
lives are stored", or "press Start, then walk right for two seconds". It can read and write memory
and registers, disassemble, look up symbols, add and remove breakpoints and watchpoints, pause,
step, resume, press buttons, wait for frames, and reset the game. It can't see the screen.

Set it up on the **Assistant** page in Settings. Any server with OpenAI's chat completions API and
function calling works:

| Server | Server URL | Model, for example |
| --- | --- | --- |
| OpenAI | `https://api.openai.com/v1` | `gpt-5` |
| Anthropic (Claude) | `https://api.anthropic.com/v1` | `claude-opus-5-5` |
| Ollama | `http://localhost:11434/v1` | `llama3.1` |
| LM Studio | `http://localhost:1234/v1` | the loaded model's name |

The API key is saved in plain text in `settings.json`. Leave it empty to use the `OPENAI_API_KEY`
environment variable instead, or for a local server that needs no key.

To tell the assistant about a game, give it a RAM map: a text file saying what each address holds
and how it is stored, such as one copied from [Data Crystal](https://datacrystal.tcrf.net/). With the
game open, choose **RAM Map > Load...** in the Assistant tab. bitrex keeps a copy for that game,
found by its cartridge header, so the original file can go and renaming the ROM doesn't lose it.
The map is given to the model whenever the game is open, so a request like "give me 99 lives" needs
no address. The tab says when one is loaded, and **RAM Map > Remove** forgets it.

Resetting the game and changing memory or registers ask you first. Every action the assistant
takes is listed in the chat. **Stop** interrupts it, and closing the debugger stops it too. The
assistant is off while the link cable is in use (hosting, joining or connected), since pausing or
resetting one game would hold up the other player's.
Conversations are kept in memory only: they are never saved, and **Clear** or closing bitrex
forgets them.

<p align="right">(<a href="#readme-top">back to top</a>)</p>

<!-- PROJECT STRUCTURE -->
## Project Structure

```
bitrex/
├── .github/workflows/ Builds the packages for Linux, Windows and macOS, when started on GitHub
├── Source/
│   ├── Core/          The emulator: CPU, memory, cartridges, video, audio, input (no Qt)
│   ├── Debugger/      Breakpoints, stepping and the disassembler (no Qt)
│   ├── Frontend/      The Qt application, including the assistant (Frontend/Assistant)
│   └── Main.cpp       Starts bitrex
├── CMake/             CMake helpers, and the macOS, Windows and Linux app files
├── Icons/             bitrex's icon: bitrex.svg, and the PNGs, .ico and .icns made from it
├── Images/            The README's banner and screenshots
├── CMakeLists.txt     Build configuration
├── CMakePresets.json  The MSVC build presets
├── vcpkg.json         The Qt that MSVC builds get from vcpkg
└── BUILD_*.md         Build guides for Linux, macOS and Windows
```

In `CMake/`, `VcpkgSetup.cmake` gets Qt from Visual Studio's vcpkg for MSVC builds,
`DeployQt.cmake` copies Qt's plugins next to the MSVC executable, `Info.plist.in` describes the
macOS app, `bitrex.rc.in` gives the Windows executable its icon, and `bitrex.desktop.in` is the
Linux applications menu entry.

<p align="right">(<a href="#readme-top">back to top</a>)</p>

<!-- CONTRIBUTING -->
## Contributing

Contributions and bug reports are welcome. Open an
[issue](https://github.com/briskycola/gbemu/issues) to describe a compatibility problem or a
proposed change, or submit a pull request with a focused improvement:

1. Fork the project
2. Create a branch for your change (`git checkout -b fix/window-timing`)
3. Commit your changes (`git commit -m "Fix the window's timing on the DMG"`)
4. Push the branch (`git push origin fix/window-timing`)
5. Open a pull request

<p align="right">(<a href="#readme-top">back to top</a>)</p>

<!-- LICENSE -->
## License

Distributed under the GNU General Public License v3.0. See [`LICENSE`](LICENSE) for more
information.

<p align="right">(<a href="#readme-top">back to top</a>)</p>

<!-- ACKNOWLEDGMENTS -->
## Acknowledgments

* Riley White, who designed the bitrex logo
* [Pan Docs](https://gbdev.io/pandocs/), the Game Boy technical reference that bitrex follows
* [gb-opcodes](https://gbdev.io/gb-opcodes/optables/) and
  [pastraiser's opcode table](https://www.pastraiser.com/cpu/gameboy/gameboy_opcodes.html), for the
  CPU's instructions
* [jgilchrist/gbemu](https://github.com/jgilchrist/gbemu), for its opcode tables
* [mooneye test suite](https://github.com/Gekkio/mooneye-test-suite),
  [Mealybug Tearoom tests](https://github.com/mattcurrie/mealybug-tearoom-tests),
  [dmg-acid2](https://github.com/mattcurrie/dmg-acid2), [cgb-acid2](https://github.com/mattcurrie/cgb-acid2)
  and Blargg's test ROMs, for checking bitrex against the real hardware
* [SameBoy](https://sameboy.github.io/) and [BGB](https://bgb.bircd.org/), for reference, and BGB
  for the debugger's layout
* [RGBDS](https://rgbds.gbdev.io/), whose syntax and symbol files the debugger uses
* [Best-README-Template](https://github.com/othneildrew/Best-README-Template)

<p align="right">(<a href="#readme-top">back to top</a>)</p>

## Top contributors

<a href="https://github.com/briskycola/gbemu/graphs/contributors">
  <img src="https://contrib.rocks/image?repo=briskycola/gbemu" alt="contrib.rocks image" />
</a>

<p align="right">(<a href="#readme-top">back to top</a>)</p>

<!-- MARKDOWN LINKS & IMAGES -->
[contributors-shield]: https://img.shields.io/github/contributors/briskycola/gbemu.svg?style=for-the-badge
[contributors-url]: https://github.com/briskycola/gbemu/graphs/contributors
[forks-shield]: https://img.shields.io/github/forks/briskycola/gbemu.svg?style=for-the-badge
[forks-url]: https://github.com/briskycola/gbemu/network/members
[stars-shield]: https://img.shields.io/github/stars/briskycola/gbemu.svg?style=for-the-badge
[stars-url]: https://github.com/briskycola/gbemu/stargazers
[issues-shield]: https://img.shields.io/github/issues/briskycola/gbemu.svg?style=for-the-badge
[issues-url]: https://github.com/briskycola/gbemu/issues
[license-shield]: https://img.shields.io/github/license/briskycola/gbemu.svg?style=for-the-badge
[license-url]: https://github.com/briskycola/gbemu/blob/main/LICENSE
[CPP-badge]: https://img.shields.io/badge/C++17-00599C?style=for-the-badge&logo=cplusplus&logoColor=white
[CPP-url]: https://isocpp.org/
[Qt-badge]: https://img.shields.io/badge/Qt_6-41CD52?style=for-the-badge&logo=qt&logoColor=white
[Qt-url]: https://www.qt.io/
[CMake-badge]: https://img.shields.io/badge/CMake-064F8C?style=for-the-badge&logo=cmake&logoColor=white
[CMake-url]: https://cmake.org/
[Linux-badge]: https://img.shields.io/badge/Linux-FCC624?style=for-the-badge&logo=linux&logoColor=black
[macOS-badge]: https://img.shields.io/badge/macOS-000000?style=for-the-badge&logo=apple&logoColor=white
[Windows-badge]: https://img.shields.io/badge/Windows-0078D6?style=for-the-badge&logoColor=white
