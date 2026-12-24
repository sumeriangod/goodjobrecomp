// <exe> --unzstd: unpacks zstd frames, for games/<game>/setup.py: a .nup keeps its files compressed, and the Python
// that comes with the program has no zstd of its own (this one: runtime/zstd_lib.h). On stdin, for each frame, a line
// "<stored size> <unpacked size>" and then the frame; the answer on stdout is a line "ok" and then the unpacked bytes,
// or "failed".
#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif

#include "zstd_lib.h"

int unzstd_cli(void) {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    char line[64];
    bool ok = true;
    while (ok && fgets(line, sizeof line, stdin)) {
        uint64_t stored, size;
        if (sscanf(line, "%" SCNu64 " %" SCNu64, &stored, &size) != 2) return 1;
        void *in = malloc(stored), *out = malloc(size);
        ok = in && out && fread(in, 1, stored, stdin) == stored && ZSTD_decompress(out, size, in, stored) == size;
        fputs(ok ? "ok\n" : "failed\n", stdout);
        if (ok) ok = fwrite(out, 1, size, stdout) == size;
        fflush(stdout);
        free(in);
        free(out);
    }
    return ok ? 0 : 1;
}
