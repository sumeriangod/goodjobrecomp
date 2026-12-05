# Good Job! (title 0100B0500FE4E000), version 1.0.0 (its only one): what the shared Makefile needs to know.
# A Unity 2018.4.14f1 game (IL2CPP: all of its C# compiled into main), NVN, FMOD, nnSdk 9.3.1.
GAME_ID        := goodjob
GAME_TITLE     := Good Job!
GAME_MOBILE_TITLE := Good Job!
GAME_BUNDLE_ID := org.local.goodjobrecomp
GAME_TITLE_ID  := 0x0100B0500FE4E000
GAME_DISPLAY_VERSION := 1.0.0
# No movie playback: subsdk0 (the SDK's multimedia player) is linked in by Unity, but the RomFS has no video files
GAME_MOVIES    := 0
# No frame pacing through the GPU counters (SMM2's 30 fps switch), and the counters frozen as for MPS: a game that reads
# them for a dynamic resolution must not see our command translation as GPU time (shortcut: no real GPU times; measure
# them if Unity's dynamic resolution turns out to be on)
GAME_PACE      := 0
GAME_COUNTER   := frozen
# The console's load order: main, the subsdk, sdk (module i at MODULE_BASE(i), runtime/gamelib.h); no NROs
GAME_MODULES   := main subsdk0 sdk

GAME_SRC       := $(wildcard games/goodjob/*.c)
# Guest symbols replaced by host code before recompiling (one mangled name per line; empty: none)
GAME_HLE       := games/goodjob/hle_symbols.txt
GAME_PATCHES   := games/goodjob/patches.py
GAME_PATCH_DEPS :=

# Your own game, extracted (a folder with exefs/ and romfs/ of 1.0.0): `make goodjob DUMP=<that folder>` (or
# `make setup`) checks it and lays it out in $(GAMEFILES); `make gen` reads $(GAMEFILES)
DUMP           ?= $(HOME)/goodjob-extracted
SETUP_ARGS     ?= --source "$(DUMP)"
