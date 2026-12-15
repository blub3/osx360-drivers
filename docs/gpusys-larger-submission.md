# A larger submission: a proposal

Written by the thread `gpusys` on 2026-12-15 (task 2 of `docs/threads/gpusys.md`). A proposal only: nothing built,
staged or run. The lead decides with `gpu` and the owner. File and line are of `82bced8` on `gpu/xenos-driver`, as in
`docs/gpusys-interface.md` (cited below as "the interface", with its section). Marks as there: **[read]**,
**[counted]**, **[inferred]**, **[not known]**.

## 1. In short

- **The aim.** A 32-row strip of a Quake 3 frame that needs more than 4,096 words cannot be drawn on the GPU today. In
  row 161 (c) that refused 4 of 247 GPU frames as too long, and those frames' pictures are not GL's from the
  refusal on (queue row 161, criterion 6). A band cannot be split over two submissions, because EDRAM keeps nothing
  between them (the interface, E4).
- **The proposal (way A1).** The kernel takes submissions of up to **7,680 words** in the 32 KiB ring it already has.
  It says so in a registry property, `XenosGPUSubmitWords`, and keeps 4,096 as the size every program may count on.
  No program changes, and no program notices, until `gpu` lets the GLD read the property (way A2, `gpu`'s choice).
- **Why this way.** It needs no new hardware behaviour [inferred, section 4]. It changes four places of the kernel's
  source and one line of a host test. The risk to the default's users is the risk of any new XenosGPU build.
- **What it does not show.** How much faster Quake gets [not known]. It takes the four refused frames only if their
  bands need at most 7,680 words [not known; question 3 to `gpu`, section 3].

## 2. What depends on the 4,096 words

| What | Where | Bound to the 4,096 by | With 7,680 |
| --- | --- | --- | --- |
| The kernel's copy of a submission | `XenosGPU_Submit.cpp:42`, `:56` | `kXenosCheckMaxWords * 4` | 30 KiB instead of 16 KiB, allocated once at start: 14 KiB (3.5 pages) more of Tiger's wired memory [counted] |
| The ring | 8,192 words, `include/XenosRegs.hpp:15`, `RB_CNTL` `XenosGPU_Ring.cpp:21` | nothing: no code ties the two [read] | the submission + 376 words, at most 8,056, in a ring drained before each write (interface 5.2) [counted] |
| The checker's loop | `XenosCommandCheck.c:419-484` | only the refusal above the limit, `:441-442` | its state (`CheckState`, `:59-68`, about 800 bytes on the stack) has no array sized by the count [read]; its time grows with the words [inferred] |
| The time with the gate held | `XenosGPU_Submit.cpp:79-207`, run through the gate (`:217`) | the copy, check and ring stores grow with the words [inferred] | see below |
| Interrupts off | only the flips' register writes, `XenosGPU_Flip.cpp:57-76`, `:217-223` [read] | nothing | unchanged: a submission never turns interrupts off [read] |
| The heap lock | `XenosGPU_Submit.cpp:122-131`, `:196-204` | nothing: it walks the 1,024 allocation slots, not the words [read] | unchanged |
| libxenos' context slots and precheck | `libxenos/xenos_context.h:32`, `xenos_context.c:25`, `:139` | `XENOS_CONTEXT_SLOT_WORDS = 4096` | unchanged under A1 (the slot holds 4,096; the precheck never sees more) [read] |
| The App GLD | `XenosGLD/src/xenos_raster.h:127`, `xenos_gld_app_gpu.c:27-28`, `:264`, `:355` | `XR_PART_WORDS == kXenosCheckMaxWords`, checked when it is compiled | unchanged under A1; A2 is `gpu`'s |
| The desktop GLD, six tools, `xenos_tests.h` | literals (the interface 5.3) | their own literal | unchanged |
| GPU memory | the GLD's and libxenos' buffers are heap allocations, outside Tiger's memory (`XenosGPU_Memory.cpp:5-6`) [read] | | unchanged under A1 |

**The time with the gate held**, for one submission of N words [inferred from `XenosGPU_Submit.cpp:108-192`]:
- the copy of N words by uncached loads [not known per word on the Xbox];
- the check, in one pass, with up to 32 fetch slots × up to 1,024 regions searched at each draw [not known on the Xbox];
- the drain wait, up to 100 ms, as now;
- the ring stores of N + 376 words. At the 118 MB/s of uncached 32-bit stores measured from user space (E-02,
  `docs/gpu-driver-plan.md:91`, `:3090`), 8,056 words take about 0.27 ms [inferred].

The present timer and every other client wait while the gate is held; nothing else does. The test in section 6
measures the whole call.

## 3. What size a Quake 3 band needs

From row 161's logs (`gpu-work/q3-161-a` to `-c`, `gld-timedemo.log`, the "app bands" lines; counted by a script in this
thread's scratch space; the fields at `xenos_gld_app_gpu.c:387-395`; every GPU frame of the first 256 is told):

| Run (r46g) | GPU frames told | Fullest 32-row strip at the finest plan (words with C's margin): median, p90, p99, max | Refused as too long: told frame (words C wanted, strip) |
| --- | --- | --- | --- |
| (a) margin 64 | 93 | max 4,079 | 1 (4,104, strip 5) |
| (b) margin 8 | 137 | not counted apart | 1 (4,102, strip 5) |
| (c) margin 8, depth gpu | 247 | 2,251, 3,183, 4,090, 4,095 | 1 (4,102, strip 5), 242 (4,106, strip 8), 244 (4,109, strip 0), 246 (4,101, strip 3) |

- The told frames count GPU frames; the row names the same four by the glue's numbers, 4, 0xf7, 0xff and 0x108
  [inferred from the matching counts: four refusals, four "app depth move"].
- In (c), 8 frames had a fullest strip of 3,900 words or more, and 7 frames 4,000 or more.
- **The largest need is not known.** C refuses at the first batch that makes the band too long (row 161's text), so
  4,101 to 4,109 are lower bounds of those four strips. A count without the limit would show it, for example
  `test-raster` on the captured streams (question 3 to `gpu`, sent with task 1). Until then, 7,680 is 1.87 times the
  largest lower bound. That is a margin, not a proof.
- How many submissions a frame needs: in (c) up to 21 parts (`parts`, which counts submissions, each followed by a
  wait, `xenos_gld_app_gpu.c:379-385`), bands median 2, at most 15.

## 4. Ways to do it

### A1 (proposed): up to 7,680 words in the present ring, published, opt-in

**The change** (four places; all are `gpu`'s files today, section 8):
1. `XenosCommandCheck.h`: a second constant, `kXenosCheckLimitWords = 7680`, "the most a kernel checks".
   `kXenosCheckMaxWords` stays 4,096 with a new meaning, "the most every kernel takes".
2. `XenosCommandCheck.c:441-442`: the checker refuses above `kXenosCheckLimitWords`.
3. `XenosGPU_Submit.cpp`:
   - the count test (`:88`) and the copy buffer (`:42`, `:56`) use `kXenosCheckLimitWords`;
   - a ring-space guard before the drain wait: refuse with `kIOReturnNoSpace` if 196 + N + 15 + the display state's
     words is not below 8,192.
   The display state's words are counted once at start, from `_ringWrite` before and after `initDisplayState` at
   `XenosGPU_Ring.cpp:1055`, so the guard cannot go stale when someone changes that function.
4. `XenosGPU.cpp`, at `start` before `registerService` (`:203`): `setProperty("XenosGPUSubmitWords", 7680, 32)`.
   `XenosAccel` in the same archive already calls the same `setProperty` form (`XenosAccel.cpp:141`), and the G5 check
   below compares the imports.

**Why 7,680.** The ring takes at most 8,191 words of one submission. A full 8,192 would make the write pointer equal
the read pointer, and the command processor would see an empty ring. So N + 376 ≤ 8,191, N ≤ 7,815 [counted]. 7,680
leaves 135 words for the display state to grow, and the guard of step 3 catches the rest.

**Why no new hardware behaviour** [inferred]:
- A submission already writes up to 4,472 words into the ring, and the write position simply continues after the
  last one (`XenosGPU.hpp:307-312`). So submissions already wrap the ring's end and cross all eight 4 KiB pages of
  it all day.
- The early stalls "just past ring dword 0x400" (`XenosGPU_Ring.cpp:1044-1045`) came at the start, before the page
  check that every boot now passes.
- What is new: one submission of up to 8,056 ring words between two drains.

**Who notices** [inferred]:
- Programs that send at most 4,096 words: nobody. The App GLD's compile-time check still holds, and libxenos is
  unchanged.
- An old kernel has no property, so a program that reads it falls back to 4,096.
- A program that sends more than 4,096 words to an old kernel gets `kIOReturnBadArgument`, as today.

**Risks:**
- A new XenosGPU build in the default's archive, on a boot of its own: the usual risk of any b-number.
- The gate is held longer for large submissions (section 2): longer waits for the present and other clients, at most
  the copy, check and stores of 3,584 more words.
- The ring-space guard is new code on every submission (a few instructions).
- The host test `tools/gpu/test-command-check.c:100-101` expects a refusal at 4,097 words. It must test
  `kXenosCheckLimitWords + 1` and 4,097 accepted.

### A2 (`gpu`'s choice, after A1 passes): the GLD uses it

- libxenos reads `XenosGPUSubmitWords` once at open (absent: 4,096).
- The App GLD takes its part size from there at run time instead of `XR_PART_WORDS`. That touches C's counting and
  the work buffer's layout (`xenos_gld_app_gpu.c:28`, `:264`, `:327-328`). It is `gpu`'s code, and how large the
  change is, is `gpu`'s to say.
- A1 is worth its sitting only if `gpu` means to do A2 [inferred].

### B: a batch of any size fed into the ring in pieces under one gate hold

- The kernel copies and checks the whole batch, then writes it into the ring piece by piece. Between the pieces it
  waits for room by the read pointer, with the gate held throughout, so no present runs inside and EDRAM is kept.
- **Gains:** no fixed ceiling.
- **Risks:**
  - New ring-space logic (today the kernel only knows "drained").
  - The gate is held for the GPU's whole execution of the batch (tens of ms for a band [inferred]).
  - Hang detection runs in the present timer, which cannot run meanwhile, so the piece wait needs its own 2 s bound
    and its own way into `declareHang`.
  - Whether the read pointer passes a `WAIT_UNTIL` before its condition holds is [not known] (the interface 5.6).
  - The copy buffer becomes as large as the largest batch, all of it wired.
- Not now: A1's ceiling is 1.87 times the largest need known (section 3).

### C: an indirect buffer

- The kernel copies the checked words into a heap buffer that only it maps, and puts a `CP_INDIRECT_BUFFER`
  (type 3, opcode 63, refused from clients by the checker, the interface section 6) into the ring.
- **Gains:** a few ring words per submission, and a size up to the buffer.
- **Risks:**
  - XenosGPU has never sent an indirect buffer on this console. Its alignment, size limit and interplay with the
    page check are [not known].
  - A hang loses the GPU until the next boot.
  - It needs a hardware experiment of its own (an indirect buffer of `NOP`s, then a fence; then one draw) before
    anything depends on it.
- Not now.

### D: a band split over two submissions, the kernel keeping EDRAM between them

- The kernel would hold the present and every other client's submission between the parts of one client: a lease, as
  the pointer hold is one (`XenosGPU_Pointer.cpp:526-683`), with a bound.
- It would leave out the display state between the parts. That changes the state contract every builder relies on
  (the interface, E3).
- In the GLD, C would count per submission (`gpu`'s step 3 at `3276e92`).
- **Risks:** the most code on both sides, and starvation of the desktop and of other clients while a lease runs.
- Not proposed. It is the only way past any ceiling without B's long gate holds, but A1 removes the need known today.

### Also weighed: a larger ring

- `RB_CNTL`'s size field (`0x0802000C`: 2^12 quad words = 32 KiB) could double, but the ring sits in the first
  32 KiB of the reserved 64 KiB, below the marker and the fence page (`XenosGPU_Ring.cpp:94-100`).
- So it would mean moving the reserved layout, and a ring size never run on this console [not known].
- No gain over A1 for the sizes known.

## 5. Tests on the host and on the G5 (before any staging)

On this computer, the host lane:
- **H1.** The checker with the new constants: `tools/gpu/test-command-check.c` built and run, with 4,097 and 7,680
  words of `NOP` accepted, 7,681 refused as `kXenosCheckTruncated`, and every other expectation as before.
- **H2.** The ring arithmetic in a small host test: for every start position 0 to 8,191, prefix + N + suffix written
  with the wrap of `XenosGPU.hpp:307-312` ends with the write pointer not equal to the start, for N up to 7,680 and
  a display state of 165 to 300 words. The guard refuses exactly where it must.
- **H3.** The display state's words counted by the host from `initDisplayState`'s source, compared with 165 [counted
  by hand, the interface 5.2]. On the Xbox, the start's own count is logged once (test X3).

On the G5 (`~/osx360-build/gpusys/` once it exists; 2 processors, the load checked first):
- **G1.** XenosGPU built from clean with the command line of `docs/handoff-gpu.md:51`. Its undefined symbols
  (`nm -u`) equal b23's (`e76b98e`'s build), or are all imported by a kext of `XL3S.MKE` (CLAUDE.md, section 12).
  No 64-bit division.
- **G2.** H1 again on the G5 (big endian, GCC 4.2.1).
- **G3.** The checker timed on the G5 over batches of 4,096 and 7,680 words of the kinds row 161 sends (if `gpu`
  gives captured streams), relative numbers only: the time per word at 7,680 at most 1.1 times that at 4,096.

## 6. The archive and a draft queue row

**The archive, by the composition rule** (`CLAUDE.md`, section 9) **and decision 34**
(`coordination/decisions.md:1166`):
1. Unpack the default's `XL3S.MKE` (`e50f827d…`, `coordination/THREADS.md`, section 6). Replace only XenosGPU's
   executable with G1's build.
2. Keep XenosGPU's `Info.plist` from `XL3S.MKE`, with only `CFBundleVersion` changed to the new build's number.
3. Compare the `IOKitPersonalities` dictionaries key by key, old against new; they must be equal (decision 34).
4. Repack under a new 8.3 name. Proposed, for the lead to reserve: **`XGS1.MKE`**; `firmware`'s **`GS1.ELF`**
   (`L3S.ELF` with the archive name `XGS1.MKE`, as `A3P.ELF` was made from `AU11.ELF`); entry **`gs1`**;
   **`kboot.conf.before-gs1.bak`**. None of these names occurs in `THREADS.md` or the queue (checked by `grep` before 10:06).
5. Tiger's `mkextunpack`: every executable but XenosGPU byte for byte as in `XL3S.MKE`. Tiger's no-load link check of
   the new XenosGPU. Both are a look without a restart, under a claim, as row 164 was for `XI2.MKE`.

**Draft row** (to be numbered by the lead; owner `gpusys`, the lead stages):

> **`gs1`: submissions of up to 7,680 words (way A1).** `XGS1.MKE` = `XL3S.MKE` with only XenosGPU's executable
> replaced (personality keys equal), `GS1.ELF`, entry `gs1`, outside the menu. **Part 0** (no restart, under a
> claim): Tiger's checks as above. **Part 1** (a sitting: the owner at the console for one start by eject and,
> if needed, a power cycle; the lead stages; no other change on the stick): boot `gs1`, then under the claim, user space
> only, a submission test tool (section 8) and the health script. **Part 2:** the way back, `stick-l3s.sh` as the
> default's scripts say, and a start of the default, `l3s`. **Criteria, before the run:**
> - (1) The boot reaches the desktop. `xbox-health.sh` PASS (SSH, WindowServer, Finder, Dock, Ethernet, audio).
> - (2) XenosGPU's start lines: command processor PASS, the EDRAM training as on `l3s`, the GPU heap as on `l3s`.
>   `ioreg` shows `XenosGPUSubmitWords` = 7680.
> - (3) The display state's words counted at start: 165, logged once.
> - (4) Batches of `NOP` packets: sizes 1, 4,096, 4,097, 6,144 and 7,680 words, 1,000 each. Every one accepted and
>   its fence complete within 100 ms; `Status` lost = 0 throughout.
> - (5) 7,681 words: `kIOReturnBadArgument`, the kernel's refusal count unchanged (refused before the check), and no
>   "refused a batch" line.
> - (6) While the 5,000 batches run, the desktop present keeps going: `Status` frames rise by at least 30 a second.
> - (7) The time per call from Submit to Wait's return, median and maximum per size, recorded. 7,680 words at most
>   2 × the median of 4,096 words.
> - (8) No "GPU hang" and no "stall" line in `system.log` during the run.
> - (9) Wired pages recorded before and after (`vm_stat`). XenosGPU's own growth is 3.5 pages [counted]; no bound.
> - (10) After the way back: `l3s` boots, health PASS, the stick's default is `l3s`, the checksums of all
>   pre-existing files unchanged (`CLAUDE.md`, section 10).
>
> Quake itself is `gpu`'s row after A2: row 161 (c) again with the part size from the property, the four frames no
> longer refused, and the frames below the text byte for byte as row 161 (c)'s.

## 7. Can it ride on the restart sitting being prepared?

Only if everything below is done before the sitting, and that is not in this thread's hands today:
- `gpu` agrees to A1 (and means to do A2).
- The change is made. Its files are `gpu`'s until the boundary is confirmed (section 8).
- H1 to H3 and G1 to G3 pass.
- The lead reserves the names.
- `firmware` makes `GS1.ELF`.
- Part 0 passes.
- The submission test tool exists.

If any of these is open at the sitting, it waits for the next one. A1 changes nothing that a program sees, so
waiting costs nothing but A2's start [inferred].

## 8. Who would do what

- **Today:** gpusys owns nothing in the driver repository. The four places of A1 are in `XenosGPU/src` (`gpu`'s by
  `THREADS.md`). The submission test tool would be new user-space code, and `tools/gpu` is `gpu`'s too.
- **If the boundary of the brief is confirmed with `XenosGPU` going to `gpusys`:** gpusys makes A1 and the tool on a
  `gpusys/*` branch, with `XenosCommandCheck.[ch]` as a shared file (the interface, E2).
- **Otherwise:** `gpu` makes them from this text.
- A2 is `gpu`'s either way.

## 9. Not known, and what would show it

| What | What would show it |
| --- | --- |
| The words of the four refused bands, and the largest band of the timedemo | a count without the limit (`test-raster` on the captured streams; question 3 to `gpu`) |
| Whether Quake gets faster with fewer, larger submissions | `gpu`'s row after A2: parts per frame, wait and first-call-to-end medians against row 161 (c) |
| The cost of the uncached copy-in per word, and of the check, on the Xbox | criterion (7), with the sizes' medians |
| Whether the read pointer passes a `WAIT_UNTIL` before its condition holds | needed only for B: a timed pair of submissions with a known long draw |
| An indirect buffer on this console | needed only for C: its own experiment |
