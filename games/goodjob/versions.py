"""The known-good Good Job! dump: identifiers of the player's own files, never the files.

setup.py (next to this) checks a dump against these before anything is built from it; the launcher
(runtime/ui/launcher.mm) runs setup.py. NSO build ids name a build of the code (the recomp's addresses and findings
are for these); SHA-256 of the extracted ExeFS files are the same for every dump of a version.
Good Job! has one version, 1.0.0 (no update was ever released: switch-cheats-db versions/0100B0500FE4E000.json lists
only title version 0, main build id 951D09EECE122A47). Taken from the owner's NSP, 2026-12-04.
"""

TITLE = 'Good Job!'
VERSION = '1.0.0'                # the newest it takes: the texts name it
VERSIONS = ('1.0.0',)            # all it takes
BASE_TITLE_ID = 0x0100B0500FE4E000
UPDATE_TITLE_ID = None           # (no update exists)
UPDATE_VERSION = None
TITLE_VERSIONS = {
    (BASE_TITLE_ID, 0): '1.0.0',
}

BUILD_IDS = {
    '1.0.0': {
        'main': '951d09eece122a479e355a3da8c85e9b',
        'subsdk0': '5a7ada8dd7447c10aa244944f64d0aff17c50539',
        'sdk': 'ad3fdfbd62a5f4b082d385ffe420d4400abb831d',
    },
}

EXEFS_SHA256 = {
    '1.0.0': {
        'main': '6b3db8168d83a4426933d681e0611162fd27fa3b1993ec5f35170ce060e3efb2',
        'main.npdm': '9b77f780eae59db790924c29ae69a5d78e70d413900f491ecb9a7b8b0152bf84',
        'subsdk0': '16f53a607b788aadb95019914a2754206771f74991458bf06a0cff69d53ad83a',
        'sdk': '31ce67e8701584ba812dceeae9b590d7a6ad642bcb5aa74d2fe3ea5c5474250d',
        'rtld': 'a71c5118f08ec8707a6c68754607ad069f5be50fa60cea6d805e0bc2ad4655a5',
    },
}

PROGRAM_NCA_IDS = {}

EXEFS_FILES = ('main', 'subsdk0', 'sdk', 'rtld', 'main.npdm')
ROMFS_MARKERS = ('Data',)  # (top-level folders of its RomFS: Unity's player data)
ROMFS_MIN_FILES = 190  # (203 in 1.0.0)
# IL2CPP's metadata (every C# type and method of main) must be the one main was built with: its hash tells the
# RomFS's version
ROMFS_MARKER = 'Data/Managed/Metadata/global-metadata.dat'
ROMFS_SHA256 = {
    '1.0.0': '176733e2f49227aa2b91711ef2f37c95f0a6728fa6e8e10e4eb9eaa55c1e4478',
}


def version_of_build_id(module, build_id):
    """'1.0.0', or None for a build id of a version not listed (or another game)."""
    for ver, ids in BUILD_IDS.items():
        want = ids.get(module)
        if want and build_id and build_id.startswith(want):
            return ver
    return None


def display_version(title_id, v):
    """A title version by its name ('1.0.0'), or its number for an unknown one ('v65536')."""
    return TITLE_VERSIONS.get((title_id, v), f'v{v}')
