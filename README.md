# Fallout 4 for Switch 2

Fallout 4 running natively on the Nintendo Switch 2 as homebrew.

The game's code is compiled for the Switch's ARM processor from the community decompilation
([f4_decomp](https://github.com/momusdigital/f4_decomp)): no emulator, no JIT. A platform layer stands in for Windows,
Direct3D 11 runs through DXVK on Vulkan. Everything that is data comes from your own copy of the game at start.

**Status:** version 1.1. Playable, work in progress. Saving, sound, controller, mods and settlement
building work. See [CHANGELOG.md](CHANGELOG.md).

You need your own PC copy of the game. This repository contains no game files.

## Setup

### What you need

- A Switch 2 that can run homebrew (hbmenu through kaiHEN).
- An SD card with about 40 GB free (FAT32 or exFAT).
- Your own PC copy of Fallout 4, **version 1.10.163**. The newer "next-gen" versions (1.10.980 and later) do not work.
  The exe must not be encrypted: the Steam file as installed is, and does not work.
- `fo4.nro` and `fo4_options.txt` from a release, or ones you built (see below).

`python3 tools/exe_check.py /path/to/Fallout4.exe` says whether your exe is the right one.

### Install

1. On the SD card, make the folder `switch/fo4/`.
2. Copy these into it:
   - `fo4.nro`
   - `fo4_options.txt` (optional)
   - from your game folder: `Fallout4.exe`, `Fallout4_Default.ini`, `Fallout4.ccc`, `Low.ini`, `Medium.ini`, `High.ini`,
     `Ultra.ini` and the whole `Data` folder
3. You should end up with:

   ```
   sdmc:/switch/fo4/fo4.nro
   sdmc:/switch/fo4/fo4_options.txt
   sdmc:/switch/fo4/Fallout4.exe
   sdmc:/switch/fo4/Fallout4_Default.ini
   sdmc:/switch/fo4/Data/
   ```

A card reader is much faster than USB or FTP for this much data.

### Run

Start hbmenu through kaiHEN **by holding R while starting a game** (hbmenu from the album has too little memory), then
pick **Fallout 4**. Loading takes a while, the first time longest. You can close it from the HOME menu; save first.

### Settings

`sdmc:/switch/fo4/fo4_options.txt`, one `name = value` per line. Every line is optional.

| Option | Meaning |
| --- | --- |
| `resolution = auto` | 900p in handheld, 1080p in the dock; or `720`, `900`, `1080` |
| `fsr = auto` | the picture is enlarged to the screen by AMD FSR 1; `off`, or `3` for FSR 3 (sharper, much slower) |
| `detail = medium` | how far things are drawn: `lean` (fastest), `medium`, `full` |
| `gpu_clock = 1007` | speed of the graphics chip, see [Overclocking](#overclocking-experimental); `1389` or `off` |
| `ram_clock = off` | speed of the memory, see [Overclocking](#overclocking-experimental); `auto`, `3750`, `3200` or `off` |
| `place_in_red = on` | in settlements, things may be placed where they are normally red; `off` for the game's own rules (the file of the release sets `off`) |
| `button_pictures = switch` | needs one file you make yourself, see below; `xbox` for the original pictures |
| `videos = on` | needs files you make yourself, see below; `off` plays none |
| `mods = on` | `off` puts the plugin list aside |
| `effects = off` | a few smoke and glow effects crash the graphics chip and are left out; `on` draws them |

Saves are in `sdmc:/switch/fo4/user/Documents/My Games/Fallout4/Saves/`. To update, replace only `fo4.nro`.

If something goes wrong, `sdmc:/switch/fo4/fo4.log` has the log of the last run, `fo4_old1.log` the one before.

### Overclocking (experimental)

Off unless you turn it on, and at your own risk. In `fo4_options.txt`, change these two lines and start the game again:

```
gpu_clock = 1389
ram_clock = auto
```

| | Without it | With it |
| --- | --- | --- |
| Graphics chip | 1007 MHz, the speed the console uses in the dock | 1389 MHz, the most the console itself offers |
| Memory | what the system gives: 2133 MHz in handheld, 3200 in the dock | the first of 4266, 3750 and 3200 MHz that the console accepts, never more than it says its memory can do |

- **Plug in a charger.** On battery the graphics chip works at about 60 % of its speed.
- The two can be used separately. `ram_clock = 3750` or `3200` sets a lower limit for the memory.
- It gets warmer and the battery empties faster. At 80 °C both go down until the console has cooled down.
- No voltage is touched and nothing is permanent: both end with the game.
- **Memory that is too fast for your console can damage data without a message**: saves, and other files on the SD card
  or in the console. Back up your saves first. If anything odd happens, set `ram_clock = off`.
- Don't use another overclocking tool at the same time.
- `fo4.log` says what the console gave: look for `graphics clock` and `memory clock`.
- Tried on one console, in handheld: the graphics chip for 44 minutes, the memory (3750 MHz) for three and a half.

The processor always runs at 1702 MHz, the most the console offers; there is nothing to set.

### Switch button pictures

The pictures are part of the game's own menu files, so they can't be in the release. Make them from your copy:

```bash
python3 buttons/make.py "/path/to/Data/Fallout4 - Interface.ba2" "Fallout4 - SwitchButtons.ba2"
```

and copy the result to `switch/fo4/Data/`. Without it the Xbox pictures are shown and the buttons work the same.

### Videos

The start video, the film behind the main menu, the intro, the S.P.E.C.I.A.L. films and the endings are Bink 2 videos
(`.bk2`), and there is no Bink 2 decoder for the Switch. The game plays converted copies instead. Without them the videos
are skipped and everything else works. They are the game's films, so they can't be in the release: make them from your
copy, on a PC with Linux.

1. Install what the converter needs (Debian or Ubuntu):

   ```bash
   sudo apt install python3 wine wine64 gcc gcc-mingw-w64-x86-64 pkg-config libavcodec-dev libavutil-dev
   ```

2. In this repository's folder, convert them. The first folder is the one with `Fallout4.exe` in it, the second is where
   the new files go:

   ```bash
   python3 video/convert.py "/path/to/Fallout 4" converted
   ```

   This makes 14 `.f4v` files, 3.3 GB together, and can take an hour or more. If it is stopped, start it again: it goes
   on with the first video that isn't finished. For another language's sound add `--track` and its number (1 is English).
3. Copy the `.f4v` files to `switch/fo4/Data/Video/`, next to the `.bk2` files.

The names must stay as they are (`Intro.f4v` for `Intro.bk2`). To see whether a video was found, look for the lines with
`video:` in `fo4.log`.

### Mods

Put the plugin (`.esp`, `.esm`, `.esl`) and its `.ba2` files into `switch/fo4/Data/` and add a line `*Name.esp` to
`switch/fo4/user/AppData/Local/Fallout4/Plugins.txt`. Loose files (`meshes`, `textures`, `sound` ...) are not read by the
game; pack them first:

```bash
python3 tools/pack_mod.py <folder with the loose files> "<plugin name> - Main.ba2"
```

Mods that need F4SE or contain a `.dll` can't work: those are Windows programs.

### Known issues

- The game's videos are skipped until you convert them (see [Videos](#videos)).
- On battery the graphics chip can run at about half its speed while the console reports the full one. Being looked into.
- A few effects are left out (see `effects`).

## Building from source

Needs a 64-bit Linux with about 16 GB of memory and 30 GB of space, Python 3, git, podman, `clang-19`,
`libclang-19-dev`, `llvm-19-dev`, `lld-19`, `binutils`, `glslc`. On Debian 13:

```bash
sudo apt install python3 git podman clang-19 libclang-19-dev llvm-19-dev lld-19 binutils glslc g++
```

You also need Visual C++ 2012's headers, which f4_decomp's `tools/get_vs2012.py` unpacks from Microsoft's own download.
The folders must sit next to each other:

```
f4_decomp/        git clone https://github.com/momusdigital/f4_decomp
game/             your copy of the game (Fallout4.exe is enough for the build)
msvc/vs2012/      what get_vs2012.py unpacked
fo4Ounce/         this repository
```

Then, in `fo4Ounce`:

```bash
python3 tools/exe_check.py ../game/Fallout4.exe                          # must say: this is the right exe
podman build -t fo4-ounce -f tools/switch2/Containerfile tools/switch2   # once: the Switch toolchain
sh tools/build_all.sh                                                    # everything else, into switch/fo4.nro
```

`build_all.sh` compiles about 270,000 functions; the whole build took 35 minutes with 13 jobs (`JOBS=13`). It
goes on where it stopped when it is started again. Later, `sh tools/nro.sh` alone builds the app again after a change in
`src/` or `switch/`.

| Folder | What is in it |
| --- | --- |
| `src/` | the platform layer: Windows' files, threads, memory, sound, input, exceptions |
| `switch/` | the app itself |
| `fix/` | single functions of the game's source, corrected or changed for this port |
| `tools/` | compile f4_decomp for ARM and turn the result into something the Switch can link |
| `clang/` | changes to clang 19: Visual C++ 2012's class layout and calling rules |
| `dxvk/` | changes to DXVK 3.2.1 |
| `buttons/` | make the Switch button pictures from your own game files |
| `video/` | convert the videos of your own copy of the game |

## Credits

Built on [f4_decomp](https://github.com/momusdigital/f4_decomp), the community decompilation of the game. Full list in
[CREDITS.md](CREDITS.md).

Fallout 4 belongs to its owners: Bethesda Game Studios developed it and Bethesda Softworks published it. This project is
not affiliated with or endorsed by them.

## License

[GPL-3.0](LICENSE), for this project's own code only; see [NOTICE](NOTICE). It grants nothing in the game or its files.
