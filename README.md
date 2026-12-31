<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="data/resources/resyndicated_logo_black.png">
    <source media="(prefers-color-scheme: light)" srcset="data/resources/resyndicated_logo_white.png">
    <img alt="ReSyndicated Logo" src="data/resources/resyndicated_logo_white.png" width="480">
  </picture>
</p>

# ReSyndicated

ReSyndicated is a modern, open-source reimplementation of Bullfrog's classic cyberpunk strategy game *[Syndicate](https://en.wikipedia.org/wiki/Syndicate_\(1993_video_game\))* (and its expansion *[American Revolt](https://en.wikipedia.org/wiki/Syndicate:_American_Revolt)*). Built in C++20, it features hardware-accelerated SDL3 rendering, native audio stream mixing, and a full mission and map editor. ReSyndicated is goaled to eventually supercede the original game with a high resolution, modern, fully open source, multiplayer-enabled, custom mission sharing-enabled, and community owned reimplementation of the game.

<table>
  <tr>
    <td align="center" width="50%">
      <a href="docs/media/game.png"><img src="docs/media/game.png" alt="ReSyndicated Gameplay" width="100%"></a>
      <br><sub><em>ReSyndicated game (click to enlarge)</em></sub>
    </td>
    <td align="center" width="50%">
      <a href="docs/media/editor.png"><img src="docs/media/editor.png" alt="ReSyndicated Mission Editor" width="100%"></a>
      <br><sub><em>ReSyndicated editor (click to enlarge)</em></sub>
    </td>
  </tr>
</table>

The game runs natively on Windows, macOS and Linux. The editor runs natively on Windows and through Wine on macOS and Linux.

**Note:** ReSyndicated currently **requires the original game data files** (art, audio, map, mission assets). However, the long term goal of this project is to fully rebuild the original assets to make ReSyndicated no longer reliant on copyrighted files and to "remaster" the game with modern, high resolution graphics while retaining the original game's aesthetics, gameplay, storyline, and missions.

**Project**: [https://github.com/mork009/resyndicated/](https://github.com/mork009/resyndicated/)<br/>
**Releases**: [https://github.com/mork009/resyndicated/releases/](https://github.com/mork009/resyndicated/releases/)

ReSyndicated is forked off the [FreeSynd](https://freesynd.sourceforge.io/) open source project with heavy modifications and new capabilities.

## Why not just play FreeSynd?

FreeSynd is great and you should 100% support it. This project started as a fork from FreeSynd v0.9 and owes a lot to the authors of FreeSynd. That said, FreeSynd seems to be only getting sporadic updates and is missing substantial parts of gameplay mechanics (particularly NPC / enemy faction behaviors), which makes it fundamentally broken. ReSyndicated is goaled on and very close to 100% replicating original gameplay, with the addition of full map and mission editing and creation. The project has added 100+ commits while more than doubling the size of the codebase.

**Main capabilities & features added in ReSyndicated:**

- Full support for all versions of the original *Syndicate*, including the *American Revolt* expansion, and *Syndicate Plus* (a later release that bundled original *Syndicate* with *American Revolt*). FreeSynd expects a specific version of the original Syndicate and won't start unless you have an exact CRC match on the data files.

- A full editor with ability to create new maps/missions, edit existing ones, including setting mission objectives and properties, and all aspects of NPC behaviors. FreeSynd bundles an "editor" but it isn't an actual editor and only allows basic viewing of sprites, animations, and maps.

- A huge amount of AI logic implemented for NPCs, including routing for individual NPCs, vehicles, and enemy faction AI tactics, replicating complex NPC behaviors in the original game. Without these, missions are fundamentally broken.

- Calibrated weapon attributes and behaviors that mirror original game, including corrected weights, ammo, damage, range, raycasting for proper line-of-sight modeling, animations, and weapon specific behaviors like how wind affects the direction and range of the flamer. Also, added full support for American Revolt-specific items, Air Raid and Clone Shield.

- Calibrated NPC attributes like health, speeds, accuracy, and persuadability that mirror original game.

- Calibrated Intelligence, Perception, Adrenaline (IPA) effects on player's agents and NPCs, including corrections to panic behaviors.

- Improved/corrected pathing for NPCs and player's agents.

- Fixed vehicle pathing in numerous ways, including pedestrian yielding, traffic management & deadlock prevention, smoother transitions at intersections & turns, and transitions from stationary positions.

- Support for all vehicle types and NPC interactions, including full train running cycles with NPC onboarding and offboarding.

- A number of environment fixes, like correcting color palettes for each country.

- Upgraded SDL2 -> SDL3, modernizing the graphics engine.

- Simpler setup, e.g. no need to edit .ini files. Just run the game/editor, select the original game data files path, and you're off.

- New features not available elsewhere, like resizing windows, changing map zoom scale, enabling cheats at any time, and turning on object stats and path overlays.

## Why not just play the original with DOSBox (or the GOG version)?

Playing with DOSBox is the most authentic way to experience the original game, without a doubt. ReSyndicated is complementary to the original game, though the goal is to eventually supercede the original with a high resolution, modern, fully open source, community owned reimplementation of the game. ReSyndicated offers additional capabilities not available in the DOSBox/GOG version of the game, such as a native rendering engine (i.e. not running in a DOS emulator), full map/mission editor, resizing the game window, zooming the map, enabling cheats at any time, turning on object stats / agent paths / tile coordinate overlays, quick launching directly into missions, and playing custom missions created in the editor.

## Where's the git history?

While this project was forked off FreeSynd v0.9, all the work was done offline until ReSyndicated reached a stable release (v1.0.0). During most of that time, the original Syndicate game assets were checked into git along with other private or copyrighted data. These were removed when the author decided to publish the project publicly but, of course, git history retains those files and makes them recoverable unless extra measures are taken to remove them from the history. Cleaning up git history for 100+ commits, some touching hundreds of files and tens of thousands of lines of code changes, would've added a lot of work with little benefit. So instead this project is being published with an initial commit that stacks all the changes that got the project to v1.0.0, and all future commits/releases will be published to the Github repo.

---

## License Information

ReSyndicated is released under the **GNU General Public License, Version 3**.  
See [`LICENSE.md`](LICENSE.md) for full license text and terms.

---

## Documentation Index

* **Changelog & Release Notes**: [`changelog.txt`](changelog.txt).
* **Editor Guide**: [`EDITOR.md`](EDITOR.md).
* **Character Stats & Behaviors**: [`docs/CHARACTERS.md`](docs/CHARACTERS.md).
* **Weapons Specification**: [`docs/WEAPONS.md`](docs/WEAPONS.md).
* **License**: [`LICENSE.md`](LICENSE.md).

---

## Installation & Setup

> **Original Syndicate Game Data Files Required**  
> Due to copyright and license restrictions, ReSyndicated does not distribute original *Syndicate* assets. You must provide a legally acquired copy of the original *Syndicate* game data files. All verions of the original *Syndicate* game, *American Revolt* expansion, and *Syndicate Plus* bundle are fully supported, including the [GOG version](https://www.gog.com/en/game/syndicate).

### Quick Start (Windows)

1. Download and extract the latest `ReSyndicated-<version>-win-x64.zip` [release](https://github.com/mork009/resyndicated/releases/) archive into your desired folder.

2. From your legal copy of the original *Syndicate*, *American Revolt*, or *Syndicate Plus*, copy the `DATA` folder to a destination of your choice (**recommended:** to your ReSyndicated installation directory). Note, the editor will allow you to make irreversible modifications to these files, so make sure you don't use your only copy of these files.

   **Note**: *Syndicate Plus* contains original *Syndicate* and *American Revolt* data files within the *Syndicate Plus* installation: `SYNDICAT\DATA` (*Syndicate*) and `DATADISK\DATA` (*American Revolt*). You can point to either of these directories to activate the missions and weapons/items for either the original game or the expansion.

3. Run the game or editor. At this time, the binaries are unsigned and will display a "Windows protected your PC" warning. This just means Microsoft has not certified the authenticity of the binary. We will attempt to get the binaries signed with Microsoft at a later time. For now, to proceed you have to click "More info" and then "Run anyway". The code is open source and available for anyone to verify it is benign.

4. Upon first run, the game/editor will ask you to select the `DATA` folder from step 2 and will indicate (a) if all the necessary files are present and (b) which version of Syndicate you've pointed to. You can change the `DATA` folder path later via the `File -> Settings...` menu in the game and editor.

### Quick Start (macOS)

1. Download and extract the latest `ReSyndicated-<version>-macos-arm64.zip` [release](https://github.com/mork009/resyndicated/releases/) archive (Apple Silicon `arm64`; Intel Mac users should follow **Building from Source (macOS)** below). Move `ReSyndicated.app` to your desired folder (such as `/Applications`). All required runtime libraries and third-party licenses are bundled inside the release archive — no Homebrew installation is required.

   **Note**: The macOS release archive contains the native `ReSyndicated.app` game only. Because the editor is a Win32 application run through Wine (packaging Wine would add ~233 MB, requires Rosetta 2 on Apple Silicon, and carries separate LGPL-2.1+ runtime licensing), it is intentionally excluded from the macOS archive. You can run it on macOS in either of two ways:

   * **Bring your own Wine (no build required)**: Download `ReSyndicated-<version>-win-x64.zip` from the same [release](https://github.com/mork009/resyndicated/releases/), extract it, and run `wine resynd_editor.exe` using your own Wine installation (e.g., Homebrew Wine or CrossOver; Rosetta 2 required on Apple Silicon).
   * **Self-contained app bundle (from source)**: Build the optional `resynd_editor` target to package Wine 11.21 and the Windows editor into `ReSyndicated Editor.app` (see **Running the editor on macOS** below).

2. From your legal copy of the original *Syndicate*, *American Revolt*, or *Syndicate Plus*, copy the `DATA` folder to a destination of your choice. (*Syndicate Plus* includes both `SYNDICAT/DATA` for original *Syndicate* and `DATADISK/DATA` for *American Revolt*.)

3. Open `ReSyndicated.app`. At this time, the macOS app bundle is ad-hoc signed rather than notarized with an Apple Developer ID, so macOS Gatekeeper will block it on first launch (`"ReSyndicated.app" Not Opened` / `"Apple could not verify..."`). The code is open source and available for anyone to verify. To allow macOS to run it, use either option:

   * **Via System Settings**: Attempt to open `ReSyndicated.app` and click **Done** on the warning dialog. Open **System Settings -> Privacy & Security**, scroll down to **Security**, and click **Open Anyway** next to `ReSyndicated.app` (on older macOS releases, you can also Control-click `ReSyndicated.app` and choose **Open**).

   * **Via Terminal**: Remove the download quarantine attribute from the extracted app bundle before opening it:

     ```sh
     xattr -cr /path/to/ReSyndicated.app
     ```

4. Upon first run, the game will ask you to select the `DATA` folder from step 2 and will validate the files. Your choice is saved in `~/.resynd/resynd.conf`, and you can change it later via **File → Settings…** (`⌘,`).

### Quick Start (Linux)

1. Install the runtime libraries. SDL3 and SDL3_image must be packaged by your distribution (tested on Ubuntu 26.04 and Fedora 44):

   ```sh
   sudo apt install libsdl3-0 libsdl3-image0 libpng16-16t64   # Ubuntu
   sudo dnf install SDL3 SDL3_image libpng                    # Fedora
   ```

2. Download and extract the latest `ReSyndicated-<version>-linux-x86_64.tar.gz` [release](https://github.com/mork009/resyndicated/releases/) archive. It is built on Ubuntu 26.04: if the game doesn't start on another distribution, follow **Building from Source (Linux)** below.

3. Run `./resynd_game` and select the `DATA` folder from your legal copy of the game. The folder picker needs an XDG desktop portal or `zenity`; without them, use `./resynd_game --data /path/to/DATA`. File names can be uppercase or lowercase.

---

### Building from Source (Windows)

#### Prerequisites

* **Operating System**: Windows 10 or Windows 11 (x64)
* **Compiler**: Microsoft Visual Studio 2022+ (Community, Professional, or Enterprise) with the **Desktop development with C++** workload installed
* **Build System**: CMake (v3.28+) and Ninja
* **Package Manager**: Conan 2.x (installed in your Python environment: `pip install conan`)
* **Latest Source Code** archive from https://github.com/mork009/resyndicated/

#### Build Instructions

Run the build script from the repository root:

```cmd
:: Build Debug configuration (default)
build.bat debug

:: Build Release configuration (optimized)
build.bat release

:: Re-run CMake configuration preset
build.bat debug --configure

:: Package release distribution into a standalone ZIP
build.bat package
```

#### Running Unit Tests

Execute the comprehensive Catch2 test suite (`test-engine.exe` and `test-kernel.exe`):

```cmd
:: Run all tests under Debug
test.bat debug

:: Run all tests under Release
test.bat release

:: Run specific test cases by name or tag filter
test.bat debug "PedAction"
test.bat debug "Vehicle"
```

---

### Building from Source (macOS)

With Xcode Command Line Tools and Homebrew installed, run these commands from the repository root.

```sh
brew install cmake ninja sdl3 sdl3_image libpng cli11 utf8cpp tracy catch2

# Build Release (or use `debug` for a Debug build)
./build.sh release
open build/macos-release/game/ReSyndicated.app

# Force CMake reconfigure
./build.sh release --configure
```

On first launch, select the `DATA` folder from your copy of *Syndicate* or *American Revolt*. The game saves this choice in `~/.resynd/resynd.conf`. To change folders later, choose **File → Settings** (⌘,). The **View** menu controls window size, map zoom and fullscreen. **Debug** contains the overlays and cheats.

The app uses the Homebrew runtime libraries installed on the build machine. For command-line options, run `build/macos-release/game/ReSyndicated.app/Contents/MacOS/ReSyndicated --help`. You can also configure directly with `cmake -S . -B build/macos-release -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build/macos-release`.

To run unit tests:

```sh
# Full suite with original game data
RESYND_DATA_DIR="/path/to/DATA" ./test.sh release

# Specific kernel test filter
./test.sh debug "PedAction"

# Without the original game data
./build/macos-release/utils/test/test-utils
./build/macos-release/engine/test/test-engine
./build/macos-release/kernel/test/test-kernel "~[requires-data]"
./build/macos-release/game/test/test-game "~[requires-data]"
```

### Running the editor on macOS

Because the editor is a Win32 application, you can run it on macOS in either of two ways (Apple Silicon requires Rosetta 2: `softwareupdate --install-rosetta` if not already installed):

1. **Prebuilt Windows archive with your own Wine (no build required)**: Download `ReSyndicated-<version>-win-x64.zip` from [Releases](https://github.com/mork009/resyndicated/releases/), extract it, and run `wine resynd_editor.exe` from the extracted folder (the archive includes `resynd_game.exe` for `F5` playtesting and all required DLLs).
2. **Self-contained `ReSyndicated Editor.app` bundle (from source)**: After configuring the macOS build above, build and open the editor target separately:

```sh
cmake --build build/macos-release --target resynd_editor
open "build/macos-release/editor/ReSyndicated Editor.app"
```

This target packages the Windows editor (from the latest release), its matching game for playtesting, and Wine 11.21 in one app. The first build downloads about 233 MB and checks both archives against pinned SHA-256 hashes. [Editor release](https://github.com/mork009/resyndicated/releases/tag/v1.0.0) · [Wine runtime](https://github.com/Gcenx/macOS_Wine_builds/releases/tag/11.21)

On first launch, the editor uses the native game's configured `DATA` folder if available. The editor can overwrite mission files, so choose a working copy for editing (you can change the path later via `File -> Settings...` or `--settings`).

The editor keeps its Windows settings in a dedicated Wine prefix under `~/Library/Application Support/ReSyndicated/EditorWine`. In its file picker, drive `Z:` corresponds to the Mac filesystem. The editor accepts the Windows shortcuts, including Ctrl+S to save and F5 to playtest.

---

### Building from Source (Linux)

#### Prerequisites

A C++20 compiler, CMake (v3.28+), Ninja, Git, and the development packages of SDL3, SDL3_image, libpng, CLI11, utf8cpp and Catch2 (v3):

```sh
# Ubuntu 26.04+
sudo apt install git cmake ninja-build g++ libsdl3-dev libsdl3-image-dev libpng-dev libcli11-dev libutfcpp-dev catch2

# Fedora
sudo dnf install git cmake ninja-build gcc-c++ SDL3-devel SDL3_image-devel libpng-devel cli11-devel utf8cpp-devel catch-devel
```

The first configuration downloads [libADLMIDI](https://github.com/Wohlstand/libADLMIDI) with Git.

#### Build Instructions

Run these commands from the repository root (`build.sh` wraps the `linux-debug` / `linux-release` CMake presets):

```sh
# Build Debug
./build.sh debug

# Build Release
./build.sh release
./build/linux-release/game/resynd_game

# Force CMake reconfigure
./build.sh debug --configure

# Build Release and create a tar.gz archive in build/linux-release/PackageOutput
./build.sh package
```

You can also invoke CMake directly with `cmake --preset linux-release && cmake --build --preset linux-release`.

#### Running Unit Tests

```sh
# Full suite with original game data
RESYND_DATA_DIR="/path/to/DATA" ./test.sh release

# Specific kernel test filter
./test.sh debug "PedAction"

# Without the original game data
./build/linux-release/utils/test/test-utils
./build/linux-release/engine/test/test-engine
./build/linux-release/kernel/test/test-kernel "~[requires-data]"
./build/linux-release/game/test/test-game "~[requires-data]"
```

#### Running the editor on Linux

The editor is a Win32 application. Extract `ReSyndicated-<version>-win-x64.zip` from [Releases](https://github.com/mork009/resyndicated/releases/) and run `wine resynd_editor.exe` with the Wine package of your distribution.

---

## Audio Subsystem

ReSyndicated features a modern, high-fidelity audio engine powered by native SDL3 audio streams:

* **Authentic OPL3 FM Synthesis**: Integrates libADLMIDI with Nuked OPL3 emulation using original Bullfrog Miles Design Audio Interface Library (AIL 2.0) sound bank 19, delivering identical FM music playback to DOS Sound Blaster 16 and AdLib cards.
* **Built-in Creative Voice (.VOC) Decoder**: Directly parses Bullfrog's original 8-bit unsigned `.VOC` audio chunks (types 1, 2, 3, 8, and 9) across `SOUND-0.DAT`, `SOUND-1.DAT`, `ISNDS-0.DAT`, and `ISNDS-1.DAT`, cleanly resampling them to your operating system's native playback sample rate without external mixer dependencies.
* **Multi-Channel Sound Effects**: 32 independent dynamic audio channels with volume scaling for simultaneous weapon fire, explosions, speech clips, vehicle engines, and ambient cues.

---

## Configuration Files & Settings

ReSyndicated stores all persistent settings in a single shared configuration file generated automatically on first launch at `%USERPROFILE%\.resynd\resynd.conf` on Windows or `~/.resynd/resynd.conf` on macOS and Linux (or the directory passed via `--conf`):

* **`[Paths]`** (shared by both `resynd_game` and `resynd_editor`):
  * `data_dir`: User-configured original Syndicate `DATA` directory.
  * `data_signature`: Fast structural hash of verified assets to bypass full validation scans on subsequent startups.
* **`[Game]`** (`resynd_game` settings):
  * `play_intro`: (`true`/`false`) Controls whether intro FLI movies play on startup (default: `true`).
  * `test_data`: (`true`/`false`) Forces deep structural verification of data assets on launch.
  * `language`: Language selector (`0` = OS locale, `1` = French, `2` = Italian, `3` = German, `4` = English).
  * `save_data_dir`: Custom directory path for save game files.
  * `sound_volume`: Global sound effects volume level (`0` to `128`, default: `100`).
  * `music_volume`: Global music volume level (`0` to `128`, default: `100`).
  * `sound_muted`: (`true`/`false`) Whether sound effects start muted (default: `false`).
  * `music_muted`: (`true`/`false`) Whether music starts muted (default: `false`).
  * `time_for_click`: Timeout (ms) to distinguish between click and drag events (default: `80`).
  * `menu_animation_speed`: UI animation speed multiplier (default: `1.5`, set to `1.0` for original speed).
  * `window_width`: Saved game window width in pixels (default: `640`).
  * `window_height`: Saved game window height in pixels (default: `480`).
  * `map_zoom`: Saved map zoom multiplier (`0.5` to `4.0`, default: `1.0`).
* **`[EditorWindow]`**, **`[Loadout]`**, and **`[Playtest]`** (`resynd_editor.exe` window layout and playtest squad/launch settings).

### Saved Games

Saved games are stored in `%USERPROFILE%\.resynd\save\` on Windows or `~/.resynd/save/` on macOS and Linux (or the custom `save_data_dir` configured in `resynd.conf`).

---

## Game - Quick Guide

### Command-Line Options

| Option | Alternative      | Argument   | Description                                                                                   |
|:------ |:---------------- |:----------:|:--------------------------------------------------------------------------------------------- |
| `-h`   | `--help`         | None       | Display command line options and exit.                                                        |
| `-u`   | `--conf`         | `<path>`   | Specify directory path containing `resynd.conf` configuration file.                           |
| `-d`   | `--data`         | `<path>`   | Specify directory path containing original Syndicate data files.                              |
| —      | `--settings`     | None       | Open graphics and data path setup dialog on launch.                                           |
| `-n`   | `--noaudio`      | None       | Disable all sound and music playback.                                                         |
| `-f`   | `--fullscreen`   | None       | Start the game in fullscreen mode.                                                            |
| `-m`   | `--mission`      | `<id>`     | Jump directly to specified campaign mission briefing (1–50).                                  |
| `-c`   | `--cheat`        | `<codes>`  | Enable colon-separated list of active cheat codes at launch.                                  |
| `-w`   | `--window-scale` | `<scale>`  | Set initial window scale factor (1–4) or custom dimensions (e.g. `1280x960`).                 |
| `-z`   | `--map-zoom`     | `<factor>` | Set initial map zoom multiplier (e.g. `1.0`, `1.5`, `2.0`).                                   |
| `-l`   | `--log`          | `<flag>`   | Apply colon-separated logging flags in Debug builds (`ALL`, `GAME`, `GFX`, `SND`).            |
| `-L`   | `--loadout`      | `<path>`   | Specify custom squad weapons and cyberware loadout descriptor file.                           |
| —      | `--show-coords`  | None       | Display isometric tile coordinates in the viewport.                                           |
| —      | `--show-paths`   | None       | Render active agent waypoint and navigation path vectors.                                     |
| —      | `--show-stats`   | None       | Render floating health and loadout badges for all peds and vehicles.                          |
| `-D`   | `--mission-dir`  | `<path>`   | Specify custom directory containing mission triads (`gameXX.dat`, `mapXX.dat`, `missXX.dat`). |

### Main Menu

* `F1` : **Configure Company** (Squad management, weapon armory, research, cybernetic mods)
* `F2` : **Begin Mission** (World map territory selector and tax rate manager)
* `F3` : **Load Custom Mission** (Browse and launch custom mission files)
* `F4` : **Load and Save Game** (Game session management)
* `F5` : **Restart Game**
* `F6` : **Quit Game / Quit to DOS**

### Window Menu Bar

* **File**: `Settings...` (Configure data path and options), `Exit`
* **View -> Size**: Window scaling factors `1x` (640×480), `2x` (1280×960), `3x` (1920×1440), `4x` (2560×1920), `Fullscreen` (`F11`)
* **View -> Zoom**: Map zoom levels from `0.25x` to `4.0x`
* **Audio**:
  * **Sound Volume**: `Increase (+10%)` (`+`), `Decrease (-10%)` (`-`), presets (`100%`, `75%`, `50%`, `25%`, `0%`)
  * `Mute Sound` (`F10`)
  * **Music Volume**: `Increase (+10%)` (`Shift +`), `Decrease (-10%)` (`Shift -`), presets (`100%`, `75%`, `50%`, `25%`, `0%`)
  * `Mute Music` (`F9`)
* **Debug**:
  * `Show Tile Coordinates`, `Show Agent Paths`, `Show Stats`, `Allow Panning While Paused`
  * **Cheats**: `Invulnerability`, `Apply All Campaign Cheats`, `Play Any Mission`, `Add Max Funds ($100M)`, `Unlock All Weapons & Upgrades`, `Equip All V3 Upgrades`, `Equip Top Weapons & Items`
* **Help**: `About`

### Keyboard Shortcuts (Linux)

In addition to the in-window menu bar, menu commands are also available from the keyboard with the left `Alt` key:

| Shortcut                      | Command                                                         |
|:----------------------------- |:--------------------------------------------------------------- |
| `Ctrl + ,`                    | Change the `DATA` folder                                        |
| `Ctrl + Q`                    | Quit                                                            |
| `F11`                         | Toggle fullscreen                                               |
| `Alt + 1` – `4`               | Window size `1x` to `4x`                                        |
| `Alt + Z`                     | Cycle map zoom (`0.5x`, `1x`, `1.5x`, `2x`)                     |
| `Alt + C` / `P` / `S`         | Show tile coordinates / agent paths / stats                     |
| `Alt + O`                     | Allow panning while paused                                      |
| `Alt + H`                     | About and list of shortcuts                                     |
| `Alt + Shift + 1` – `6`       | Campaign cheats, in the order of the **Cheats** menu (excluding Invulnerability) |
| `Alt + Shift + I`             | Invulnerability                                                 |

### Global Audio Controls

* `+` / `-` : Increase / decrease sound effects volume
* `Shift +` / `Shift -` : Increase / decrease music volume
* `F9` : Toggle music mute on/off
* `F10` : Toggle sound effects mute on/off

### In-Game Controls

* `1` – `4` : Select individual agent.
* `0` : Select all agents or toggle leader squad grouping.
* `F1` – `F8` : Toggle items in active squad inventory slots.
* `Ctrl + D` : Trigger emergency self-destruction on selected agent(s) equipped with Chest Mod V2 or V3.
* `P` : Pause / unpause game.
* `Left Click` : Move, target enemy, interact with objects, enter/exit vehicles.
* `Right Click` on inventory slot : Drop weapon or item to the ground.
* `Right Click` on mini-map : Center camera view on clicked coordinates.

### Debug Cheat Codes

Setting Company Name in the game enables the follow cheats (per the original Syndicate game).

* `COOPER TEAM` / `MARKS TEAM` : Grants $100,000,000, unlocks all campaign missions, weapons, and cybernetic modifications.
* `ROB A BANK` : Grants $100,000,000 in credits.
* `DO IT AGAIN` / `JOLLY WOLLY` : Retry mission with current squad equipment; press `C` / `Ctrl+C` to instantly complete the mission.
* `WATCH THE CLOCK` : Accelerates research project progress.

---

## Editor - Quick Guide

For detailed usage information, see the full editor guide: [EDITOR.md](EDITOR.md)

### Command-Line Options

| Option | Alternative    | Argument |
|:------ |:-------------- |:--------:|
| `-h`   | `--help`, `/?` | None     |
| `-m`   | `--mission`    | `<id>`   |
| —      | `--settings`   | None     |

### Key Features

* **Interactive Map Editing**:
  - **Tile Painting**: Pencil tool (`P`) and Box Fill (`B`) for isometric terrain construction, with Select Tile (`V`) and Search (`S`).
  - **Categorized Palette**: Roads, Walls, Slopes, Roofs, and Specials with multi-palette environment support (`HPAL01.DAT` through `HPAL05.DAT`).
  - **Vertical Layer Slicing & 3D Wirebox Column**: Slice view / Z-isolation (`Z`) to isolate specific height layers (`Page Up` / `Page Down`). Interactive hover wiregrid highlights active layers and fades structures below.
  - **Tile Layer Manipulation**: Press `Shift + Page Up` / `Shift + Page Down` (`Shift + [` / `Shift + ]`) to raise or lower selected tiles vertically across Z layers.
* **Entity Management & Tactical Scripting**:
  - **Full Entity Suite**: Pencil tool (`P`), Select Entity (`V`), and Search (`S`) tools to place, select, edit, and search for characters, vehicles, and static objects.
  - **Character Route Tool (`R`)**: Place and manage waypoint routes with sub-tile positioning, walking, vehicle boarding, road driving, automated train station dwelling, unboarding, and looping patrol routes. Automatically tracks vehicle dependencies and prunes orphan passenger routes upon vehicle deletion.
  - **Enemy Faction Properties**: Graphical management of **Global Faction Properties** (enemy cyberware tier `0`–`3`, primary weapon / research scaling, Time Bomb, Persuadertron, AI evaluation cadence, and enemy target filtering) and up to 128 multi-chain **Faction-Specific Tactics** covering every tactic mode (Move/Drive, Follow/Escort, Board/Exit Vehicle, Eliminate Faction, Split/Regroup Squad, Plant Time Bomb, Self-Destruct, Wait / Proximity Trigger, Assassinate/Persuade Target, Destroy Vehicle) with automatic chain validation and save-time prerequisite auto-equipping.
* **Objective Scripting & Mission Properties**:
  - Add, edit, reorder, and configure all objective types: Assassinate, Persuade, Protect, Evacuate, Combat Sweep, Destroy/Use Vehicle.
  - Configure multi-language briefings (`English`, `French`, `Italian`, `German`), intel and enhancement costs, and environment palettes.
* **View Filters & Entity Overlays**:
  - **Entity Filters**: Toggle visibility under `View -> Filters` for Buildings/Structures, Vehicles, Civilians, Police, Guards, Criminals, Agents, and Weapon Drops.
  - **Live Entity Stats Overlay**: Toggle `View -> Show Stats` to display floating badges over entities with entity IDs, health meters, and weapon loadouts.
* **One-Click Playtesting**:
  - Press `F5` to validate mission playability and instantly launch the mission in `resynd_game.exe` using an isolated export directory without modifying base game files.
  - Customize squad loadouts, cybernetic modifications, syndicate identity, and Research Level (for research-scaled enemy weapons) via the Playtest Configuration dialog.

---

## Contact & Bug Reports

To contact the author of ReSyndicated or report bugs, please visit the Github project page at https://github.com/mork009/resyndicated/
