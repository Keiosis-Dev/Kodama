Original synthetic ARM64 fixture (not a commercial game or standard homebrew application). In an installed Kodama build, select Settings > Test standalone NRO / NSO executable and choose this file. Expected: Guest halted, Completed instructions: 4, X0: 0x2d. The fixture contains a tiny arithmetic program and ExitProcess. No Nintendo data included. Android test path has not yet been compiled or run.


kodama_package_test.nsp is a synthetic PFS0 container, not an installable game or valid eShop title. Import into the library, choose Inspect package then Test standalone entry. Expected diagnostic X0: 0x2d. No proprietary data.

kodama_compiled_test.nro is an original freestanding C program built with Clang/LLD, using a restricted NRO0 wrapper rather than the standard Switch homebrew runtime. Use the same standalone executable diagnostic. Expected: Guest halted, 47 instructions, X0: 0x2d. Source: compiled_cpu_test.c; rebuild: tools/build_compiled_sample.sh.

kodama_save_test.nro: original synthetic ARM64 counter using the private kd:save IPC protocol. Rebuild with tools/build_guest_save_sample.sh. Run Settings > Test persistent guest save; each successful run increments its stored counter. This is not a normal Switch homebrew application.
