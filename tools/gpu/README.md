# GPU host tools

Run on the PC with Python 3. They read Apple binaries copied off the Xbox; keep those binaries out of the repository.

- `macho.py <binary> <hex address>...` describes what is at an address in a 32-bit PowerPC Mach-O file: a C string, a CFString, or the section.
- `annotate-ppc.py <binary> <otool -tV output>` adds the strings and CFStrings that position-independent PowerPC code loads (`bcl`/`mflr` base plus `addis` and `addi`/`lwz`) to an `otool -arch ppc -tV` listing made on the G5.

Example and results: `docs/gpu-tiger-gl-stack.md`.
- `xenos-gpu.c`: the user-space debug tool for XenosGPU's debug client (register reads, interrupt register writes, fences, statistics, VBlank search, GPU interrupt on/off). Build line in the file header; run as root on the Xbox while XenosGPU is loaded.
- `pm4-decode.py`: prints a PM4 command stream; `--selftest`.
- `xenos-shader.py`: assembler and disassembler for Xenos shader microcode (`asm`, `dis`, `extract` from a PM4 stream); `--selftest`.
- `xenos-capture.py`: reads the captures of `xenos-test capture` (info, command words, memory).
- `gpu-model.h`: the GPU model for `test-bands.c` (drawing in bands) and `test-2d.c` (2D operations).
- `test-bands.c`, `test-2d.c`, `test-capture.c`, `test-command-check.c`, `test-libxenos.c`, `test-staged.c`, `test-state-values.c`: host tests; the build line is in each file.
- `window-bench.m`: how fast window moves, scrolling, redrawing and memory copies are in the desktop (phase 3, measuring first); Cocoa, no GPU client.
- `xenos-gld-log.py`: checks and summarizes the logs of the logging GLD (`XenosGLD/`, plan step 4.1); `--selftest`. The GLD and its tests are built on the G5 with `XenosGLD/make-gld.sh SOURCE_DIR OUTPUT_DIR [STOCK_GLDRIVER]`; the tests are in `OUTPUT_DIR/t`.
- `gl-check.c`: draws 14 OpenGL scenes off-screen and writes the pictures, to compare renderer installations (plan step 4.1b).
- `accel-probe.c`: shows, read-only, which accelerator and GLD name OpenGL will find for the displays (plan step 4.1b); `--keys` adds a hash of every property, to compare states.
- `ws-transition.c`: makes WindowServer initialise GL with one window transition request (plan step 4.1c); `--dry` without the request.
- `gld-format-check.c`: asks Apple's software renderer directly for CoreGraphics' and the hybrid's pixel formats (plan step 4.2b).
- `qe-probe.c`: prints WindowServer's GL compositor state, read-only (plan step 4.2b).
- `blit-probe.c`: makes Tiger's 2D blit engine in its own process and checks that the null plug-in refuses everything (plan step 4.2d); `--dry` without the engine.
- `surface-probe.c`: asks XenosAccel's surface client through Tiger's own calls, good and bad, and compares every answer (plan step 4.4, s2); `--selftest` needs no accelerator. `surface-probe-fake.c` stands in for the accelerator on the G5 (build both together; never install it).
- `window-check.c`: opens one window, paints it twice and closes it, and compares four copies of the screen: does the picture keep changing (plan step 4.4, s3 and s4)? `test-window-check.c` tests its judgement (`window-check.h`) anywhere.
- `gl-offscreen.c`: measures Apple's software renderer in off-screen memory the way WindowServer's compositor would use it: row order, alpha, sizes, texture rectangles, times (plan step 4.2e, e1).
