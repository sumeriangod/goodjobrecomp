// Windows: what the game code DLL (<id>game.dll) calls in the executable - the runtime functions cpu.h declares for the
// generated code. The hooks a game's generator patches call are the game's own: games/<game>/windows_exports.c and
// .def. Exported from the .exe by linker directives (zig's lld-link has no --export-all-symbols), and listed
// again in windows_exports.def, from which the Makefile makes the import library the DLL links against
// (`zig dlltool`; runtime/gamebuild.c links the player's build against it too). Keep the two lists the same.
#ifdef _WIN32
__asm__(".section .drectve\n"
        ".ascii \" -export:rt_dispatch -export:rt_svc -export:rt_brk -export:rt_udf -export:rt_ticks\"\n"
        ".ascii \" -export:fnprof_hit -export:g_fnprof,data\"\n"
        ".ascii \" -export:rt_setjmp_slot -export:hle_rt_unwind_jumpto -export:hle_longjmp\"\n"  // (C++ exceptions, setjmp)
        ".text\n");
#endif
