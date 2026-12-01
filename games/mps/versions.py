"""The known-good Mario Party Superstars dumps: identifiers of the player's own files, never the files.

setup.py (next to this) checks a dump against these before anything is built from it; the launcher
(runtime/ui/launcher.mm) runs setup.py. NSO build ids name a build of the code (the recomp's addresses and findings
are for these); SHA-256 of the extracted ExeFS files are the same for every dump of a version.
The recomp takes the game with its update applied: 1.1.1 (the one the console downloads) or 1.1.0. They differ in
main only; subsdk0, subsdk1 and sdk are the same build. 1.1.0 is the owner's dump (2026-11-25, first taken for
1.0.0); 1.1.1's and 1.0.0's main build ids are the public cheat databases' (switch-cheats-db versions/, by title
version: 0 = 1.0.0, 65536 = 1.1.0, 131072 = 1.1.1).
"""

TITLE = 'Mario Party Superstars'
VERSION = '1.1.1'                # the newest it takes: the texts name it
VERSIONS = ('1.1.1', '1.1.0')    # all it takes
BASE_TITLE_ID = 0x01006FE013472000
UPDATE_TITLE_ID = 0x01006FE013472800
UPDATE_VERSION = 131072          # (the NSP path, `make setup`: base + this update; folders take any of VERSIONS)
TITLE_VERSIONS = {
    (BASE_TITLE_ID, 0): '1.0.0',
    (UPDATE_TITLE_ID, 65536): '1.1.0',
    (UPDATE_TITLE_ID, 131072): '1.1.1',
}

_SDKS = {
    'subsdk0': '4dd097b435891c5e0e15a65dbe47124f4d7fd1c1',
    'subsdk1': '507f19d1240d09d00992248e8a0fd77ebd784eb4',
    'sdk': '2d369d9999e3e10e665106f840ffff9bdaa0bb8e',
}
BUILD_IDS = {
    '1.1.1': {'main': '2841e26d7fb8aa1783afd4b6c116d4f9fdf7739f', **_SDKS},
    '1.1.0': {'main': '0413a570bf2b3aa7741c20559ff7b8fa314adbf9', **_SDKS},
    '1.0.0': {'main': '0849177680386645'},  # (known so the message can name it; not taken: its sdks weren't seen)
}

_SDK_SHA256 = {
    'subsdk0': 'c0a7a238688caf191c7c40badcbeac4d037a95ccaed644ce7fe2e63b5f898a13',
    'subsdk1': '67a38fcf89cd13e040a021eb3d157072f38ebf6680a907874c35c7b231b5d4e2',
    'sdk': '1c9f198a91c0bcfee5cf8f5b53fb941895e91334dfb766ce79fc68576797f017',
    'rtld': 'bc175ad9865adb48f9cbe9d7993ddb3367d3771bc06642c87d16ccf4f4dc9ff4',
}
EXEFS_SHA256 = {  # (1.1.1: the owner's base + update NSPs, extracted by setup.py, 2026-11-28)
    '1.1.1': {
        'main': '50222a825c2f655723139f4eeb6f019ce8e7df685e7dcff0403ad148c9fc6fe6',
        'main.npdm': '1633306af17ecd92a5215631f85ed9dc3872a3ab208cd291a264d4edb6b6eac0',
        **_SDK_SHA256,
    },
    '1.1.0': {
        'main': 'be53ba900360245479a1df24c9c8d1a8b5ecb59e1b22d837399efc276ee6821f',
        'main.npdm': '9657b5a34bf62748f27a9fcf8f6332402d6d25ed086c4c46c3f505a20c0af6b4',
        **_SDK_SHA256,
    },
}

PROGRAM_NCA_IDS = {}

EXEFS_FILES = ('main', 'subsdk0', 'subsdk1', 'sdk', 'rtld', 'main.npdm')
ROMFS_MARKERS = ('Archive', 'nro', 'stream')  # (top-level folders of its RomFS)
ROMFS_MIN_FILES = 500  # (814 in 1.0.0)
# The board's code, changed by each update: its NRO build id tells the RomFS's version. A 1.0.0 RomFS (no update's
# layered over it) under a 1.1.x ExeFS crashed a player's game when a board ended: that board code calls a main
# function 1.1.x no longer has.
ROMFS_MARKER = 'nro/NX_Release/hsbd01.nro'
ROMFS_BUILD_IDS = {
    '1.1.1': '489289761bb3174e88b6b617b98c206b0192eb1c',
    '1.1.0': 'b401ec730990fe1907d7d2f64b731e723e4940b1',
}


def version_of_build_id(module, build_id):
    """'1.1.1', or None for a build id of a version not listed (or another game)."""
    for ver, ids in BUILD_IDS.items():
        want = ids.get(module)
        if want and build_id and build_id.startswith(want):
            return ver
    return None


def display_version(title_id, v):
    """A title version by its name ('1.0.0'), or its number for an unknown one ('v65536')."""
    return TITLE_VERSIONS.get((title_id, v), f'v{v}')
