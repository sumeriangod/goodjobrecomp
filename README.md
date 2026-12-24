# Good Job! Recomp

<p align="center"><a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a></p>

A native Windows port (Linux in testing) of **Good Job!** (1.0.0, title 0100B0500FE4E000), made by **static recompilation**. The game's
AArch64 code (Unity 2018.4 with all of its C# compiled in by IL2CPP) is translated to C ahead of time and compiled for
your machine. A native runtime stands in for the Switch's system services, and the game's graphics run on Vulkan.
Nothing is emulated at run time.

- **Your .nup, your NSP / XCI, or the files you extracted**: setup reads a [.nup](https://github.com/a55uka/nup) (one
  unencrypted file) or an extracted folder with no keys at all, or opens an NSP / XCI with your console's prod.keys
  (it looks for them on your computer); no firmware needed either way
- **Shaders prepared before you play**: setup takes the game's shaders out of its Unity data, and the first start
  compiles them all, so effects don't stutter the first time they appear

> **Made with AI.** Almost all of the code, documentation and tests in this repo were written by AI agents (Claude),
> directed and play-tested by a person. None of it is offered to the upstream projects it builds on, which don't take
> AI-written code.

> **You need your own copy of the game.** This repository contains no code, assets, text, keys or recompiled output
> from Good Job!. You point the program at your own game files, and everything made from them is generated on your
> machine.

## Play it

Download `GoodJobRecomp-windows-x86_64.zip` from the [latest release](https://github.com/sumeriangod/goodjobrecomp/releases/latest)
and unpack it. Then:

1. **Start `goodjobrecomp.exe`.**
2. **Point it at your game files**: a **.nup**, or the **NSP or XCI**, of Good Job! 1.0.0 (its only version) from
   your own copy, or one folder with its extracted **ExeFS and RomFS**. An NSP / XCI is opened with your console's
   **prod.keys**: setup looks for them on your computer, or you choose the file. A .nup or a folder needs no keys, and
   no firmware is needed either way. The version is checked against the known files.
3. **Set up and play.** The first time it lays out your files, takes out the game's shaders and recompiles the game
   code. Then the game starts, and later starts go straight to it.

On Linux, start `./goodjobrecomp` from the Linux package instead: see [Linux and Steam Deck](#linux-and-steam-deck).

**If something goes wrong,** attach `goodjobrecomp.log`, next to `goodjobrecomp.exe`. After a crash, the next start
keeps the crashed session's log as `goodjobrecomp.previous.log`: attach that one.

## Local co-op

Good Job! has a two-player mode on one screen. Choosing it with fewer controllers connected than it needs opens
**Connect controllers**, which shows who is connected and waits:

- **Two controllers**: connect the second one. Each controller is a player.
- **Keyboard and one controller**: tick **"Controllers start at player 2"** there (also in the menu, F1 or Esc,
  under Controls). The keyboard is then player 1 and the controller player 2.

Then press Continue (Enter, Start or A). "Continue with 1 player" goes on anyway, and the game plays co-op as a single
player. With that option on, the game counts both players connected in every mode, so for playing alone turn it off.

## Controls

A controller works out of the box (Nintendo layout by position). On the keyboard:

| Keys | Switch button |
|---|---|
| WASD | left stick |
| numpad 8 / 4 / 5 / 6 | right stick |
| arrow keys | D-pad |
| K / J / L / I | A / B / X / Y |
| Q / E | L / R |
| 1 / 3 | ZL / ZR |
| F / numpad 0 | left / right stick click |
| Enter / Backspace | + / − |
| F1 or Esc | settings menu |
| F11 | full screen |

The keys can be changed in the menu, under Controls.

## Troubleshooting

- **"vulkan-1.dll was not found", or "needs a graphics driver with Vulkan 1.3".** The game draws with Vulkan, which
  comes with your graphics driver. Install the latest driver from [NVIDIA](https://www.nvidia.com/drivers) or
  [AMD](https://www.amd.com/support). Remote Desktop and most virtual machines have no Vulkan driver: start the game
  on the PC itself.
- **Intel graphics aren't supported**, neither Arc cards nor the graphics built into Intel processors. MPS Recomp,
  which shares this project's graphics code, crashes on an Intel Arc as it starts, and Good Job! hasn't been tried on
  one. A laptop that also has an NVIDIA or AMD GPU uses that one by itself.
- **Setup says prod.keys doesn't open the game.** The keys must be dumped from your own console with a current
  Lockpick_RCM. Or extract the game's ExeFS and RomFS yourself and choose that folder: it needs no keys.
- **Setup says the file is compressed (NSZ / XCZ).** Decompress it to an NSP / XCI first.
- **Setup says the game files are "version unknown" (with a build id).** They aren't Good Job! 1.0.0: report it with
  the build id the message shows.
- **It runs at 30 fps.** That is the game's own frame rate on the Switch. For 60: F1 > Video > Frame rate (it changes
  right away).
- **Anything else:** look at `goodjobrecomp.log` (and `goodjobrecomp.previous.log` after a crash).

## Status

**Early development.** Windows; Linux in testing.

| Feature | Status |
|---|---|
| Title, intro, the game itself | Starts and plays; not played through yet |
| Local co-op | Starts with two players, each one moving their own character (see [Local co-op](#local-co-op)); not played through yet |
| Frame rate | 30 fps, as on the Switch, or 60: both tried; the physics runs 60 times a second at both |
| Graphics cards | NVIDIA and AMD. Intel isn't supported (see [Troubleshooting](#troubleshooting)) |
| Linux (x86-64) | Builds; setup and the game code recompile work on a clean Ubuntu 24.04; the first level played in a VirtualBox VM (software Vulkan, 11 fps). Not tested on a real Linux PC |
| Steam Deck | Not tested: see [Linux and Steam Deck](#linux-and-steam-deck) |
| macOS, Android | The code paths come from the upstream projects; not built or tested for this game |

## Linux and Steam Deck

The Linux package (`GoodJobRecomp-linux-x86_64.tar.gz`, in the [latest release](https://github.com/sumeriangod/goodjobrecomp/releases/latest)) works like the Windows one:
unpack it, start `./goodjobrecomp`, point it at your .nup, NSP / XCI or extracted folder. SDL3, shaderc and hactool come
with it. It needs an NVIDIA or AMD GPU with a **Vulkan 1.3 driver** (Intel isn't supported) and **glibc 2.38 or
newer** (Ubuntu 24.04, Debian 13, Fedora 39, Arch or newer). Your saves, settings, set-up files and `goodjobrecomp.log` are in `~/.local/share/goodjobrecomp`.

**What has been tested:** on a clean Ubuntu 24.04, setup and the recompile of the game code (26 minutes, once); in a
VirtualBox VM with Ubuntu 24.04, the game started and its first level played. A VM has no real Vulkan, so it ran on
Mesa's software driver at 11 fps: the speed on a real Linux PC is **not tested yet**.

**Steam Deck: not tested.** On paper it should work, but nobody has tried it:

- its CPU (Zen 2) has AVX2, which the faster build of the game code uses;
- its GPU is AMD, with Mesa's RADV Vulkan 1.3 driver. The runtime this project shares with MPS Recomp runs on Radeon
  GPUs on Windows, but RADV is a different driver, so only a real test will tell;
- Steam presents the Deck's controls as an Xbox-style controller, which the game reads;
- SteamOS has to provide glibc 2.38 or newer: recent versions should, not checked;
- the first start recompiles the game code there: about 4 GB of free space, probably the best part of an hour, once;
- the screen is 16:10, so the 16:9 picture gets bars.

Start it from Desktop Mode. If you try it, a report with `goodjobrecomp.log` is welcome.

## How it works

1. **Recompile.** The recompiler (`tools/`, Python) reads the game's executable from your files and translates every
   function to C.
2. **Build.** That C is compiled together with the runtime (`runtime/`, C, C++ and Objective-C), which implements the
   Switch's kernel, system services, audio, input and the NVN graphics API on Vulkan.
3. **Play.** The result is an ordinary native program that loads the game's assets straight from your files.

`games/goodjob/` holds what is specific to this game: its identity, the known 1.0.0 files, setup, the shader
extraction from its Unity data, the HLE list and the launcher's text.

## Building

### What you need

- WSL (Ubuntu) or Linux, with `make`, `curl` and Python 3.12 or newer: everything is cross-compiled with zig
- Free disk space: about 1 GB for the package, about 4 GB for the development build (the game code's C and objects)
- No game files for the package: its setup screen takes them on the player's machine. Only the development build
  below reads them: the **ExeFS and RomFS of Good Job! 1.0.0**, extracted in one folder

### Windows package (cross-built from WSL / Linux)

```sh
tools/fetch_zig.sh && tools/fetch_deps.sh windows-x86_64                 # once: zig, SDL3 and shaderc for Windows
make TARGET=windows-x86_64 DEPS=build/deps-windows-x86_64 package       # dist/GoodJobRecomp-windows-x86_64.zip
```

That zip is what [Play it](#play-it) starts from: the program with its setup screen, Python, the recompiler, zig and
hactool. Nothing of the game goes in.

**Development build** from your extracted files, in the checkout:

```sh
make venv && make TARGET=windows-x86_64 DEPS=build/deps-windows-x86_64 goodjob DUMP=<folder with exefs/ and romfs/>
```

Then copy `SDL3.dll`, `libshaderc_shared.dll` and `libiconv-2.dll` from `build/deps-windows-x86_64/bin` next to
`build/goodjob-windows-x86_64/goodjobrecomp.exe`. A checkout started in a folder that has `extracted/` (as
`private/goodjob`) uses that folder as its data folder.

### Linux package (cross-built from WSL / Linux)

```sh
tools/fetch_zig.sh && tools/fetch_deps.sh linux-x86_64   # once, on Debian 13 or Ubuntu 25.04+: zig; SDL3, Vulkan and shaderc from its -dev packages
make TARGET=linux-x86_64 DEPS=build/deps-linux-x86_64 package   # dist/GoodJobRecomp-linux-x86_64.tar.gz
```

The package step also fetches the package's own Python and zig, and builds hactool from its pinned source
(`tools/fetch_hactool.sh`). Nothing of the game goes in: the player's machine recompiles it on first start.

## Repository layout

| Path | Contents |
|---|---|
| `runtime/` | the kernel, IPC, system services, HLE, NVN on Vulkan / Metal, the setup screen and the overlay menu |
| `tools/` | the recompiler and the packaging scripts |
| `games/goodjob/` | what is specific to Good Job! |
| `third_party/` | libraries with their own licenses |
| `scripts/` | the checks for proprietary files |
| `docs/branding/` | the program's icon (`tools/app_icon.py` draws it) |

## Contributing

```sh
scripts/install-hooks.sh     # pre-commit check that blocks proprietary files
```

Never commit game files or anything generated from them. Generated output stays in the gitignored `private/`,
`generated/`, `build/` and `dist/`. `scripts/check_no_proprietary.py` runs in the pre-commit hook to enforce this.

## Legal

This is an unofficial fan project, not affiliated with or endorsed by Nintendo or Paladin Studios. Good Job! and
related names are trademarks of Nintendo. No Nintendo code or assets are distributed here. You need a legally
obtained copy of the game, and you build everything from it yourself.

## License

Good Job! Recomp is licensed under the [GNU General Public License v3.0 or later](LICENSE).

It includes code under other licenses, which keep their own terms:

- it is derived from [MPS Recomp](https://github.com/sumeriangod/mpsrecomp), itself derived from
  [SMM2 Recomp](https://github.com/smm2recomp/smm2recomp) (GPL-3.0-or-later), whose recompiler started as a fork of
  [LAS Recomp](https://github.com/peiikai/LASRecomp) (MIT, [LICENSE-LASRecomp](LICENSE-LASRecomp))
- its Unity support comes from the [Graveyard Keeper recomp](https://github.com/nydal91/graveyardkeeper2recomp)
  (MIT, [LICENSE-SavageWind](LICENSE-SavageWind))
- the third-party libraries in `third_party/` each have their own license file (Dear ImGui, SMAA, bcdec, Mbed TLS and
  others)

[UPSTREAM.md](UPSTREAM.md) lists each upstream project and its license.

The license covers this project's own code only. It grants no rights to Nintendo's games, code or assets, or to
anything generated from your files.
