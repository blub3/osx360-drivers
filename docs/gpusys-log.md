# gpusys: log

The thread `gpusys`, the system part of graphics (`docs/threads/gpusys.md` in the coordination repository). Set up
on 2026-12-15 with the owner's "Yes, set it up" (09:47:08, the lead's record). Until `gpu` confirms the boundary in
writing and the lead writes it into `THREADS.md`, this thread owns nothing in the driver repository: only new
`docs/gpusys-*.md` files on `gpusys/*` branches.

Newest first. Clock times from `date`.

## 2026-12-15, 10:03 to 10:08: task 2, a larger submission (proposal only)

- `docs/gpusys-larger-submission.md`: what depends on the 4,096 words, what a Quake 3 band needs by row 161's logs (the
  fullest strip at most 4,095 words; four bands refused at 4,101 to 4,109, lower bounds only), ways A1, A2, B, C, D
  and a larger ring with their risks, the host and G5 tests, the archive by the composition rule and decision 34
  (`XGS1.MKE`, `GS1.ELF`, entry `gs1` proposed for the lead to reserve), and a draft queue row with numbers.
- Proposed: A1, the kernel takes up to 7,680 words in the present 32 KiB ring and publishes `XenosGPUSubmitWords`.
  4,096 stays the size every program may count on, so no program changes until `gpu` chooses A2.
- Nothing built, staged or run. A1's files are `gpu`'s until the boundary is confirmed.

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

Wait for the lead's word on both tasks and for `gpu`'s answers to the five questions of `docs/gpusys-interface.md`,
section 12; above all question 3, the whole words of the four refused bands, which says whether 7,680 is enough. If
A1 is chosen: the lead reserves the names, and whoever owns `XenosGPU/src` then makes A1 and runs H1 to H3 and G1 to G3
of the proposal.
