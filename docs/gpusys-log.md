# gpusys: log

The thread `gpusys`, the system part of graphics (`docs/threads/gpusys.md` in the coordination repository). Set up
on 2026-12-15 with the owner's "Yes, set it up" (09:47:08, the lead's record). Since decision 49 (`gpu` confirmed the
boundary in writing; `THREADS.md`, section 2) it owns `XenosGPU/`, `XenosAccel/` (with `XenosCommandCheck.[ch]`: a rule
change goes through a `shared:` commit both threads read), libxenos' `xenos_client.[ch]`, `xenos_backend_tiger.[ch]`
and `xenos_types.h`, the archive's plist keys of the two Xenos kexts, and `docs/gpusys-*`. Shared with `gpu`:
`XenosGPUProtocol.h`, `XenosGPUDebugProtocol.h`, `XenosCommandCheck.h`, `include/XenosSurfaceQuery.h`,
`include/XenosRegs.hpp`.

Newest first. Clock times from `date`.

## 2026-12-15, 10:15 to 10:31: gs1 (A1) built, archive XGS1.MKE, part 0 ready (decision 50; the lead's message, read at 10:15)

- Branch `gpusys/gs1` from `82bced8`; `origin/gpu/xenos-driver` (`8cc2dd2`) has the same kernel files. Worktree
  `worktrees/drivers-gpusys-gs1`. Commits:
  - `28eff66` **shared:** `XenosCommandCheck.[ch]`: `kXenosCheckLimitWords` = 7,680, the check refuses above it;
    `kXenosCheckMaxWords` stays 4,096 (the floor).
  - `2de9345` XenosGPU:
    - the display state's ring words counted at the start;
    - the limit from `XenosSubmitLimit.h` (7,680 with 165 words);
    - a 30 KiB copy buffer;
    - the property `XenosGPUSubmitWords` and a kept start line;
    - a check of each submission's ring words;
    - a room wait in the debug client's Fence, GPU write and hang test.
  - `537b732` the tool `gs1-submit` and `gs1-part0.sh`.
- Found in the code, not in the proposal: the debug client (root) appends to the ring without a drain: Fence 3 words,
  GPU write 3, hang test 7. Behind a 7,680-word submission only 135 ring words stay free (3,719 behind 4,096). Fixed by
  the room wait. Told the lead in one line before 10:21 (the G5's clock at the next build).
- `gpu`'s `tools/gpu/test-command-check.c:100-101` must ask for `kXenosCheckLimitWords + 1`. Measured on the host:
  - as it is: 175 ok, 1 FAIL;
  - with that line: 176 ok, as the base.
  The line goes to `gpu` through the lead.
- Host:
  - H1 and H2 PASS (25 checks): 7,681 refused before reading; the limit fits from all 8,192 starts with 165 to 600
    display words.
  - H3: 165 words.
- G5 (`~/osx360-build/gpusys`, load 1.0 to 1.4):
  - The base `82bced8` builds to `d4c6b686…`, `XL3S.MKE`'s own XenosGPU.
  - gs1 builds to `8dad1ed6…`, without warnings.
  - G1: 418 imports, the same as the default's XenosGPU.
  - G2 PASS with gcc 4.0.1 and 4.2.1.
  - G3: time per word at 7,680 against 4,096 words 0.93 (NOPs) and 1.00 (register writes, 64 ns a word).
- `XGS1.MKE` `12906cb1ca1f8a552fb17a23415c97fb`, G5 `~/osx360-build/gpusys/gs1/`, composed with
  `tools/host/mkext_edit.py`:
  - nine kexts byte-identical; XenosGPU's executable and plist (CFBundleVersion 0.0.6d1) replaced;
  - `plist-keys.py`: SAME;
  - the G5's `mkextunpack`: 2 of 20 files differ, the two expected.
- `gs1-submit` (`1ab72527…`) refuses without the property (on the G5: exit 2).
- `gs1-part0.sh` was dry-run behind a fake ssh and desk in seven cases. Queue row 166 is written: part 0, part 1 (the
  sitting) and part 2 (the way back), with criteria.
- **A slip, 10:23:** one `ssh xbox true` was sent from a command that listed the archive's versions on the G5, without
  `desk.sh status` first. It ran nothing else. The desk had been free since platform's release of 10:20 (quiet=no); read
  at 10:24.
- Nothing staged, nothing run on the Xbox otherwise.

## 2026-12-15, 10:09 to 10:14: task 2 revised on the lead's message (gpu's answers, the boundary)

- `docs/gpusys-larger-submission.md`, revised:
  - the limit near 7,800 against 7,680: the ring allows 7,815, which is 135 words (1.8 %) more and leaves no room
    for the kernel's own words to grow, so 7,680 stays the proposal;
  - what a larger ring would take: a ring constant of XenosGPU's own, because the shared `kXenosRingbufferLength` is
    also `XenonCoreGraphics`'s ring size; `RB_CNTL`'s BUFSZ 13 or 14; the reserved 64 KiB laid out again (8 or 24
    pages of the heap); a size never run on this console, and the failure would be soft (a boot without the GPU);
  - how the plug-in learns the limit: the rule "4,096 is the floor, more only when the kernel says so at run time";
    the property read once in `xenos_open`, with 4,096 when it is absent; the matrix of old and new kernels and
    plug-ins; a "Limits" method as the other way;
  - gpu's answers: no whole-band counts exist, and band D is off gpu's plan.
- `docs/gpusys-interface.md`, section 12: gpu's answers recorded. Read by gpusys: the desktop GLD's 2D path loads only
  its pixel shader for textured draws, so the first such draw in a batch uses the vertex shader and `SQ_PROGRAM_CNTL`
  of the kernel's display state. A change of those shaders in the kernel would break the desktop (E3, inferred).
- Seen in `coordination/decisions.md`: decision 50 (10:09) says "A1 is built now by `gpusys`". The lead's message says
  "build nothing in the kernel before my word". Nothing built; asked the lead which stands.

## 2026-12-15, 10:03 to 10:08: task 2, a larger submission (proposal only)

- `docs/gpusys-larger-submission.md`: what depends on the 4,096 words, what a Quake 3 band needs by row 161's logs (the
  fullest strip at most 4,095 words; four bands refused at 4,101 to 4,109, lower bounds only), ways A1, A2, B, C, D
  and a larger ring with their risks, the host and G5 tests, the archive by the composition rule and decision 34
  (`XGS1.MKE`, `GS1.ELF`, entry `gs1` proposed for the lead to reserve), and a draft queue row with numbers.
- Proposed: A1, the kernel takes up to 7,680 words in the present 32 KiB ring and publishes `XenosGPUSubmitWords`.
  4,096 stays the size every program may count on, so no program changes until `gpu` chooses A2.
- Nothing built, staged or run. At that time A1's files were `gpu`'s.

## 2026-12-15, until 10:03: task 1, the interface written down

- Branch `gpusys/interface` from `gpu/xenos-driver` at `82bced8`. Nothing built, run, loaded or staged; no look at the
  Xbox.
- `docs/gpusys-interface.md`: every way the GL plug-in and the tools reach `XenosGPU` and `XenosAccel`: the client
  types and methods, memory types, one submission step by step with its ring words, where the limit of 4,096 words is
  set and checked, the command checker, GPU memory and its cost, what the kernel does on its own, and "Entangled" (E1
  to E11) with five open questions for `gpu`. Every line cited was checked against `82bced8` before the commit.
- Found on the way:
  1. A submission adds 376 ring words of its own (196 before, 180 after, 165 of them the present's display state),
     counted from `XenosGPU_Submit.cpp:170-192` and `XenosGPU_Ring.cpp:373-492`. The ring holds 8,192 words and is
     drained before every submission.
  2. EDRAM keeps nothing between two submissions (the 15 ms present draws over it), so `gpu`'s planned split of a band
     over two submissions needs the kernel (E4).
  3. A third driver on the plug-in's path: `XenonFramebufferTest`'s window client, used by the display GLD.
  4. After any refused batch, a later plain bad argument is reported as that old refusal (E6, inferred).
  5. The limit is one constant in a kernel header, copied as literals in libxenos, the desktop GLD and six tools, and
     no program can ask the kernel for it (E1).
- `gpu/xenos-driver` moved on meanwhile (`3276e92`: GLD r46i and the plan log); no kernel file changed.

## Next step

Wait for the lead's slot for part 0 of queue row 166, then run `XenosGPU/test/gs1-part0.sh --run` from a frozen copy.
Before the sitting:
- write part 1's run script (health, `ioreg`, the start lines, `gs1-submit 1000`, `system.log`'s refused/hang/stall
  lines, `vm_stat`) and dry-run it behind a fake ssh;
- give the lead the archive's path and MD5 for `GS1.ELF` and the stick script (in the message after this commit).

Also open:
- the client's half of section 6 (`xenos_open` reads `XenosGPUSubmitWords`, `xenos_submit_words()`), so that `gpu`'s A2
  reads the limit in one place;
- `gpu`'s line in `test-command-check.c`.
