# AGENTS.md

## Communication
- **Responde siempre en español** al usuario, incluidos resúmenes, explicaciones y preguntas.

## Repository layout (read first)
- The CMake project is **one level down**: `Computador_Rafael_Mejorado/` is the real root (`CMakeLists.txt`, `hardware/`, `software/`, `tests/`, `tools/`). The outer directory only contains it.
- Run all build, test, and CLI commands from that nested directory. Paths contain spaces; quote them.
- `build/`, `build-linux/`, and `bc8_win.exe` are generated or prebuilt artifacts, not sources. This checkout is not a git repo and has no CI configuration.

## Verified build and test (Ubuntu/WSL)
SystemC 3.0.2 is installed in WSL (`/usr/include/systemc.h`, `libsystemc.so`); this is the working toolchain.
```bash
cd "/mnt/c/Users/herna/c++ projects/Arquitectura/Computador_Rafael_Mejorado/Computador_Rafael_Mejorado"
cmake -S . -B build-linux
cmake --build build-linux -j2
ctest --test-dir build-linux --output-on-failure   # 18 tests
```
- Run a single test with an anchored name: `ctest --test-dir build-linux -R '^Adder8Test$' --output-on-failure`. Without `^...$`, `-R Adder8Test` also matches `RippleCarryAdder8Test`.
- The CLI executable is `build-linux/bc8` (`./build-linux/bc8 --help`). The CMake target is `bc8_run`, but `OUTPUT_NAME` is `bc8`; it is never installed or added to `PATH`.

## Windows / WSL gotchas
- Native Windows binaries (`build\bc8.exe`, `bc8_win.exe`) may be blocked by Smart App Control (`STATUS_IMAGE_BLOCKED_BY_POLICY`). Do not rely on them; compile and run the ELF binaries in WSL.
- `run_tests.ps1` and `run_sim.ps1` hardcode an old WSL path ending in `Computador Inicial`, which does not exist in this checkout. Their WSL fallback fails. Invoke `cmake`/`ctest` directly, or fix the path first.
- C++ standard is intentionally `20` on WIN32 and `17` elsewhere to match the installed SystemC builds; do not change it. SystemC discovery lives in `cmake/FindSystemC.cmake` (honors `SYSTEMC_HOME`); the MinGW `-Wl,--allow-multiple-definition` workaround is required.

## Architecture invariants
- One CPU only; 8-bit data, 10-bit addresses; Harvard memories of 1 KiB each; GPR R0-R3, AR0/AR1, and SP/PC are 10-bit (`SP` resets to `0x200`).
- ISA v2.1 with 1/2/3-byte instructions. `docs/ISA.md` is normative; `docs/ISA_PHASE5_VARIABLE.md` has the full encoding. Some older comments still say v2.0; trust the code and `docs/ISA.md`.
- `ByteStreamIO` is isolated I/O (16-byte RX/TX FIFOs), separate from the data-memory map. RLE/RAW compression runs in CPU firmware; the host only frames bytes, manages files, validates, and publishes results.
- Do not add a second core, interrupts, MMU, cache, or DMA, and do not change the ISA without explicit approval (`docs/DECISIONS.md`).

## Code conventions and traps
- Code is header-only and included project-root-relative, e.g. `#include "hardware/cpu/cpu.h"`; CMake puts the project root on the include path.
- Any executable linking `SystemC::systemc` must define `int sc_main(...)`, not `main`. `bc8_validate` and `test_bc8_format` are the exceptions (plain `main`, no SystemC link).
- Firmware images are assembled at runtime by `bc8::firmware::assemble_compressor()` / `assemble_decompressor()` through `bc8::isa::Assembler`. Do not replace them with byte blobs; `Assembler::finalize()` validates control-flow targets.
- New CTest tests go in `tests/CMakeLists.txt`: create the executable, link `SystemC::systemc` when needed, add `${CMAKE_SOURCE_DIR}` as an include directory, and register with `add_test`.
- CLI help/errors are Spanish and asserted by `tests/integration/test_cli_files.cmake` (`"Uso:"`, `"Que hace cada comando:"`, `"ByteCompress-8 CPU"`). Changing user-facing text can break `CliFileSafetyTest`.
- CLI file semantics: existing destinations are rejected unless `--replace`; outputs are written to temporary files and published only after the CPU completes. The integration test covers spaces, empty/large files, and input preservation on failure.

## Where to read
- `docs/README.md` - documentation index by status.
- `docs/status/IMPLEMENTATION_STATUS.md` - what actually works and known limits.
- `docs/development/OPENCODE_START_HERE.md` - short onboarding.
- `docs/guides/BUILD_AND_TEST_GUIDE.md` - full dual-environment instructions.
- `docs_estudio/` - study notes; `docs/history/` - historical phase reports, not current specs.
