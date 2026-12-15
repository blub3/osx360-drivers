# gpusys: log

The thread `gpusys`, the system part of graphics (`docs/threads/gpusys.md` in the coordination repository). Set up
on 2026-12-15 with the owner's "Yes, set it up" (09:47:08, the lead's record). Since decision 49 (`gpu` confirmed the
boundary in writing; `THREADS.md`, section 2) it owns `XenosGPU/`, `XenosAccel/` (with `XenosCommandCheck.[ch]`: a rule
change goes through a `shared:` commit both threads read), libxenos' `xenos_client.[ch]`, `xenos_backend_tiger.[ch]`
and `xenos_types.h`, the archive's plist keys of the two Xenos kexts, and `docs/gpusys-*`. Shared with `gpu`:
`XenosGPUProtocol.h`, `XenosGPUDebugProtocol.h`, `XenosCommandCheck.h`, `include/XenosSurfaceQuery.h`,
`include/XenosRegs.hpp`.

Newest first. Clock times from `date`.

## 2026-12-15, 13:13 to 13:22: part 1's run script; the client half (the lead's message of 13:13)

- Paused from 10:45 to 13:13 (the lead: the account's usage).
- `88a2f6e`: `XenosGPU/test/gs1-part1.sh` (`931fa538…`), part 1 of queue row 166, under gpusys's claim. It loads
  nothing and ends with the health check (with the GPU suite).
  - The log parsing was tested on the G5 with a made-up `system.log`.
  - The dry run behind a fake ssh, desk and health check: the good answers PASS; six failure cases FAIL in the right
    criterion and release; a quiet claim or a held desk stops it with no ssh call.
  - About 5 minutes; at most about 20 (the watchdogs). The Xbox's times are not known yet.
- `ab3fae6`: the client half.
  - `xenos_open` reads `XenosGPUSubmitWords`; `xenos_submit_words()` gives 4,096 to 7,680.
  - `xenos_submit` refuses above it before the kernel.
  - `gs1-submit.c`'s criterion 5 now calls the kernel's method directly. Row 166 keeps the binary `7ba5605a…` from
    `86c7414`.
  - `test-client-words` on the G5: 18 checks PASS with gcc 4.0.1 (10.4 SDK) and gcc 4.2.1.
- The lead asked whether anything in gs1 speaks against running on it for hours. Told the lead: nothing known.
  - The room wait is only in the debug client's paths, and logs at most 10 lines.
  - The kept start line is one more of 12.
  - The copy buffer is allocated once at the start, 14 KiB more wired.
  - But gs1 has run 0 minutes on the Xbox; it rests on part 1.

## 2026-12-15, 10:44 to 10:45: part 0 of queue row 166 PASS (the lead's slot: "go now if the desk is free")

- Ran on `l3s`, the boot of 12-15 08:17:13, with stallbeacon running in probe mode (pid 3624; decision 51; seen by a
  look after `desk.sh status` read free). It was named at the desk in a note.
- Ran `gs1-part0.sh --run` (`19bdf761…`) from a frozen copy, under gpusys's claim, 10:44:34 to 10:44:46. Released;
  nothing loaded or unloaded; `/tmp/osx360-gpusys-gs1check` removed.
- 0.1 to 0.7 all ok:
  - the copies by MD5; the stick's `XL3S.MKE` is the default's;
  - 20 files each, only XenosGPU's executable and plist differ;
  - `kextload -n -t -z`: valid;
  - the no-load link: exit 0, a symbol file of 258,576 bytes;
  - personality keys SAME;
  - `gs1-submit` refuses in all three modes (exit 2);
  - the project's 9 loaded kexts are the same before and after.
- **A weakness found:** `ioreg -r -c XenosGPU -l -d 1` printed Tiger's usage text (Tiger's `ioreg` has no `-r` and no
  `-d`), so 0.6's ioreg half counted nothing. 0.6 rests on `gs1-submit --property`, which read the registry itself:
  XenosGPU present, `XenosGPUSubmitWords` absent. Part 1's script uses `ioreg -c XenosGPU -l`.

## 2026-12-15, 10:32 to 10:43: the lead's three conditions for the room wait; branch `gpusys/a1-submit-words`

- Condition 1 (the room wait a commit of its own). `gpusys/gs1` is pushed and is not rewritten. The new branch
  `gpusys/a1-submit-words` from `28eff66` has:
  - `e3ee005` A1 without the room wait (host: test-submit-limit 20 checks PASS);
  - `9e19eea` the room wait, with a log line for the first 10 waits ("XenosGPU: ring room: wait N: P polls of 10 us
    for W words, room came" or "no room, busy"); test-submit-limit 25 checks PASS;
  - `86c7414` the tool with `--fences`, `gs1-batch.h`, `test-gs1-batch.c` and `gs1-part0.sh`;
  - then this log and the E3 rule.
  Against `gpusys/gs1`'s kernel the only difference is that log line (`XenosGPU_Ring.cpp`).
- Condition 2 (callers of the three debug paths, read at `82bced8`):
  - Only `tools/gpu/xenos-gpu.c` calls them, by hand; no script calls them.
    - `fence [N]` waits up to 1 s for each fence before the next; on an error it prints the code and exits 1.
    - `mem test` does a GPU write, a fence and a wait per step; an error counts as a FAIL of that step. Its two
      refused writes outside the heap never reach the ring.
    - `hang confirm` runs alone; on an error it prints and exits 1.
  - Each keeps at most 6 of its own words in the ring and waits for them. Behind 4,096 words 3,719 are free, behind
    7,680 words 135, so none can get `kIOReturnBusy` in today's use. None retries.
  - The health check's GPU suite (`xenos-test status` and `run all`, `xenos-gpu mem stats`) uses the GPU client and the
    debug Statistics only.
- Condition 3: `gs1-submit --fences` (root).
  - Per round: a 7,680-word batch of 34 fills of a 1920 x 1080 surface, then at once 200 debug GPU writes, each
    followed by a fence.
  - Pass: every pair accepted (a busy answer is tried again and counted), the fences increasing, all slots written, the
    surface in the round's last colour, lost 0.
  - The row says how an overwrite would show. Row 166 gets criteria 11 (the health GPU suite before and after) and 12
    (the ring test, with at least one "room came" line, or "not reached").
- `test-gs1-batch`: 6 checks PASS, on this computer and on the G5. The batch is 34 fills of 222 words and 132 NOPs; the
  check accepts it with the two allocations and refuses it without the surface.
- G5, load 1.00 at 10:36, from clean:
  - XenosGPU `1a9afae3892d9d6df0f184266ef4e36b`, 324,492 bytes, no warnings;
  - G1: 418 imports, the same as `XL3S.MKE`'s (IOLog was already imported).
  - The tool is `7ba5605ad321789e28e1dc8d737a8f57`, with warnings only in `libxenos/xenos_state.c`. On the G5 it
    refuses in all three modes (exit 2).
- `XGS1.MKE` `8721af6e66d8f89929d689a9f8e3ac17`, 493,792 bytes, G5 `~/osx360-build/gpusys/gs1/`:
  - nine kexts byte-identical; XenosGPU's executable and plist (0.0.6d2, `0aef149c…`) replaced;
  - `plist-keys.py`: SAME;
  - the G5's `mkextunpack`: 2 of 20 files differ, the two expected.
  - The earlier archive `12906cb1…` is kept there as `XGS1-a.MKE`, not for staging.
- `gs1-part0.sh` (`19bdf761…`) was dry-run behind a fake ssh and desk:
  - the good answers: PASS, 10 ssh calls, no -n;
  - without the `--fences` refusal: FAIL 0.6, released;
  - a quiet claim: no ssh call, no claim.
- Queue row 166 is revised (10:42). No Xbox look in this block; nothing staged or run.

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

Part 1 of queue row 166 in the sitting the lead names (after l3t). When the lead says gs1 is up, run
`XenosGPU/test/gs1-part1.sh --run` from a frozen copy; give the lead 1 to 12 in one message.

Also open: fix `gs1-part0.sh`'s ioreg line for any repeat of part 0 (Tiger's ioreg has no `-r` or `-d`).
