# Sourced by tools/package.sh (Windows, Linux) and tools/bundle_macos.sh (the .app): what every player package holds
# besides the runtime itself, in <dest> (the package folder, or the .app's Contents/Resources). Nothing from the game:
# the setup screen (runtime/ui/launcher.mm) makes everything game-specific on the player's machine from their own dump.
#   python/        a Python 3.12 of its own, with capstone, unicorn and lz4 (tools/fetch_python.sh)
#   tools/         the recompiler (gen.py, gen_nros.py and their modules) and the game's setup script (setup.py,
#                  versions.py: the known build ids and hashes)
#   gamelib-src/   the headers the game code is compiled against, its entry file, the HLE list
#   zig/           the compiler the game code is built with (tools/fetch_zig.sh)
#   licenses/      third-party licenses; THIRD-PARTY.txt says which is which
# usage: stage_common <dest> <target> <zig target>   (target: windows-x86_64 | linux-x86_64 | linux-aarch64 | macos-aarch64 | macos-x86_64)
stage_common() {
    local dest=$1 target=$2 zt=$3
    mkdir -p "$dest/tools/games/goodjob" "$dest/gamelib-src" "$dest/licenses"
    # Python
    [ -d "build/python-$target" ] || tools/fetch_python.sh "$target"
    cp -R "build/python-$target" "$dest/python"
    find "$dest/python" -name '__pycache__' -type d -prune -exec rm -rf {} +
    # the recompiler and the setup scripts
    cp tools/gen.py tools/lifter.py tools/analyze.py tools/nso.py tools/passes.py tools/patches.py tools/simd_c.py tools/gen_nros.py "$dest/tools/"
    cp games/goodjob/setup.py games/goodjob/versions.py games/goodjob/unity_shaders.py "$dest/tools/games/goodjob/"
    # hactool: setup.py opens the player's NSP / XCI with it and their prod.keys (Windows: the official release; Linux:
    # built from its source; none for macOS yet: tools/fetch_hactool.sh)
    case "$target" in windows-*|linux-*)
        local hx=hactool$(case "$target" in windows-*) echo .exe ;; esac)
        [ -f "build/hactool-$target/$hx" ] || tools/fetch_hactool.sh "$target"
        mkdir -p "$dest/hactool"
        cp "build/hactool-$target/$hx" "$dest/hactool/"
        cp "build/hactool-$target/LICENSE" "$dest/licenses/LICENSE-hactool.txt" ;;
    esac
    # what the game code is compiled against (the same files GAMELIB_ID hashes)
    cp runtime/cpu.h runtime/simd.h runtime/simd_fp.h runtime/gamelib.h runtime/game.h tools/gamelib_entry.c "$dest/gamelib-src/"
    cp games/goodjob/hle_symbols.txt "$dest/gamelib-src/hle_symbols.txt"
    if [ -f games/goodjob/patches.py ]; then cp games/goodjob/patches.py "$dest/gamelib-src/patches.py"; fi
    # the compiler
    [ -d "build/zig-$zt" ] || ZIG_TARGET=$zt ZIG_OUT="build/zig-$zt" tools/fetch_zig.sh
    cp -R "build/zig-$zt" "$dest/zig"
    cp recomplauncher.json "$dest/"  # (Recomp Launcher's manifest: at the top of the repo and of the package)
    # licenses
    cp LICENSE "$dest/licenses/LICENSE-GPL-3.0.txt"
    cp LICENSE-LASRecomp "$dest/licenses/LICENSE-LASRecomp.txt"
    cp third_party/imgui/LICENSE.txt "$dest/licenses/LICENSE-imgui.txt"
    cp third_party/smaa/LICENSE.txt "$dest/licenses/LICENSE-smaa.txt" 2>/dev/null || true
    cp third_party/zstd/LICENSE "$dest/licenses/LICENSE-zstd.txt"
    cp third_party/bcdec/LICENSE "$dest/licenses/LICENSE-bcdec.txt"
    cp third_party/mbedtls/LICENSE "$dest/licenses/Apache-2.0.txt"
    cp LICENSE-Ryujinx "$dest/licenses/LICENSE-Ryujinx.txt"
    cp third_party/fonts/PressStart2P/OFL.txt "$dest/licenses/OFL-PressStart2P.txt"
    {
        echo "This program: GPL-3.0-or-later, licenses/LICENSE-GPL-3.0.txt (source: its repository). Third-party components and their licenses:"
        echo
        echo "- LAS Recomp (the recompiler and runtime SMM2 Recomp, and so this, is forked from): MIT, licenses/LICENSE-LASRecomp.txt"
        echo "- Dear ImGui (the setup screen and the overlay menu): MIT, licenses/LICENSE-imgui.txt"
        echo "- SMAA (built in): MIT-style, licenses/LICENSE-smaa.txt"
        echo "- Mbed TLS 3.6 (built in: the game's TLS client): Apache-2.0, licenses/Apache-2.0.txt"
        echo "- Zstandard (built in: the shader cache, .nup files): BSD-3-Clause, licenses/LICENSE-zstd.txt"
        echo "- bcdec (built in: BC texture decoding where the GPU lacks it): MIT / Unlicense, licenses/LICENSE-bcdec.txt"
        echo "- Ryujinx (parts of the runtime follow or port it: audio, shader decoding, some system services): MIT, licenses/LICENSE-Ryujinx.txt"
        echo "- Press Start 2P (built in: the overlay menu's NES theme font): SIL Open Font License 1.1, licenses/OFL-PressStart2P.txt"
        case "$target" in windows-*|linux-*)
            echo "- hactool 1.4.0 (hactool/, opens your NSP / XCI with your prod.keys): ISC, licenses/LICENSE-hactool.txt"
            echo "  (source: https://github.com/SciresM/hactool$(case "$target" in linux-*) echo '; built from it, unmodified' ;; esac))" ;;
        esac
        echo "- zig (zig/, the compiler the game code is built with): MIT, zig/LICENSE; its clang / lld: Apache-2.0 with"
        echo "  LLVM exception (licenses/Apache-2.0.txt)"
        echo "- Python 3.12 (python/, python-build-standalone): PSF License and its components' own: python/README-LICENSES.txt"
        echo "- capstone (BSD-3-Clause), unicorn (GPL-2.0; source: https://github.com/unicorn-engine/unicorn) and lz4"
        echo "  (BSD-3-Clause), the game code generator's Python packages: python/.../site-packages/*.dist-info"
        case "$target" in
        windows-*)
            echo "- SDL3 (SDL3.dll): zlib license, https://github.com/libsdl-org/SDL/blob/main/LICENSE.txt"
            echo "- shaderc, glslang, SPIRV-Tools (libshaderc_shared.dll): Apache-2.0 / BSD-3-Clause, licenses/Apache-2.0.txt"
            echo "- libiconv (libiconv-2.dll, used by SDL3): LGPL-2.1, an unmodified MSYS2 build (source: https://www.gnu.org/software/libiconv/)" ;;
        linux-*)
            echo "- shaderc, glslang, SPIRV-Tools (lib/libshaderc.so.1, a Debian / Ubuntu build): Apache-2.0 / BSD-3-Clause, licenses/Apache-2.0.txt"
            echo "- SDL3 (lib/libSDL3.so.0): zlib license, licenses/LICENSE-SDL3.txt"
            echo "- The Vulkan loader comes from your distribution (not included)" ;;
        macos-*)
            echo "- SDL3 (Contents/Frameworks/libSDL3.0.dylib): zlib license, licenses/LICENSE-SDL3.txt" ;;
        esac
    } > "$dest/THIRD-PARTY.txt"
}

# The player's README.txt. usage: write_readme <file> <target> <version>
write_readme() {
    local f=$1 target=$2 ver=$3 run data
    case "$target" in
        windows-*) run='goodjobrecomp.exe' data='this folder (keep it somewhere you can write to, e.g. Documents - not Program Files)' ;;
        linux-*)   run='./goodjobrecomp' data='~/.local/share/goodjobrecomp' ;;
        macos-*)   run='Good Job!.app' data='~/Library/Application Support/org.local.goodjobrecomp' ;;
    esac
    cat > "$f" <<EOF
Good Job! (recompiled) $ver ($target)

Good Job! 1.0.0, recompiled for your computer from YOUR OWN game. Nothing of the game is in this download: you bring
your extracted game files, and the setup screen prepares everything from them, on your machine.

1. Start $run.
$(case "$target" in
         windows-*|linux-*) echo "2. The setup screen asks for your game (1.0.0, its only version): a .nup or a folder with its extracted
   ExeFS and RomFS (no keys needed), or its NSP or XCI, opened with your console's prod.keys (looked for on this
   computer). No firmware is needed." ;;
         *) echo "2. The setup screen asks for your game (1.0.0, its only version): a .nup, or a folder with its extracted ExeFS and
   RomFS. NSP / XCI files aren't read here yet: no keys or firmware are needed." ;;
       esac)
3. Press "Set up and play". The first time it checks your files against the known version, lays them out, takes out
   the game's shaders and recompiles the game code, then the game starts. Later starts go straight to the game.
   The overlay menu (F1 / Esc) > Game files brings the setup back.

Your saves, settings, the set-up game files and the logs are in $data.

Keys: WASD stick, arrows d-pad, K/J/L/I = A/B/X/Y, Q/E = L/R, 1/3 = ZL/ZR, Enter = +, Backspace = -, F1 menu.
Controllers work through SDL.

Local co-op: with fewer controllers than it needs, choosing co-op opens "Connect controllers". Connect a second
controller (each one is a player), or tick "Controllers start at player 2" there so the keyboard is player 1 and the
controller player 2; then Continue. For playing alone, turn that option off again (menu F1 > Controls).
EOF
    case "$target" in
        linux-*) cat >> "$f" <<EOF

Linux needs an NVIDIA or AMD GPU with a Vulkan 1.3 driver from your distribution (e.g. sudo apt install
mesa-vulkan-drivers) and glibc 2.38 or newer (Ubuntu 24.04, Debian 13, Fedora 39, Arch or newer; SDL3 comes with this
package). x86-64 needs a CPU with x86-64-v2 (AVX2 used when available). Intel graphics aren't supported.
EOF
        ;;
        windows-*) cat >> "$f" <<EOF

Windows 10 / 11, 64-bit, a CPU with x86-64-v2 (AVX2 used when available) and an NVIDIA or AMD graphics card with a
Vulkan 1.3 driver. Intel graphics aren't supported.
EOF
        ;;
        macos-*) cat >> "$f" <<EOF

macOS 15 or newer, on Apple silicon or Intel (x86-64). The app isn't notarized: the first time, right-click it and choose Open (macOS
then checks the whole app once, which can take a few minutes). If
macOS still refuses it or the recompiler ("zig", "python3") is blocked, run once in Terminal:
    xattr -dr com.apple.quarantine "/path/to/Good Job!.app"
EOF
        ;;
    esac
    cat >> "$f" <<EOF

Help and the source: this project's repository (README.md).
EOF
    case "$target" in windows-*) sed -i.bak 's/$/\r/' "$f" && rm -f "$f.bak" ;; esac
}
