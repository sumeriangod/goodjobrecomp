#!/bin/bash
# hactool (SciresM, ISC) for the player package: games/goodjob/setup.py opens the player's own NSP / XCI with it and
# their prod.keys (runtime/ui/launcher.mm and runtime/prepare.c find it as hactool/hactool[.exe] next to the program).
# Into build/hactool-<target>/: the executable and its license.
#   windows-x86_64          the pinned official release, its archive's hash checked
#   linux-x86_64 / -aarch64 built from the pinned 1.4.0 source (its archive's hash checked) with build/zig against
#                           glibc 2.17, so it runs on any Linux of the last ten years (musl won't do: main.c steps a
#                           FILE pointer, which musl's incomplete FILE refuses)
# HACTOOL_ZIP=<file> / HACTOOL_SRC=<file>: that copy of the release / source archive instead of downloading it.
# usage: tools/fetch_hactool.sh <target>   (no hactool for macOS yet: that package goes without it, folders only)
set -euo pipefail
cd "$(dirname "$0")/.."
TARGET=$1
VER=1.4.0
DL=build/hactool-dl
OUT=build/hactool-$TARGET
mkdir -p "$DL"
sha() { (shasum -a 256 2>/dev/null || sha256sum) < "$1" | cut -d' ' -f1; }
case "$TARGET" in
windows-x86_64)
    NAME=hactool-$VER-win.zip SHA=36e9a221c8a7949c86ada9388eb703c90663aedfe9f65b6032429614c5e1abe8
    ZIP=${HACTOOL_ZIP:-$DL/$NAME}
    [ -f "$ZIP" ] || curl -fL --proto '=https' -o "$ZIP" "https://github.com/SciresM/hactool/releases/download/$VER/$NAME"
    [ "$(sha "$ZIP")" = "$SHA" ] || { echo "$ZIP: sha256 $(sha "$ZIP"), expected $SHA"; exit 1; }
    rm -rf "$OUT" && mkdir -p "$OUT"
    unzip -q "$ZIP" hactool.exe -d "$OUT"
    curl -fsSL --proto '=https' -o "$OUT/LICENSE" "https://raw.githubusercontent.com/SciresM/hactool/$VER/LICENSE" ;;
linux-x86_64|linux-aarch64)
    SHA=1373c98ef8c58da42cb1e81b361283955caad0e1b8b5ad389b0ee49b7a21da43
    SRC=${HACTOOL_SRC:-$DL/hactool-$VER-src.tar.gz}
    [ -f "$SRC" ] || curl -fL --proto '=https' -o "$SRC" "https://github.com/SciresM/hactool/archive/refs/tags/$VER.tar.gz"
    [ "$(sha "$SRC")" = "$SHA" ] || { echo "$SRC: sha256 $(sha "$SRC"), expected $SHA"; exit 1; }
    ZIG=$(pwd)/$(ls build/zig/zig 2>/dev/null || { echo "build/zig/zig is missing: tools/fetch_zig.sh" >&2; exit 1; })
    W=$DL/src-$TARGET
    rm -rf "$W" && mkdir -p "$W"
    tar -xzf "$SRC" -C "$W" --strip-components 1
    rm -rf "$OUT" && mkdir -p "$OUT"
    # (its Makefile's sources and flags; mbedtls 2 from its own tree, compiled in. Old C: today's clang errors made
    # warnings again)
    (cd "$W" && "$ZIG" cc -target "${TARGET#*-}-linux-gnu.2.17" -O2 -s -std=gnu11 -w \
        -Wno-error=implicit-function-declaration -Wno-error=int-conversion -Wno-error=incompatible-pointer-types \
        -D_BSD_SOURCE -D_POSIX_SOURCE -D_POSIX_C_SOURCE=200112L -D_DEFAULT_SOURCE -D_FILE_OFFSET_BITS=64 \
        -I mbedtls/include -o hactool \
        save.c sha.c aes.c extkeys.c rsa.c npdm.c bktr.c kip.c packages.c pki.c pfs0.c hfs0.c nca0_romfs.c romfs.c \
        utils.c nax0.c nso.c lz4.c nca.c xci.c main.c filepath.c ConvertUTF.c cJSON.c mbedtls/library/*.c)
    cp "$W/hactool" "$W/LICENSE" "$OUT/"
    rm -rf "$W" ;;
*) echo "tools/fetch_hactool.sh: no hactool for $TARGET (the package goes without it)"; exit 0 ;;
esac
grep -q "ISC" "$OUT/LICENSE" || grep -qi "permission to use, copy, modify" "$OUT/LICENSE" ||
    { echo "$OUT/LICENSE: not hactool's ISC license"; exit 1; }
echo "$OUT: hactool $VER"
