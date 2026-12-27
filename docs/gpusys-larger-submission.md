# A larger submission: a proposal

Written by the thread `gpusys` on 2026-12-15 (task 2 of `docs/threads/gpusys.md`), revised the same morning after the
lead's message with `gpu`'s answers, and decisions 49 and 50. A proposal only: nothing built, staged or run. File and
line are of `82bced8` on `gpu/xenos-driver`, as in `docs/gpusys-interface.md` (cited as "the interface", with its
section). Marks as there: **[read]**, **[counted]**, **[inferred]**, **[not known]**.

Since decision 49 (10:08) `gpusys` owns `XenosGPU/`, `XenosAccel/` and libxenos' `xenos_client`,
`xenos_backend_tiger` and `xenos_types.h`. The files `XenosGPUProtocol.h`, `XenosCommandCheck.h` and
`include/XenosRegs.hpp` are shared (`shared:` commits only). `tools/gpu` (with `test-command-check.c`) and the rest of
libxenos stay `gpu`'s.

## 1. In short

- **The aim.** A 32-row strip of a Quake 3 frame that needs more than 4,096 words cannot be drawn on the GPU today. In
  row 161 (c) 4 of 247 GPU frames were refused as too long, and their pictures are not GL's from the refusal on.
  A band over two submissions cannot work, because EDRAM keeps nothing between them. `gpu` has confirmed that this
  way is off its plan, and is looking at 16-row bands instead.
  - **Corrected on 2026-12-27 (04:05):** that holds outside the full screen, where the desktop present draws
    through EDRAM every tick. While the full screen is attached the present is off, and the kernel's suffix and
    prefix neither draw nor resolve. Whether EDRAM keeps its contents between two submissions there is not known.
    Other clients' submissions are still taken then. The answer of that day is in `coordination/notes/gpu.md`
    ("the submission's 7,680 words").
- **The proposal, A1.** The kernel takes submissions of up to **7,680 words** in its present 32 KiB ring. It guards the
  ring's space and publishes the limit as the registry property `XenosGPUSubmitWords`. 4,096 stays the size every
  program may count on.
- **The limit near 7,800 (section 4).** The present ring allows at most 7,815 words. That is 135 words (1.8 %) more
  than 7,680 and leaves no room for the kernel's own words to grow, so 7,680 stays the proposal.
- **A larger ring (section 5)** would take a private ring constant, two register-field values, and a new layout of the
  reserved 64 KiB. Its size has never run on this console. It is worth it only if `gpu`'s counting shows a band above
  7,680 words.
- **How the plug-in learns the limit (section 6).** It reads the property in one place, libxenos'
  `xenos_open`, which is `gpusys`'s. It falls back to 4,096 when the property is absent, so every pairing of an old or
  new kernel with an old or new plug-in works. The plug-in and the kernel now ship in different archives.
- **Not known.** Whether 7,680 takes the four refused frames: no whole-band count exists (section 3).

## 2. What depends on the 4,096 words

| What | Where | Bound to the 4,096 by | With 7,680 |
| --- | --- | --- | --- |
| The kernel's copy of a submission | `XenosGPU_Submit.cpp:42`, `:56` | `kXenosCheckMaxWords * 4` | 30 KiB instead of 16 KiB, allocated once at start: 14 KiB (3.5 pages) more of Tiger's wired memory [counted] |
| The ring | 8,192 words (`include/XenosRegs.hpp:15`), `RB_CNTL` `XenosGPU_Ring.cpp:21` | nothing: no code ties the two [read] | the submission + 376 words, at most 8,056, in a ring drained before each write (interface 5.2) [counted] |
| The checker's loop | `XenosCommandCheck.c:419-484` | only the refusal above the limit, `:441-442` | its state (`CheckState`, `:59-68`, about 800 bytes on the stack) has no array sized by the count [read]; its time grows with the words [inferred] |
| The time with the gate held | `XenosGPU_Submit.cpp:79-207`, through the gate (`:217`) | copy, check and ring stores grow with the words [inferred] | see below |
| Interrupts off | only the flips' register writes, `XenosGPU_Flip.cpp:57-76`, `:217-223` [read] | nothing | unchanged: a submission never turns interrupts off [read] |
| The heap lock | `XenosGPU_Submit.cpp:122-131`, `:196-204` | nothing: it walks the 1,024 allocation slots, not the words [read] | unchanged |
| libxenos' context slots and precheck (`gpu`'s) | `libxenos/xenos_context.h:32`, `xenos_context.c:25`, `:139` | `XENOS_CONTEXT_SLOT_WORDS = 4096` | unchanged (the slot holds 4,096; the precheck never sees more) [read] |
| The App GLD (`gpu`'s) | `xenos_raster.h:127`, `xenos_gld_app_gpu.c:27-28`, `:264`, `:355` | `XR_PART_WORDS == kXenosCheckMaxWords` at compile time | unchanged until A2 (decision 50 (d)) |
| The desktop GLD, six tools, `xenos_tests.h` (`gpu`'s) | literals (the interface 5.3) | their own literal | unchanged; still right, since 4,096 stays the floor |
| The checker's host test (`gpu`'s) | `tools/gpu/test-command-check.c:100-101` | expects a refusal at 4,097 | must change in the same step as the checker (section 7) |
| GPU memory | heap allocations, outside Tiger's memory (`XenosGPU_Memory.cpp:5-6`) [read] | | unchanged |

**The time with the gate held**, for one submission of N words [inferred from `XenosGPU_Submit.cpp:108-192`]:
- the copy of N words by uncached loads [not known per word on the Xbox];
- the check, in one pass, with up to 32 fetch slots × up to 1,024 regions searched at each draw [not known on the Xbox];
- the drain wait, up to 100 ms, as now;
- the ring stores of N + 376 words. At the 118 MB/s of uncached 32-bit stores measured from user space (E-02,
  `docs/gpu-driver-plan.md:91`, `:3090`), 8,056 words take about 0.27 ms [inferred].

The present timer and every other client wait while the gate is held; nothing else does.

## 3. What size a Quake 3 band needs

From row 161's logs (`gpu-work/q3-161-a` to `-c`, `gld-timedemo.log`, the "app bands" lines, counted by a script in
this thread's scratch space; the fields at `xenos_gld_app_gpu.c:387-395`; every GPU frame of the first 256 is told):

| Run (r46g) | GPU frames told | Fullest 32-row strip at the finest plan (words with C's margin): median, p90, p99, max | Refused as too long: told frame (words C wanted, strip) |
| --- | --- | --- | --- |
| (a) margin 64 | 93 | max 4,079 | 1 (4,104, strip 5) |
| (b) margin 8 | 137 | not counted apart | 1 (4,102, strip 5) |
| (c) margin 8, depth gpu | 247 | 2,251, 3,183, 4,090, 4,095 | 1 (4,102, strip 5), 242 (4,106, strip 8), 244 (4,109, strip 0), 246 (4,101, strip 3) |

- The told frames count GPU frames. The row names the same four by the glue's numbers, 4, 0xf7, 0xff and 0x108
  [inferred from the matching counts: four refusals, four "app depth move"].
- In (c), 8 frames had a fullest strip of 3,900 words or more, and 7 frames 4,000 or more.
- **What is missing (from `gpu`, by the lead, 10:10):** no whole-band count exists. C stops at the refusal, so
  4,101 to 4,109 are lower bounds, and no call stream of those frames is recorded. `gpu` builds a counting mode into
  its next build. Until it reports, 7,680 is 1.87 times the largest lower bound: a margin, not a proof.
  If a band needs more, `gpu`'s 16-row bands remain the second line (decision 50 (b)).
- How many submissions a frame needs: in (c) up to 21 parts (submissions, each followed by a wait,
  `xenos_gld_app_gpu.c:379-385`); bands median 2, at most 15.

## 4. The limit in the present ring: 7,680 or about 7,800

The ring holds 8,192 words. One submission may write at most 8,191 of them: at 8,192 the write pointer would equal
the read pointer, and the command processor would see an empty ring [inferred]. The kernel adds 376 words: 196
before, and 15 + the display state's 165 after [counted, the interface 5.2]. So **N ≤ 7,815**.

| | 7,680 (proposed) | 7,815 (the most the ring allows) |
| --- | --- | --- |
| Words more than today | +3,584 (+87.5 %) | +3,719 (+90.8 %) |
| Room for the kernel's own words to grow | 135 words | none |
| The copy buffer (wired, allocated once) | 30 KiB (+14 KiB) | 30.5 KiB (+14.5 KiB), or the ring's 32 KiB [counted] |
| Ring stores per largest call | 8,056 words, about 0.27 ms | 8,191 words, about 0.28 ms [inferred, E-02] |
| What a change of the display state does | nothing, up to 135 more words | the limit must shrink, and a plug-in sized to 7,815 then gets refusals |
| Against the largest known need, 4,109 | 1.87 times | 1.90 times |

- **Cost and risk of about 7,800** [inferred]:
  - The 135 words buy 1.8 % more per submission.
  - The price: the published limit becomes a function of `initDisplayState`'s length (`XenosGPU_Ring.cpp:373-492`).
    A later kernel that adds one register to the display state or to the saved set (`XenosGPU_Submit.cpp:27-32`) must
    publish a smaller number. A plug-in tested with 7,815 would then meet a different limit on the next kernel.
  - That only works if every plug-in reads the limit at run time (section 6) and none compiles it in.
- **Why 7,680:** a round number with a fixed meaning across kernel builds, and room for the suffix to grow. In both
  cases the guard checks the real space (section 7).

## 5. What a larger ring would take

| Step | Where | What |
| --- | --- | --- |
| A ring constant of XenosGPU's own | `XenosGPU.hpp:309`, `XenosGPU_Ring.cpp:25`, `:772`, `XenosGPU_Edram.cpp:95` | today these use `kXenosRingbufferLength` from the shared `include/XenosRegs.hpp:15`, which `XenonCoreGraphics` (`gpu`'s) also uses for its own ring (`XenosController_Setup.cpp:176`, `XenosController.cpp:492`, `:971`, `:2386`, `XenosController.hpp:182`) [read]. So the shared constant must not change. |
| `RB_CNTL`'s size field | `XenosGPU_Ring.cpp:21` | `0x0802000C` is BUFSZ 12, BUF_SWAP 2, NO_UPDATE (field masks at `XenonCoreGraphics/src/adreno_common.xml.h:189-209`) [read]. BUFSZ 12 matches 2^12 quad words = 32 KiB [inferred]. 13 would be 64 KiB, 14 128 KiB [inferred]. |
| Alignment | `XenosGPU_Ring.cpp:165` ("The CP needs the ring aligned to its size") | the heap's base 0x08200000 is aligned to 2 MiB, so a ring at heap + 0 fits either size [counted] |
| The reserved layout | `XenosGPU_Memory.cpp:16` (`kHeapReserved` 0x10000), `XenosGPU_Ring.cpp:94-100`, `:1075` | marker, vertices, fence page, tiled input (64 × 16 pixels, `XenosTiledTestPattern.h:6`) and the boot mark move above the ring. Reserved 0x18000 (64 KiB ring) or 0x28000 (128 KiB). The managed heap shrinks by 8 or 24 of its 30,192 pages [counted]. The boot mark may move: it matters only within one boot (`XenosGPU_Ring.cpp:1066-1073`) [inferred]. |
| Zeroing and the Tiger-memory path | `XenosGPU_Ring.cpp:140-142`, `:165-187` | larger loops; the old path (key `XenosGPUTigerMemory`) asks for twice the ring in contiguous memory |
| The copy buffer | `XenosGPU_Submit.cpp:42` | up to 64 KiB or 128 KiB wired |
| The limit then | | 16,384 − 377 = 16,007 words (64 KiB) or 32,768 − 377 = 32,391 (128 KiB) [counted] |

- **Not known:** whether Xenos' command processor runs a ring of another size. No size but 32 KiB has run on this
  console, and the early stalls at ring dword 0x400 (`XenosGPU_Ring.cpp:1044-1045`) show that the ring held surprises
  before.
- **The failure would be soft** [read: `XenosGPU.cpp:157-161`, `XenosGPU_Ring.cpp:1117-1135`]: a start that fails its
  markers ends in "command processor FAIL", and the CPU refresh keeps the display. That boot simply has no GPU.
- **The test:** a boot of its own (a `gs2` entry). Pass: the three marker lines PASS, then submissions above 7,815
  words.
- **When:** only if `gpu`'s counting mode shows a band above 7,680 words, and the 16-row bands do not carry it.

## 6. How the plug-in learns the limit

From now on the kernel comes in the boot archive and the plug-ins come installed on the disk, so any pairing can meet
(decision 49). Today a program cannot ask (the interface, E1).

**The rule.** 4,096 words is the floor every kernel takes, now and later. A program may send more only after the kernel
has said so at run time. No program compiles in a number above 4,096.

| Kernel | Plug-in | Result |
| --- | --- | --- |
| today's | today's | 4,096, as now |
| A1 | today's | 4,096: nothing changes |
| today's | A2 | the property is absent, so 4,096: works as today |
| A1 | A2 | 7,680 |

**Two ways to say it:**

| | (a) A registry property `XenosGPUSubmitWords` on the XenosGPU service (decision 50) | (b) A method "Limits" (number 10) of the GPU client |
| --- | --- | --- |
| Reader | `IORegistryEntryCreateCFProperty` on the service `xenos_open` already finds (`xenos_client.c:13`), then `CFNumberGetValue` | `IOConnectMethodScalarIScalarO`, up to 6 values out (limit, version, …) |
| Needs | CoreFoundation, which the GLDs and tools already link (`XenosGLD/make-gld.sh:57`, `:61`, `:67`, `:77`, `:81`) [read] | a `shared:` commit of `XenosGPUProtocol.h` |
| An old kernel | no property: 4,096 | no method 10: the table returns nothing (`XenosGPUClient.cpp:72-74`), which the caller sees as `kIOReturnUnsupported` [inferred, as `XenosAccelSurface.cpp:113` says]: 4,096 |
| Visible to `ioreg` and to test scripts | yes | no |

**Proposed:** (a), read in one place.
- `xenos_open` (`gpusys`'s) reads the property once and keeps it in `XenosClient` (`xenos_client.h:14-17`) as
  `submitWords`.
  - If the property is absent, not a number, or below 4,096, the value is 4,096. Anything above the copy buffer's
    ceiling is cut to the ceiling.
  - Programs ask `xenos_submit_words(&client)` and never the registry themselves.
- `xenos_submit` refuses above that number before the kernel call, with `kIOReturnBadArgument`. A plug-in's mistake
  then shows without a kernel call [inferred].
- `XenosClient` grows by one field. Every program compiles libxenos from source (`XenosGLD/make-gld.sh:55`) [read],
  so no binary mixes old and new layouts [inferred].
- **Later limits** follow the same rule: a property each, and an absent one means today's value. A version number
  is not needed while every limit has a floor [inferred].
- **(b) stays possible** if CoreFoundation is ever unwelcome in a reader.

**The eight literals** (the interface 5.3; all `gpu`'s) stay correct under the rule, because they ask for at most the
floor. Each changes only if its program wants more:
- the App GLD by A2 (decision 50 (d));
- perhaps the desktop GLD's `kBatchWords` (`xenos_gpu_exec.c:219`), whose updates took up to 191 batches each
  (queue 80) [inferred].

## 7. A1 in detail (the change, if the lead gives the word)

1. `XenosCommandCheck.h` (shared): a second constant, `kXenosCheckLimitWords = 7680`, "the most a kernel checks".
   `kXenosCheckMaxWords` stays 4,096 and now means "the most every kernel takes".
2. `XenosCommandCheck.c:441-442` (`gpusys`'s; a rule change through a `shared:` commit both threads read): refuse
   above `kXenosCheckLimitWords`.
   `gpu`'s test `tools/gpu/test-command-check.c:100-101` expects a refusal at 4,097 and must change in the same step:
   - 4,097 and 7,680 words accepted;
   - 7,681 refused.
3. `XenosGPU_Submit.cpp`:
   - the count test (`:88`) and the copy buffer (`:42`, `:56`) use `kXenosCheckLimitWords`;
   - a ring-space guard before the drain wait: refuse with `kIOReturnNoSpace` unless 196 + N + 15 + the display
     state's words is at most 8,191.
   The display state's words are counted once at start, from `_ringWrite` before and after `initDisplayState`
   (`XenosGPU_Ring.cpp:1055`), so the guard cannot go stale.
4. `XenosGPU.cpp`, at `start` before `registerService` (`:203`): `setProperty("XenosGPUSubmitWords", 7680, 32)`, only
   if the heap and the submission are ready (`:197-201`). `XenosAccel` in the same archive already calls this form
   (`XenosAccel.cpp:141`); G1 below compares the imports.
5. `libxenos/xenos_client.[ch]`: section 6. It can land before the kernel: against today's kernel it reads 4,096.

**Why no new hardware behaviour** [inferred]:
- A submission already writes up to 4,472 ring words, and the write position continues after the last one
  (`XenosGPU.hpp:307-312`). So submissions already wrap the ring's end and cross all eight of its 4 KiB pages.
- What is new: up to 8,056 ring words between two drains.

**Risks:**
- A new XenosGPU build in a test archive, on a boot of its own.
- Longer gate holds for large submissions (section 2).
- The guard is new code on every submission (a few instructions).
- `gpu`'s checker test changes in the same step.

## 8. Ways weighed and not proposed

- **B, a batch of any size fed into the ring in pieces under one gate hold.**
  - Gains: no ceiling, and EDRAM is kept.
  - Risks:
    - new ring-space logic;
    - the gate held for the GPU's whole execution of the batch;
    - hang detection cannot run meanwhile (it lives in the present timer), so the piece wait needs its own bound;
    - whether the read pointer passes a `WAIT_UNTIL` early is [not known] (the interface 5.6).
- **C, an indirect buffer:** the kernel copies the checked words into a heap buffer only it maps, and puts
  `CP_INDIRECT_BUFFER` (opcode 63) in the ring. It has never been sent on this console: its alignment and size limit
  are [not known], and it needs an experiment of its own.
- **D, a band over two submissions with the kernel keeping EDRAM:** a lease that holds the present and the other
  clients, and a change of the state contract. `gpu` has taken it off its plan (decision 49).
- **A larger ring:** section 5.

## 9. Tests on the host and on the G5 (before any staging)

On this computer (host lane):
- **H1.** The checker with the new constants. `gpu`'s `tools/gpu/test-command-check.c`, changed with step 2, built and
  run: 4,097 and 7,680 words of `NOP` accepted, 7,681 refused as `kXenosCheckTruncated`, everything else as before.
- **H2.** The ring arithmetic, as a host test in `XenosGPU/test/` (`gpusys`'s). For every start position 0 to 8,191,
  prefix + N + suffix, written with the wrap of `XenosGPU.hpp:307-312`, must end with the write pointer not at the
  start. N runs up to 7,680, with a display state of 165 to 300 words. The guard refuses exactly where it must.
- **H3.** The display state's words counted from `initDisplayState`'s source by a script: 165. On the Xbox the start
  logs its own count once (criterion 3).
- **H4.** `xenos_client`'s reading of the property against a fake: absent, not a number, 1,000, 4,096, 7,680 and
  100,000 must give 4,096, 4,096, 4,096, 4,096, 7,680 and the ceiling.

On the G5 (`~/osx360-build/gpusys/`; 2 processors, the load checked first):
- **G1.** XenosGPU built from clean with the command line of `docs/handoff-gpu.md:51`. Its undefined symbols
  (`nm -u`) must equal b23's (`e76b98e`), or each must be imported by a kext of `XL3S.MKE` (CLAUDE.md, section 12).
  No 64-bit division.
- **G2.** H1 and H4 again on the G5 (big endian, GCC 4.2.1).
- **G3.** The checker timed on the G5 at 4,096 and 7,680 words, relative numbers only. The time per word at 7,680
  must be at most 1.1 times that at 4,096.

## 10. The archive and a draft queue row

**The archive, by the composition rule (`CLAUDE.md`, section 9) and decision 34** (`coordination/decisions.md:1166`).
The names were reserved by the lead at 10:09 (decision 50 (c); `THREADS.md`, section 6): `XGS1.MKE`, `GS1.ELF` (the
lead makes it from `L3S.ELF`), entry `gs1`, `kboot.conf.before-gs1.bak`.
1. Unpack `XL3S.MKE` (`e50f827d…`). Replace only XenosGPU's executable with G1's build.
2. Keep XenosGPU's `Info.plist` from `XL3S.MKE`, with only `CFBundleVersion` changed to the new build's number.
3. Compare the `IOKitPersonalities` dictionaries key by key, old against new; they must be equal.
4. Repack as `XGS1.MKE`.
5. Run Tiger's `mkextunpack`: every executable except XenosGPU must be byte for byte as in `XL3S.MKE`.
6. Run Tiger's no-load link check of the new XenosGPU. This is a look without a restart, under `gpusys`'s claim.

**Draft row** (the lead numbers it; owner `gpusys`, the lead stages):

> **`gs1`: submissions of up to 7,680 words (A1).** `XGS1.MKE` = `XL3S.MKE` with only XenosGPU's executable replaced
> (personality keys equal), `GS1.ELF`, entry `gs1`, outside the menu.
> - **Part 0** (no restart, under a claim): Tiger's checks as above.
> - **Part 1** (a sitting: the owner at the console for one start by eject and, if needed, a power cycle; the lead
>   stages; no other change on the stick): boot `gs1`, then under the claim, user space only, `gpusys`'s submission
>   test tool (in `XenosGPU/test/`) and the health script.
> - **Part 2:** the way back by the default's stick scripts, and a start of `l3s`.
>
> **Criteria, before the run:**
> - (1) The boot reaches the desktop. `xbox-health.sh` PASS (SSH, WindowServer, Finder, Dock, Ethernet, audio).
> - (2) XenosGPU's start lines show the command processor PASS, and the EDRAM training and the GPU heap as on `l3s`.
>   `ioreg` shows `XenosGPUSubmitWords` = 7680.
> - (3) The display state's words, counted at start and logged once, are 165.
> - (4) Batches of `NOP` packets of 1, 4,096, 4,097, 6,144 and 7,680 words, 1,000 of each size: every one accepted,
>   every fence complete within 100 ms, and `Status` lost = 0 throughout.
> - (5) 7,681 words: `kIOReturnBadArgument`; the kernel's refusal count is unchanged (refused before the check), and
>   no "refused a batch" line appears.
> - (6) While the 5,000 batches run, `Status` frames rise by at least 30 a second.
> - (7) Submit to Wait's return, median and maximum per size, recorded. 7,680 words take at most 2 × the median of
>   4,096 words.
> - (8) No "GPU hang" and no "stall" line in `system.log` during the run.
> - (9) Wired pages recorded before and after (`vm_stat`). XenosGPU's own growth is 3.5 pages [counted]; no bound.
> - (10) After the way back: `l3s` boots, health PASS, the stick's default is `l3s`, and the checksums of all
>   pre-existing files are unchanged (`CLAUDE.md`, section 10).
>
> A2 is tried on `gs1` only, in `gpu`'s own row (decision 50 (d)).

## 11. Can it ride on the restart sitting being prepared?

Only if everything below is done before the sitting:
- the lead's word to build;
- steps 1 to 5 of section 7;
- the step of `gpu`'s checker test, agreed with `gpu`;
- H1 to H4 and G1 to G3;
- the submission test tool;
- `GS1.ELF`;
- part 0.

If anything is open at the sitting, `gs1` waits for the next one (decision 50 (e)). A1 changes nothing a program sees,
so waiting costs only A2's start [inferred].

## 12. Not known, and what would show it

| What | What would show it |
| --- | --- |
| The words of the four refused bands, and the largest band of the timedemo | `gpu`'s counting mode (decision 50 (b)) |
| Whether Quake gets faster with fewer, larger submissions | `gpu`'s A2 row: parts per frame, wait and first-call-to-end medians against row 161 (c) |
| The cost of the uncached copy-in per word, and of the check, on the Xbox | criterion (7) |
| Whether the command processor runs a ring of 64 or 128 KiB | only for section 5: a start on a `gs2` boot |
| Whether the read pointer passes a `WAIT_UNTIL` early | only for B |
| An indirect buffer on this console | only for C |
