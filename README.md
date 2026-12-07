# bitrex

bitrex is a Game Boy and Game Boy Color emulator written in C++17 with a Qt 6 desktop frontend.
The project includes CPU, memory, cartridge, timer, graphics, input, audio,
and Super Game Boy components.

## Features

- Game Boy and Game Boy Color cartridge support
- Cartridge controllers: ROM-only, MBC1, MBC2, MBC3, and MBC5
- Qt-rendered display and keyboard controls
- Qt menu bar with a native file dialog for opening and closing ROMs
- Stereo audio output through Qt Multimedia
- Battery-backed cartridge RAM saved beside the ROM
- Settings window (saved as JSON) for your own Game Boy and Game Boy Color BIOS files (not included)
- Hardware setting to run every game on the original Game Boy (DMG)
- Video settings: window size, scaling, Game Boy colors, Super Game Boy border, and full screen
- Audio settings: output device, volume, and mute
- Remappable keyboard controls
- Pause, reset, and fast-forward
- A debugger with breakpoints, stepping, and views of the code, registers, memory, and stack

Emulation coverage is still evolving, so compatibility varies by game.

## Screenshots

| Pokémon Crystal | Pokémon Crystal |
| --- | --- |
| ![Pokémon Crystal gameplay](images/pokemon_crystal_1.png) | ![Pokémon Crystal gameplay](images/pokemon_crystal_2.png) |

| The Legend of Zelda: Oracle of Seasons | The Legend of Zelda: Oracle of Seasons |
| --- | --- |
| ![The Legend of Zelda: Oracle of Seasons gameplay](images/oracle_of_seasons_1.png) | ![The Legend of Zelda: Oracle of Seasons gameplay](images/oracle_of_seasons_2.png) |

| Super Mario Land 2: 6 Golden Coins | Super Mario Land 2: 6 Golden Coins |
| --- | --- |
| ![Super Mario Land 2: 6 Golden Coins gameplay](images/super_mario_land_1.png) | ![Super Mario Land 2: 6 Golden Coins gameplay](images/super_mario_land_2.png) |

| Wario Land 3 | Wario Land 3 |
| --- | --- |
| ![Wario Land 3 gameplay](images/wario_land_3_1.png) | ![Wario Land 3 gameplay](images/wario_land_3_2.png) |

| Mario Tennis | Mario Tennis |
| --- | --- |
| ![Mario Tennis gameplay](images/mario_tennis_1.png) | ![Mario Tennis gameplay](images/mario_tennis_2.png) |

| Metal Gear Solid | Metal Gear Solid |
| --- | --- |
| ![Metal Gear Solid gameplay](images/metal_gear_solid_1.png) | ![Metal Gear Solid gameplay](images/metal_gear_solid_2.png) |

| Rayman | Rayman |
| --- | --- |
| ![Rayman gameplay](images/rayman_1.png) | ![Rayman gameplay](images/rayman_2.png) |

| Tomb Raider | Tomb Raider |
| --- | --- |
| ![Tomb Raider gameplay](images/tomb_raider_1.png) | ![Tomb Raider gameplay](images/tomb_raider_2.png) |

## Build

bitrex uses CMake and Qt 6. Follow the instructions for your system:

- [Building on Linux](BUILD_LINUX.md)
- [Building on Windows](BUILD_WINDOWS.md), with MSVC (Visual Studio 2026) or MSYS2 UCRT64
- [Building on macOS](BUILD_MACOS.md), with Homebrew

Each covers what to install, and how to make a Release build (optimized, for playing games) or a
Debug build (for debugging the emulator).

## Run

Start the executable your build made. Its location depends on your system and build type, as
described in the build instructions. For a Release build on Linux:

```sh
./build/bitrex
```

On Windows with MSYS2 UCRT64, from the UCRT64 shell:

```sh
./build/bitrex.exe
```

On Windows with MSVC:

```powershell
.\build\Release\bitrex.exe
```

On macOS, the build makes an app:

```sh
open build/bitrex.app
```

On macOS, Settings is in the **bitrex** menu and shortcuts use Cmd in place of Ctrl. See
[Differences on macOS](BUILD_MACOS.md#differences-on-macos).

Use **File > Open ROM...** to browse for a `.gb`, `.gbc`, or `.sgb` file. Double-click
a folder to enter it, or type a path into the bar at the top of the browser and press Enter.
Double-click a ROM or select it and click **Open** to start it. The game pauses while
the browser is open. **File > Close ROM** saves battery-backed RAM and stops the game.

When a game starts, its title, the console it runs on, its cartridge type, and its ROM and RAM
sizes show over the picture for 3 seconds.

### BIOS (boot ROMs)

bitrex does not include any BIOS. Every game starts by running a real boot ROM, which you
supply yourself: a 256-byte Game Boy (DMG) BIOS and, for Game Boy Color games, a 2304-byte
Game Boy Color BIOS. Open **Settings > Settings...** and, on the
**BIOS** page, use **Browse** to choose the **GB BIOS file** and **GBC BIOS file**. If a game needs
a BIOS that hasn't been chosen, bitrex offers to open Settings when the game is opened.

The **Emulation** page picks the hardware. **Automatic** runs Game Boy Color games as a Game Boy
Color, Super Game Boy games on a Super Game Boy, and everything else as a Game Boy. **Game Boy (DMG)
for every game** runs every game on the original Game Boy, which some test ROMs (such as the OAM
corruption tests) need. The page also sets the fast-forward speed (2× to 8×) and whether the game
pauses while another window is active.

The **Emulation** menu pauses the game (**Pause**, Ctrl+P) and restarts it as if the console were
switched off and on (**Reset**, Ctrl+R).

The **Video** page sets the window size (1× to 8× the Game Boy's screen), how the picture is
scaled (fit the window, whole multiples only, or stretched), the colors original Game Boy games
are shown in (gray, green, or Game Boy Pocket), and whether the Super Game Boy border is shown.
Video settings take effect straight away. **View > Full Screen** (F11) shows only the picture;
Escape leaves it.

The **Audio** page picks the output device (**System default** follows the device your system
uses), the volume, and mute. If the chosen device is unplugged, the system default plays until it
is plugged back in.

Settings are saved as JSON in `settings.json` in your user configuration folder
(`%LOCALAPPDATA%\bitrex` on Windows, `~/.config/bitrex` on Linux, `~/Library/Preferences/bitrex` on
macOS).

A ROM can also be passed on the command line:

```sh
./build/bitrex path/to/game.gbc
```

bitrex starts a copy of itself that runs on its own and returns right away, so the shell gets its
prompt back. The copy doesn't depend on the terminal: closing the terminal doesn't close bitrex,
and bitrex prints nothing to it.

**View > Serial** opens a window with the bytes the game sends through the serial port (the link
cable). Test ROMs, such as Blargg's, print their results there.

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

When the cartridge has battery-backed RAM, the emulator stores it in a
`.battery` file next to the ROM. For example, `game.gb` uses `game.gb.battery`.

## Project layout

- `Source/` — `Core/` holds the emulator (no Qt), `Debugger/` the debugger's breakpoints, stepping
  and disassembler (no Qt), `Frontend/` the Qt application, and `Main.cpp` starts it
- `BUILD_LINUX.md`, `BUILD_WINDOWS.md` and `BUILD_MACOS.md` — build instructions
- `CMakeLists.txt` — build configuration
- `cmake/` — CMake helpers: `VcpkgSetup.cmake` gets Qt from Visual Studio's vcpkg for MSVC builds,
  `DeployQt.cmake` copies Qt's plugins next to the MSVC executable, `Info.plist.in` describes the
  macOS app, `bitrex.rc.in` gives the Windows executable its icon, and `bitrex.desktop.in` is the
  Linux applications menu entry
- `icons/` — bitrex's icon: `bitrex.svg`, and the PNGs, Windows `.ico` and macOS `.icns` made from
  it
- `CMakePresets.json` and `vcpkg.json` — the MSVC build and the Qt it gets from vcpkg

## Contributing

Contributions and bug reports are welcome. Open an issue to describe a
compatibility problem or proposed change, or submit a pull
request with a focused improvement.
