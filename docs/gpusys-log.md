# gpusys: log

The thread `gpusys`, the system part of graphics (`docs/threads/gpusys.md` in the coordination repository). Set up
on 2026-12-15 with the owner's "Yes, set it up" (09:47:08, the lead's record). Since decision 49 (`gpu` confirmed the
boundary in writing; `THREADS.md`, section 2) it owns `XenosGPU/`, `XenosAccel/` (with `XenosCommandCheck.[ch]`: a rule
change goes through a `shared:` commit both threads read), libxenos' `xenos_client.[ch]`, `xenos_backend_tiger.[ch]`
and `xenos_types.h`, the archive's plist keys of the two Xenos kexts, and `docs/gpusys-*`. Shared with `gpu`:
`XenosGPUProtocol.h`, `XenosGPUDebugProtocol.h`, `XenosCommandCheck.h`, `include/XenosSurfaceQuery.h`,
`include/XenosRegs.hpp`.

Newest first. Clock times from `date`.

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

Wait for the lead's word: is decision 50 (a), "A1 is built now", the word to build, or does the message's "build
nothing before my word" stand? With the word, do the following on a new branch `gpusys/a1-submit-words` from the latest
`gpu/xenos-driver`:
1. A1's steps 1 to 5 (proposal, section 7), with the step of `gpu`'s checker test agreed with `gpu`.
2. H1 to H4 on the host, G1 to G3 on the G5.
3. The submission test tool in `XenosGPU/test/`.
4. `XGS1.MKE` by the composition rule.
5. Part 0 under a claim in the lead's slot.
