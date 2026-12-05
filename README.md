# Good Job! Recomp

A native Windows port of **Good Job!** (1.0.0, title 0100B0500FE4E000), made by **static recompilation**. The game's
AArch64 code (Unity 2018.4 with all of its C# compiled in by IL2CPP) is translated to C ahead of time and compiled for
your machine. A native runtime stands in for the Switch's system services, and the game's graphics run on Vulkan.
Nothing is emulated at run time.

- **No keys or firmware needed**: setup reads the game files you extracted yourself
- **Shaders prepared before you play**: setup takes the game's shaders out of its Unity data, and the first start
  compiles them all, so effects don't stutter the first time they appear

> **Made with AI.** Almost all of the code, documentation and tests in this repo were written by AI agents (Claude),
> directed and play-tested by a person. None of it is offered to the upstream projects it builds on, which don't take
> AI-written code.

> **You need your own copy of the game.** This repository contains no code, assets, text, keys or recompiled output
> from Good Job!. You point the program at your own extracted game files, and everything made from them is generated
> on your machine.

## Play it

There is no release yet: build it from source (see [Building](#building)). Then:

1. **Start `goodjobrecomp.exe`.**
2. **Point it at your game files**: one folder with the **ExeFS and RomFS** of Good Job! 1.0.0 (its only version),
   extracted from your own copy. NSP and XCI files aren't read, so no keys or firmware are needed. The version is
   checked against the known files.
3. **Set up and play.** The first time it lays out your files, takes out the game's shaders and recompiles the game
   code. Then the game starts, and later starts go straight to it.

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
  comes with your graphics driver. Install the latest driver from [NVIDIA](https://www.nvidia.com/drivers),
  [AMD](https://www.amd.com/support) or [Intel](https://www.intel.com/support). Remote Desktop and most virtual
  machines have no Vulkan driver: start the game on the PC itself.
- **Setup says "a packed game".** It reads extracted folders only: extract the game's ExeFS and RomFS into one folder
  and choose that folder.
- **Setup says the game files are "version unknown" (with a build id).** They aren't Good Job! 1.0.0: report it with
  the build id the message shows.
- **It runs at 30 fps.** That is the game's own frame rate on the Switch. For 60: F1 > Video > Frame rate, then
  Quit > Restart the Game (the game's physics runs 60 times a second too, set as the game starts).
- **Anything else:** look at `goodjobrecomp.log` (and `goodjobrecomp.previous.log` after a crash).

## Status

**Early development.** Windows only for now.

| Feature | Status |
|---|---|
| Title, intro, the game itself | Starts and plays; not played through yet |
| Local co-op | See [Local co-op](#local-co-op); not tested yet |
| Frame rate | 30 fps, as on the Switch, or 60 (physics too); not played through at 60 yet |
| macOS, Linux, Android | The code paths come from the upstream projects; not built or tested for this game |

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

- Your extracted game files: the **ExeFS and RomFS of Good Job! 1.0.0**, in one folder
- WSL (Ubuntu) or Linux, with `make`, `curl` and Python 3.12 or newer: the runtime is cross-compiled for Windows
  with zig
- About 3 GB of free disk space

### Windows (cross-built from WSL / Linux)

```sh
tools/fetch_zig.sh && tools/fetch_deps.sh windows-x86_64                 # once: zig, SDL3 and shaderc for Windows
make venv && make goodjob DUMP=<folder with exefs/ and romfs/>          # setup + gen + build from your files
```

Then copy `SDL3.dll`, `libshaderc_shared.dll` and `libiconv-2.dll` from `build/deps-windows-x86_64/bin` next to
`build/goodjob-windows-x86_64/goodjobrecomp.exe`. A checkout started in a folder that has `extracted/` (as
`private/goodjob`) uses that folder as its data folder.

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
