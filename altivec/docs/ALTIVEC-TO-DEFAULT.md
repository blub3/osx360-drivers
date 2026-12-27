# AltiVec in the default: where it stands, and what is missing

`altivec`, 2026-12-27. Written for the owner's question of this morning, on the lead's message of 08:48. It builds on
`altivec/R3-DEFAULT-PROPOSAL.md` (branch `altivec/r3-proposal`, 2026-12-14). Marks: [m] measured, [r] read in a
source or record, [i] inferred. "The 22" are the forms that trap on this processor.

**In short.** The default has AltiVec off, and it costs nothing there. AltiVec has run on this machine only on test
entries with one processor. The emulator is written, tested, and ran 23 minutes at the desktop without a fault
("super slow but working", the owner's words then). What stands between it and a test entry on today's three
processors is a reviewed kernel change that has never run, two firmware bytes, three facts to settle, and a sitting. What stands between a test entry and the
default is speed, which is not measured yet.

## 1. The track, step by step

| Step | What | State | Where |
|---|---|---|---|
| AV-1 | Reference results of every AltiVec form on the G5 | **Done** 12-05: 175 forms on fixed and random inputs; two runs identical; a planted wrong value found | `altivec/reference`; `reference/g5.txt` |
| AV-2 | The kernel lets programs use the vector unit | **Done for one processor.** Tiger's own save and restore ran on `avcold` (12-07) and `lap1` (12-13) [m]. The kernel's own 1,005 vector words hold none of the 22 [r]. **Never run with more than one processor** | firmware table bytes; Tiger's own code |
| AV-3 | Census on the console | **Done** 12-07, the owner at the console: of 175 forms, 150 equal the G5, **22 trap** (all multiply and sum), 3 differ where the manual allows it (`vsl`, `vsr`, `vlogefp`) [m] | `altivec/census`, `census/results/sitting-2026-12-07/table.md` |
| AV-4 | Emulator, exact to the bit | **Done** 12-06: 32 forms, 50,331,648 cases against the G5, 0 mismatches; the saturation bit checked [m] | `altivec/emulator`, `emu/av_emu.c` |
| AV-5 | The emulator on the kernel's trap | **Done for one processor.** In user mode on the G5: 35 of 35 forms forced to trap, bit for bit [m]. In the kernel, `platform`'s hook (d11 to d28): on `avcold` 32.2 million words emulated, 3,594 of them while the unit was off, 0 refusals, 0 mismatches; on Leopard 162.3 million [m]. For three processors: a fix of the "unit off" path, `altivec/mp-cold-fix` `26186eb`, host tests PASS, reviewed by `platform` 12-15 ("no defect found"), **never run in a kernel** | `platform/av6-cold` `9084ffc`, `platform/leo5-pmtree-av` `168611a`; `main` has no hook |
| AV-6 | End of the G3 disguise | **Not started** beyond the test entries. Only the firmware bytes were tried; programs built for G4 or G5 are still refused (below) | — |
| AV-7 | Speed: count traps, rewrite hot ones | **Counted only.** 31,800 emulated words a second at the desktop, 7.5 % of the time in the hook; 2.28 to 2.37 µs per word in the hook alone [m]. The whole trap, and which code traps most, are not measured | R3 proposal, section 2 |
| AV-8 | The system's copy routines on this processor | **Half.** With AltiVec on, Tiger picks `bcopy_970`, `memset_g5` and `bigcopy_970` [m, `avcold`]; their speed on this processor is not measured. Without AltiVec (the default) measured tonight: `fastcopy` is 3.2× Tiger's `memcpy` [m] | `altivec/copybench`, `RESULTS.md` |

**The games.**
- Quake 3: its own code holds none of the 22. Only the separate `Quake3 10.2 G4.app` has 4 of them [m, row 142].
- The second game: none in its code [m, the survey of 12-26]. Its only vector code is the C++ runtime's save and restore,
  taken only when `hw.vectorunit` answers non-zero.
- So neither game needs AltiVec. With AltiVec on, the system libraries they load would take their vector paths:
  2,425 of the 22 in Quake 3's 81 libraries, none in OpenGL [m].

## 2. What is missing before a test entry can switch it on behind a key

| Piece | What | Owner | State |
|---|---|---|---|
| K1 | XenonPlatform with the hook: the current default's XenonPlatform plus d11, d26's thread offsets and `26186eb`, both keys (`XenonAltiVecEmulate`, `XenonAltiVecColdEmulate`) off unless the test mkext sets them | `platform` (`altivec` wrote `26186eb` for them) | the parts exist on branches; not composed |
| K2 | Platform's three facts before a row: (a) PIR 2 and PIR 4 carry the AltiVec bit in their own feature word; (b) `real_ncpus` on the test entry; (c) everything else the new XenonPlatform changes against the default's | `platform`; `altivec` read (b) and (c) | (a) open: a look on the test entry. (b) read: `XenonCPU::start` registers a processor with Tiger only for the threads in XenonPE's mask (`XenonCPU.cpp`:64-66, :117 in `main`), so 3 on the default's 0x15 [r]; a look confirms it. (c) read: the default's XenonPlatform is built from `bdee019`; up to `168611a` come the hook's six commits (d8 to d26) and two others: `f8286ad` (grade_binary routed on Tiger only) and `168611a` (the power tree by nub, behind a key that is off) |
| K3 | The firmware: `L3T.ELF` with the 2 bytes of the processor table (features `0x90088090` to `0xD0088090`, caps `0x12` to `0x13`), as in `AVCOLD.ELF` | `firmware` | done once for one processor; not for `l3t` |
| K4 | A test archive: the default's `XL3S.MKE` with only XenonPlatform replaced (rule 9), the keys on in it; Tiger's no-load link check; a new entry `l3v` on the stick (section 10) | `platform`; the lead reserves the names; the desk holder stages | not started |
| K5 | The G5 references for the runs (three copies at once, a load that moves threads between processors) | `altivec` | **done on the G5** 12-27: three copies at once of `b2b -cold`, `b2b -yield` and `avtest` each equal the stored references; `avmig`'s reference stored (part 5) |

**What the end of the G3 disguise changes for programs** [m on `avcold`; r]:
- `hw.vectorunit` becomes 1. Apple's libraries (CoreGraphics, vImage, QuickTime, libJPEG, ColorSync and others) take
  their vector paths, which hold 2,592 of the 22 in the words Tiger runs at start. Each of those traps and is
  emulated.
- The copy and clear routines change from tonight's measured ones to the G5's vector ones. Their speed here is not
  known.
- Programs that look at `hw.vectorunit` choose their AltiVec code.
- 3 forms give other values than on the G5 where the manual leaves them open [m]. A program that relies on the G5's
  exact bits there gets other values. Nothing can change that.
- **Not covered by the key:** programs built only for G4 or G5 stay refused. XenonPlatform's `wrapGradeBinary`
  refuses CPU subtypes 7400, 7450 and 970 (`3be406d`, still in `main`) [r]. Lifting that is a second, separate step. Section 8 reads why, in xnu's source, and what it would take.
  Fat programs would then pick their G4 or G5 part, and how often those use the 22 is not known.

## 3. The shortest honest order of sittings to a first test entry

No sitting before K1 to K5 stand. Each sitting needs the owner's own words, because it is more than one processor on
a test entry (rule 12). **A panic leaves nothing behind:** every step writes its state to the log first.

| Sitting | What runs | The owner does | What can go wrong |
|---|---|---|---|
| S1, 2 restarts | stage `l3v` (section 10); start it; V1 (hook installed, `hw.vectorunit` 1, three processors, HEALTH); V2 correctness against the G5 with three copies at once; V3 counters; 10 minutes at the desktop; back to `l3t` | says the words; starts XeLL or the eject button twice; 10 minutes at the desktop and a verdict; a power cycle if it hangs | boot stops or panics (the hook's install, the table bytes): restore `kboot.conf` from the `.bak`, cold boot; programs crash with "illegal instruction" (as on `avtold`, 12-07): stop, record the word; a hang with three processors: nothing more, the owner's photo |
| S2, 1 or 2 restarts | speed V4 against `l3t` on the same boot kind (launch times, `cgbench`, Quake 3's demo); can share S1's boots if both kinds match | the same starts; nothing at the desktop | slower than `l3t`: then AltiVec stays a test entry, and AV-7 comes first |
| S3, a night (420 min) | the soak V6: 420 minutes under load, all three processors emulating | the words for the night; the morning restart | a hang or a fault: the run says how often, not why |

V1 to V6 are in the R3 proposal, section 4, with their numbers. One change: the base is now `l3t`, not `l3s`.

## 4. What must be shown before it can be proposed as the default

| | Criterion |
|---|---|
| D1 | **Correct against the G5:** `avtest`'s 175 forms on each of the three processors, bit for bit except the 3 known; the cold and yield tests (61 lines each; yield runs each form 20 times, 460 runs) in three copies at once, and the migration load (part 5), all equal to the G5's. The estimates cannot be bit for bit (section 6); the proposed wording for them is in section 9, and the lead decides |
| D2 | **No refusal:** `Mismatch` and every `Refused` counter 0 over every run; `ColdClaimed` above 0 in the migration load, or the fix is not shown |
| D3 | **No tested program slower** than on `l3t`, by medians of three runs: Finder, TextEdit and Preview launches, `cgbench`, Quake 3's demo frame rate, the second game if it runs, the processor time of iTunes and QuickTime playing a fixed file, a Safari page. The allowed spread is `l3t`'s own over three runs, and never more than 5 % (R3's V4 allowed 10 % only to go on testing). A slower one either gets the G3 path by a rule, or AltiVec does not go to the default |
| D4 | **A night without a fault:** 420 minutes under load with 0 hangs, 0 panics, 0 new crash reports and D2 held. That shows a mean time to a hang above 140 minutes (95 %), no more |
| D5 | **The owner's eye:** the desktop not slower to the owner than `l3t`, and sound clean |
| D6 | **The way back:** `l3t` in the menu, and the new entry's restore tried once |

## 5. What I can build and test now, without the console

1. **A migration load** (`avmig`, `altivec/avmig/`): more threads than processors. Each loads fixed inputs, gives
   the processor away, then runs one of the 22 as its first vector word, and every result is checked. On the test
   entry this makes threads move between processors while the unit is off, so `ColdClaimed` must rise. **Done on
   the G5** (`7aa788b`): 120,000 iterations with 0 mismatches, two runs identical, a planted fault found exactly,
   a lost register caught every time; the reference is `avmig/reference/g5-t6-n20000.txt`.
2. **The G5 references** for three copies at once of `avtest`, cold and yield (K5): **done** 12-27, all equal to
   the stored single-run references (`b2b` `46ec0183`, the build of `ec7d0e8`; `avtest` `dd5f33e7`).
3. **Platform's facts (b) and (c) by reading:** done, in K2. (a) needs a look on the test entry or the firmware's
   source.
4. **Later, for D1 and D3:** a comparison of Apple's vector libraries (vImage, vDSP, CoreGraphics) with fixed inputs,
   run on the G5 with and without AltiVec. AV-8's copy routines on the Xenon can only be timed on the test entry.

No estimate in days is given: the speed (D3) is the unknown that decides, and it has not been measured.

## 6. Finding of 2026-12-27: the Xenon's estimates are not the 970's

V2 on `l3v` (row 224) failed at `avtest` (`results/v2-xbox-2026-12-27-l3v/`). In each of three byte-identical
copies, 56 lines differ from the G5. All are in estimate instructions, which run on the Xenon's own unit and never
reach the emulator. The census of 12-07, with its own inputs, had found only `vlogefp` different. `avtest`'s 288
inputs, in both NJ modes, show all four estimates differ (`tools/estcmp.py`, the error against the exact value
in double precision):

| Instruction | Lines (of 97) that differ | Normal results: worst error, 970 / Xenon | The manual's bound | Results that are not normal |
|---|---|---|---|---|
| `vexptefp` | 52 (NJ 0: 27, NJ 1: 25) | relative 2.2 % / 0.42 % | 1/16 (6.25 %) relative | 2 elements: see below |
| `vlogefp` | 79 (40, 39) | absolute 0.024 / 0.0047 | 2^-5 (0.031) absolute | none |
| `vrsqrtefp` | 2 (2, 0) | relative 3.6e-4 / 1.7e-4 | 1/4096 (2.4e-4) relative | none |
| `vrefp` | 2 (2, 0) | none differ | 1/4096 relative | 2 elements: see below |

- **Where the results are normal numbers, the Xenon's estimates are mostly closer to the exact value** than the
  970's: in 80 of 90 differing elements of `vexptefp`, 146 of 181 of `vlogefp`, and 2 of 2 of `vrsqrtefp`. Its
  worst error is the smaller in each, and all of its results keep the manual's bound. One element is beyond the
  bound on the **970**: `vrsqrtefp` of the smallest
  denormal (x = 0x00000001, NJ 0), 970 0x64b4f484 (error 3.55e-4), Xenon 0x64b4fd00 (1.72e-4).
- **The 4 lines `avcompare.py` called wrong**, read to the bit (manual pages 6-67 and 6-122):
  - `vrefp` of ±FLT_MAX (0x7f7fffff, 0xff7fffff), NJ 0. The exact result 2.938736e-39 is a denormal: 0x200000
    units of 2^-149 plus 0.125. The 970 gives 0x00200041, the Xenon 0x00200042, relative errors 3.09e-5 and
    3.14e-5. The manual's bound leaves out only the results ±0, ±∞ and QNaN, so it applies to denormal results,
    and **both keep it**. The verdict "wrong" is `avcompare.py`'s own rule (a zero or denormal must be equal),
    stricter than the manual.
  - `vexptefp` of x = -127 (0xc2fe0000) and x = -149 (0xc3150000), NJ 0. The exact results 2^-127 (0x00400000)
    and 2^-149 (0x00000001) are denormals. The manual asks for an exact result when the input is a whole number
    and the result is not 0 or +∞. Only with NJ 1 does it truncate denormal results to 0. The 970 gives the exact
    denormals; **the Xenon gives +0** (relative error 1, beyond the bound of 1/16). **Here the Xenon departs from
    the manual:** with NJ 0, it flushes `vexptefp`'s denormal results to zero. Those are 2 of the 2 such elements
    among `avtest`'s inputs.
- **What it means:** a thread starts with NJ 1 on Tiger (`avtest`'s "vscr at start 00010000"). There the manual
  itself asks for the zero, so the departure shows only in a program that clears NJ and takes `vexptefp` of a
  number at or below -127. Elsewhere the estimates differ from the 970's in the low bits, as the manual allows.
- **For D1 to D6 this is an open point until the lead decides:** D1's "bit for bit except the 3 known" cannot
  hold for the estimates. A D1 that compares them by the manual's bound, and names the `vexptefp` departure,
  would need to be written before its run. None of the differences is in the emulator: every line of the 22
  emulated forms equals the G5's.
- **The proposed wording** (12-27, on the lead's job of 13:26) is in section 9, with the criteria of a second S1.

## 7. The 22 in Tiger's own code on the Xbox: a static count (2026-12-27)

This is part 1 of the lead's job of 13:26, after V4 failed with text drawing 94.5 times slower. The full tables
are on `altivec/leopard-scan`, in `altivec/results/tiger-xbox-vecscan-2026-12-27/` (`80e1ad7`). **These are words
in the files, not executions [m]:** a function may hold many words of the 22 and never run. Platform's per-form
counters measure what runs.

- **What was read.** 3,301 Mach-O files of the Xbox's Tiger, all but `/Library/Printers`.
  - 3,298 have the MD5 of the G5's Tiger volume, where they were scanned.
  - 3 differ: CoreGraphics, libGLImage and GLEngine. They are counted from the G5's version until the Xbox's are
    read.
  - The criteria were written first: X1c to X3d pass, X4 is open.
- **46 files hold 18,967 words of the 22:** Tiger's system 12,512 in 33 files; Apple's applications 4,258; other
  makers' 2,197.

| Area | Files with the 22 (words) | Functions with the most |
|---|---|---|
| Text and drawing | CoreGraphics 465 (19 functions), ATS 43, ATSServer 43, ImageIO's libJPEG 154 and libRaw 485, ColorSync 48 | CoreGraphics: `_layer_blit_stack_scanline_altivec` 202 (vmhraddshs 167, vmhaddshs 35), `_vecCGSColorMaskCopyARGB8888` 68 (vmuleub, vmuloub), `_vecCGSScanConvolveAndIntegrate` 43 (vmsumshs 30, vsumsws 12, vmuloub 1), `_vecDownsampleV` 32. ATS: the same `vecCGSScanConvolveAndIntegrate`, 43, and nothing else |
| The Dock and the composite | QuartzCore 188 | 30 sampling functions, vmulouh only |
| QuickTime | QuickTimeComponents 2,131 (209 functions), QuickTime.framework 124, the H.264 AltiVec part 875, Pixlet 964, ProRes 750, MPEG-4, 3GPP and Importers 133 each, AppleVADriver 800 | H.264 (`JVTLib_*`), motion compensation, IDCT, the `icm_*_vec` colour conversions (vmhraddshs) |
| Accelerate | vImage 857 (31 functions), libvMisc 151, libvDSP 34 | `vConvolve_Planar8` 144 (vmsumshm) |
| None of the 22 | QD (QuickDraw), HIToolbox, HIServices, AppKit, WindowServer, libRIP, the Dock, Preview, TextEdit, QuickTime Player, libBLAS, libLAPACK | |

- **No file has a G4 or G5 slice** [m]. So dyld has none to pick (section 8).
- **For row 225 [i]:**
  - The text round cost 2,750 ms more. At V4's 5.2 to 5.9 µs per trapped word, that is roughly 470,000 to 530,000
    trapped words in one round.
  - Among text's own files, the 22 sit only in `vecCGSScanConvolveAndIntegrate` (in CoreGraphics and in ATS) and
    in CoreGraphics' blits.
  - Which of them ran is for platform's counters to show. A round dominated by `vecCGSScanConvolveAndIntegrate`
    would show vmsumshs and vsumsws far above the other forms.

## 8. Why Tiger refuses a G4-only program on the Xbox, and what would have to change (2026-12-27)

Platform's `ppc7400` builds of `avcost` and `cgbench` were refused on `l3v` at 11:07 with "Bad CPU type in
executable" (row 225). Read in xnu-792.24.17, the source of the Xbox's kernel. The kernel's MD5 is `def99c6e…`,
and its own strings name `/SourceCache/xnu/xnu-792.24.17/`. The source is Apple's own, mirrored at
`github.com/apple-oss-distributions/xnu`, tag `xnu-792.24.17`. **The refusal is the project's, not Tiger's:**

1. **Where the error comes from.** `exec_mach_imgact` asks `grade_binary(cputype, cpusubtype)` and returns
   `EBADARCH` when the answer is 0 (`bsd/kern/kern_exec.c`:515-517) [r].
   - `EBADARCH` is 86, "Bad CPU type in executable" (`bsd/sys/errno.h`:216) [r].
   - For a fat program, `fatfile_getarch` grades each slice of the CPU type and takes the highest grade above 0.
     Without one it fails with `LOAD_BADARCH` (`bsd/kern/mach_fat.c`:135-163) [r].
2. **What Tiger's grader accepts.** `grade_binary` (`bsd/dev/ppc/kern_machdep.c`:52-222) switches on
   `cpu_subtype()` [r].
   - On a processor of subtype `CPU_SUBTYPE_POWERPC_970`, which is 100 (`osfmk/mach/machine.h`:328), a 32-bit
     program gets these grades: 970 6, 7450 4, 7400 3, 750 2, ALL 1 (:87-106). A 64-bit program gets 970 8, ALL 7
     (:70-84).
   - So Tiger alone starts a `ppc7400` program on a host of subtype 100. It would on a G3 too: the 750 case also
     accepts 7400 and 7450, "because dropping this would turn the executable subtype into a 'has Altivec' flag"
     (:173-185). That answers an open point of `altivec/README.md`.
   - `cpu_subtype()` is the per-processor value of the processor that runs the exec (`osfmk/ppc/cpu.c`:1094-1098).
     `hw.cpusubtype` is read once, at start (`bsd/kern/kern_mib.c`:365-369) [r].
   - The Xbox reports 100 by the lead's message of 13:26; I have not read it myself. That the three threads'
     per_procs all hold 100 is not read either.
3. **What XenonPlatform does.** On Tiger it routes `_grade_binary` to `XenonPE::wrapGradeBinary`
   (`XenonPlatform/src/PE/XenonPE_Patcher.cpp`:832-833) [r].
   - The wrapper returns 0 for subtypes 970, 7450 and 7400 before it asks Tiger's grader (:669-677). It came with
     `3be406d` (2026-06-30, "PE: Prevent G4 and newer binaries from running for now"). It is in `main`, in the
     default's XenonPlatform and in `l3v`'s [r].
   - So on every entry with this driver, a thin G4 or G5 program gets `EBADARCH`. A fat program runs its 750 or ALL
     slice, and one with only G4 or G5 slices is refused.
4. **What it does not cover: libraries.** Tiger's dyld picks the slice of a fat library and checks a thin one
   itself, without the kernel's grader. The Xbox's `/usr/lib/dyld` names `PROJECT:dyld-46.16`; the source is the
   tag `dyld-46.16` of `github.com/apple-oss-distributions/dyld` [r].
   - It reads `hw.cputype` and `hw.cpusubtype` (`src/dyld.cpp`:723-728).
   - For 970 its order is 970, 7450, 7400, 750, ALL (:946-956, `fatFindBest` :1076-1097).
   - It accepts a thin library whose subtype is in that row (`isCompatibleMachO` :1109-1125) [r].
   - So a G4 library or plug-in would load into any program on the Xbox, AltiVec visible or not [i].
   - The scan of section 7 found no G4 or G5 slice in any of the 3,301 files read, other makers' included [m]. So
     today this changes nothing on the disk.

**What would have to change for a G4-only program to start, and whose it is:** only XenonPlatform's wrapper, which is
`platform`'s. For example, on an entry with the emulator, let 7400 and 7450 through to Tiger's grader, behind a key of
its own that is off by default (rule 5).

- 970 is a separate question. A 970 slice may use instructions or behaviour of the 970 that the Xenon lacks (not
  read). It stays refused until that is read.
- **The cost [i]:** every fat program with a G4 slice would then run it instead of its G3 slice (grade 3 or 4 against
  2 or 1). A G4 slice uses AltiVec without asking, the 22 included. No such program is on the disk today [m].

## 9. D1 on the estimates, and the criteria of a second S1 (proposed 2026-12-27, the lead decides)

Criteria only; no run is asked for. They change only those parts of S1 (row 224) that failed as written for reasons
outside the emulator: V2 at `avtest`, and V3d.

**D1, the estimates (proposed wording):**

> In `avtest`'s output on the test entry, the lines of `vrefp`, `vrsqrtefp`, `vexptefp` and `vlogefp` are judged
> against the exact value, not against the G5's bits. An element that differs from the G5's passes when one of these
> holds:
>
> 1. **Within the bound.** The exact value of the operation is a finite non-zero number. It is computed in double
>    precision from the element's float32 input. The test entry's result is finite, not zero, and within the
>    manual's bound of that value:
>    - relative 1/4096 for `vrefp` and `vrsqrtefp`;
>    - relative 1/16 for `vexptefp`;
>    - absolute 2^-5 for `vlogefp`.
>
>    The pages are 6-122, 6-131, 6-67 and 6-69 of the AltiVec manual. The bound holds for denormal results too: the
>    manual sets aside only ±0, ±∞ and QNaN.
> 2. **The named departure.** The element is `vexptefp` with NJ 0, its exact result is a denormal, and the test
>    entry gives +0 (section 6). It is recorded with its count. With `avtest`'s inputs that is exactly 2 elements per
>    copy (x = -127 and x = -149). Another count fails D1.
>
> Every other differing element of the four fails D1, including a ±0, ±∞ or NaN where the G5 gives other bits.
> Outside the four, D1 stays bit for bit: every line equals the G5's except `vsl` and `vsr`, where the manual leaves
> the result open.

- Why the departure is acceptable [i]: a thread starts with NJ 1 on Tiger, where the manual itself asks for the zero.
  The difference is at most 2^-127 in absolute terms, and it lies in the Xenon's own unit, which no setting changes.
- V2's `avtest` output would pass this rule. By section 6's numbers, every normal result and both `vrefp` denormals
  keep the bound, and the 2 `vexptefp` elements are case 2 [i].
- The lead's decision 82 (2026-12-27) took this wording, and V2 and V3d below, as written.
- **Built, 2026-12-27 14:31:** `tools/v2-judge.py` applies the rule, using `estcmp.py`'s arithmetic copied in.
  - On V2's own records (`out/v2/l3v-1/avtest`) it passes, the same in each copy: 32,840 of 32,840 lines equal, 194
    lines of `vsl` and `vsr` set aside, and 277 estimate elements differing from the G5. Of those, 275 are case 1
    (worst relative error `vrefp` 3.14e-05, `vrsqrtefp` 1.72e-04, `vexptefp` 4.18e-03; `vlogefp` worst absolute
    4.72e-03) and 2 are case 2, at x = -127 and -149.
  - The dry run (`tools/v2dry/run-dry.sh`, 31 of 31 as designed) fails each planted fault: an element 1 % off, a
    NaN, one flush put back (case 2 once), one copy unlike the others, a missing, extra, foreign-PID or wrong-frame
    self-test entry, and `RefusedNotMine` +2, +4, or +1 over `yield`.

**V2 for a second S1.** It is V2 of row 224 with V2b's `avmig`, and with these changes:

- **`avtest`** (`dd5f33e7`), three copies at once, must meet all of these:
  - each exits 0;
  - the three outputs are byte for byte equal to each other (they were on 12-27, `5e9aae5f`);
  - every line that does not start with `#` equals `reference/g5.txt`, except `vsl`, `vsr` and the four estimates;
  - the four estimates meet D1's rule above.
- **The self-test's crash entries are named, not banned.** Over the `avtest` step there are exactly two new entries
  per copy, and nothing else, all in `~/Library/Logs/CrashReporter/avtest.crash.log` under that copy's PID:
  - one EXC_BAD_INSTRUCTION at `av_self_illegal + 0`;
  - one EXC_BAD_ACCESS at address 0x100 in `av_stubs + 256`.

  That makes 3 + 3 for three copies. Any other new or grown crash report fails the step. Over the other steps
  there are none.
- **The counters:** `RefusedNotMine` rises by exactly 3 over the `avtest` step (each copy's self-test word, which
  is not one of the 22 and goes on to Tiger) and by 0 over the other steps. The 11 mismatch and refusal counters
  stay at +0 over every step.
- **Unchanged:** `b2b -cold` and `-yield` (61 of 61 lines, three copies); `avmig` as V2b (33 lines but `S` and
  `I hw.model`); 0 SIGILL; 0 "Illegal instruction" lines; the same boot; the stop rules.
- **The script (built 2026-12-27, dry run 31 of 31):** `tools/v2-xbox.sh` records each copy's PID and judges the
  bytes the crash reports gained over each step entry by entry (`v2-judge.py crash`). It checks `RefusedNotMine`
  per step.
- **The entry format, checked 2026-12-27 15:21:** the judge reads a line of asterisks, `PID:`, `Exception:`,
  `Codes: ... at 0x...`, and `Thread N Crashed:` with its frame `0`. An entry it cannot read fails.
  - V2's six real entries in `~/Library/Logs/CrashReporter/avtest.crash.log` on the Xbox passed `v2-judge.py crash
    avtest`: PIDs 2517 to 2519, each one EXC_BAD_INSTRUCTION at `av_self_illegal + 0` and one EXC_BAD_ACCESS at
    0x100 in `av_stubs + 256`.
  - The copy, with the host field and account name cut, stays in a scratch folder.

**V3d for a second S1.** Over the whole boot:

- no new crash report, except V2's self-test entries as named above (process `avtest`, the PIDs V2 recorded, the
  two functions and the address 0x100): 3 EXC_BAD_INSTRUCTION and 3 EXC_BAD_ACCESS for three copies;
- `RefusedNotMine` equal to the number of `avtest` copies run (3);
- every other crash entry of the boot fails V3d.

This is platform's amendment of 11:07 (decision 79), with the PIDs and times replaced by what V2's script records.

## 10. What must hold before `l3q` can be proposed as the default (criteria, 2026-12-27; the lead decides)

Criteria only. They are written before any run of `l3q` and ask for no run. `l3q` is row 232's entry: the vector
unit works for a program that executes vector instructions (`pfAltivec` on, the 22 emulated by the hook), while
everything a program can ask answers as on `l3t` (`kHasAltivec` off; `hw.vectorunit` 0 by the key
`XenonAltiVecHideVectorUnit`). The base of every comparison is `l3t`, the default since 12-15, on a boot of the same
kind. Section 4's D1 to D6 were written for the unit announced (`l3v`). This section takes them over for `l3q`
and changes what hiding the unit changes. Row 232's Q1 to Q5 are the first sitting's steps; they are gates to go
on testing, not this list.

**What `l3q` would give the default, and why that comes first.**

- On `l3t` a vector instruction ends the program with EXC_BAD_INSTRUCTION: with `pfAltivec` off, the kernel takes
  the vector-unavailable trap as an illegal instruction instead of `vec_switch` (platform's reading of 13:37 in
  xnu-792.24.17) [r]. On `l3q` the program runs.
- A program that asks first takes the same path on both entries [r, section 7 and row 232's Q1j]. So the default
  would gain only programs that execute vector instructions **without asking**.
- **None is named yet:**
  - The two games ask: the second game's only vector code is the C++ runtime's save and restore, taken only when
    `hw.vectorunit` is non-zero; Quake 3's own code has none of the 22 [m, section 1].
  - CoreGraphics asks by `hw.vectorunit` [r]. ATS asks by `host_info` and a two-element sysctl whose name I have not
    read; `host_info`'s subtype is 100 on both entries, and text draws on `l3t` without a crash, so its answer
    there is "no vector" [i]. QuickTime's `icm_*_vec` test is not read.
  - The one G4-only program on the disk, Toast Titanium (`i386` + `ppc7400`), stays refused on `l3q`: 0.0.5d32
    leaves `wrapGradeBinary` as it is (section 8) [r]. `Toast Video Player`'s slices are not read.
- **The cost every thread pays** (platform's reading of 13:37, and mine in `osfmk/ppc/lowmem_vectors.s` of
  xnu-792.24.17, read 18:24) [r]: with the AltiVec feature set, every exception that takes the common entry
  `xcpCommon` does vector work, whether or not the thread uses the unit.
  - On the way in (:2048-2064): two vector stores, `mfspr vrsave`, `mfvscr`, `mtvscr`, `mtspr vrsave`, two vector loads.
  - On the 64-bit way out (:3455-3465): a vector store, two loads, `mtvscr`, `mtspr vrsave`.
  - On `l3t` both are skipped (`bf featAltivec,noavec`). That covers the decrementer, page faults and ordinary system
    calls. The `sc` vector sends only the fast traps elsewhere (:368-391); the table's target for an ordinary call
    is not read.
  - Its size on the Xenon is not measured.

So without a named gain, `l3q` is `l3t` with a new kernel path and a cost on every exception. **QD0 decides
whether there is anything to propose.**

| | Criterion, with its number | Measured by | Stands now |
|---|---|---|---|
| QD0 | **A gain, named.** At least 1 program the owner wants that ends with EXC_BAD_INSTRUCTION at a vector word on `l3t` and runs right on `l3q`, each with its record (the crash entry on `l3t`, the run on `l3q`). Or the owner's own words that `l3q` goes to the default for another reason, for example as the base of a later key that lets G4 programs through (section 8; the lead's candidate (c)) | `altivec`: a count of EXC_BAD_INSTRUCTION entries in the crash reports of `l3t` boots, by process and frame only (a look; no account name copied); then that program on `l3q` | **open; no candidate known** |
| QD1 | **Correct for a program that uses the unit:** row 232's Q2 PASS as written (decision 86) on 2 `l3q` boots, the second after the night (QD5): `b2b -cold` and `-yield` 61 of 61 lines, `avmig` 33 of 33 with its `hw.vectorunit` line 0, `avtest` equal to the G5 outside the four estimates and those 388 lines byte for byte as `l3v`'s; 3 copies at once, each exit 0; 0 SIGILL; no new crash entry but `avtest`'s own 3 + 3 | `altivec`, `V2_ENTRY=l3q tools/v2-xbox.sh` (`44a29d2`, dry run 39 of 39) | script ready; 0 of 2 boots |
| QD2 | **No refusal and no mismatch:** the 11 mismatch and refusal counters 0 at the end of every `l3q` boot, the night included. `RefusedNotMine` exactly +3 over each `avtest` step and +0 over everything else on the boot (for row 232 it is only recorded, decision 86; for the default it is judged, because a rise outside `avtest` is a program executing an illegal word, QD0's sign). `ColdClaimed` above 0 after `avmig` (on `l3v`: +90,985 over V2b) | `platform`'s `l3v-check.sh v3` | 0 boots |
| QD3 | **What a program can ask stays `l3t`'s**, on every `l3q` boot: `hw.vectorunit` 0; `hw.optional.altivec` absent; the commpage word 0x00030812 and its AltiVec byte 0x00; Gestalt `ppcf` 0x00000141; `hw.cpusubtype` 100; each equal to the same boot kind's `l3t` (row 232's Q1c, Q1j and Q3's C4). `XenonAltiVecUnitOn` 1, so the entry is told from `l3t` | `platform`, Q1 and C4 | 0 boots |
| QD4 | **No tested program slower than on `l3t`:** section 4's D3 with `l3q` for `l3v`. Medians of 3 runs on each entry, on boots of the same kind: Finder, TextEdit and Preview launches; `cgbench` fills, strokes, images and text; Quake 3's demo frame rate; the processor time of iTunes and of QuickTime Player playing a fixed file; a Safari page; the second game if it runs. The allowed spread is `l3t`'s own over its 3 runs, and never more than 5 %. **Added for `l3q`:** the exception cost alone, an ordinary system call (`getppid`) timed 3 × 1,000,000 times, median per call, `l3q` at most 1.05 × `l3t` | `platform`'s `av-speed.sh` (row 232's Q3 runs once, at 1.10 ×, as a gate); the system-call timer: `altivec`, below | 0 runs |
| QD5 | **A night without a fault:** 420 minutes on `l3q` under row 226's load (`fork-storm.sh`, three `cgbench` loops, `avmig` in a loop, so all three processors emulate and threads move between them): 0 hangs (SSH at most 60 s apart, a gap of 300 s is a hang), 0 panics, 0 new crash entries, 0 "Illegal instruction" lines, QD2 held at every look (every 15 minutes), HEALTH PASS at the end. A pass shows a mean time to a hang above 140 minutes (95 %), the bar `a3p` met before it became the default, and no more | `platform`, row 226 fitted to `l3q`; the owner's own words for the night (rule 12) | not fitted |
| QD6 | **The owner's eye:** row 232's Q5 made a criterion. The owner repeats on `l3q` what they did on `l3v` (Preview zooming and rotating the same picture, the second game's movie, the Dock, iTunes, alert sounds, TextEdit) and on `l3t` before or after it. Pass: in the owner's own words, `l3q` not slower than `l3t` and the sound clean. The forms these execute are recorded (on `l3q` expected near 0 [i]) | the owner; `platform` reads the forms | 0 |
| QD7 | **The way back:** `l3t` stays in the stick's menu; `stick-l3q.sh restore` and a start of `l3t` after it tried once, with HEALTH PASS | the lead, by the boot safety protocol | 0 |
| QD8 | **Both boot kinds:** Q1 PASS on 1 `l3q` boot with the driver cache and 1 loaded one by one, told by `desk.sh state` (rule 12's boot kinds). The start kind (eject or Aurora) is recorded, not judged. A start that hangs at the firmware's last line counts as the owner's 1 in 50 on any entry (14:24) unless it comes twice in a row | `platform`, Q1 | 0 of 2 |
| QD9 | **The proposed bytes are the tested bytes:** the default would get XenonPlatform `700d9673…` and `L3Q.ELF` as run. 0.0.5d32 is built without `main`'s `1e24d06`, and the hook is not in `main` [r, row 232]. If the build for the default differs (a merge of `main`, a key's default changed), QD1 to QD5 run again on the new bytes. The merge into `main` is the owner's OK (section 7 of the working agreement), and so is `L3Q.ELF`'s branch (`firmware/l3q-altivec-quiet`) into the firmware's base branch | the lead | not started |

**QD4's system-call timer (built 2026-12-27 18:26, not run on Tiger yet).**

- `sccost/sccost.c` times `getppid` by `syscall()`, R runs of N calls. The defaults are 3 and 1,000,000.
  - It prints the timebase, `hw.vectorunit`, `hw.ncpu`, `hw.cpusubtype`, nanoseconds per call for each run, and
    the median.
  - It is built on the G5 like `avmig` (ppc, subtype ALL, `-mno-altivec`; 0 warnings). Its `make check` finds
    no vector word. The G5 binary's MD5 is `53fa9ae0…`.
- **On the G5** (Leopard, AltiVec on, load 0.19 to 0.24) [m]: medians of 1,614.4 and 1,632.1 ns a call in two
  starts, 1.1 % apart. Within one start the spread is 1.6 %. So on the G5 the 5 % limit is above the tool's own
  noise. The Xenon's noise is not known.
- `tools/sccost-compare.py TEST BASE` judges the rule.
  - Like for like, or FAIL: both outputs complete with at least 3 runs, the median the runs' own, and every `I`
    line equal.
  - Then the test median must be at most 1.05 × the base median.
  - Its dry run (`tools/sccostdry/run-dry.sh`, the G5's two outputs and planted faults) gives 13 of 13 as designed:
    6 % slower fails, exactly 1.05 passes, 1.0501 fails, and another `hw.ncpu` or `hw.vectorunit`, a missing
    median or run, a stray line, or a wrong median each fail.

**QD0's look (built 2026-12-27 18:31, not run on the Xbox yet).**

- `tools/qd0-look.sh OUT` is a look, under the desk's rules for a look. It refuses when the holder's claim says
  quiet=yes, and when another thread holds the desk.
- It records `desk.sh state` and sends `tools/qd0-remote.sh` to the Xbox (`sudo /bin/sh -s`; reads only). That
  prints every crash log under `/Library`, `/Users/*` and `/var/root`.
- The cuts happen on the Xbox before anything is copied: the `Host Name:` line goes; `/Users/<name>`, `/var/root`
  and every account name found in `/Users` become `U`.
- `tools/qd0-parse.py` then prints only parsed fields for each EXC_BAD_INSTRUCTION entry: file, date, command,
  codes, and frame 0 (image, address, symbol). Below them it prints a count by command, image and function, and the
  totals.
  - It fails when the transfer is not complete (one `=== END n` for n files).
  - An entry it cannot read is counted as unread, not dropped.
- The dry run (`tools/qd0dry/run-dry.sh`, made-up entries and a made-up account on a fake tree, under `sh` and
  `bash`) gives 16 of 16 as designed.
- On V2's six real entries (the cut copy in a scratch folder) it reads 6 entries, 3 EXC_BAD_INSTRUCTION, 0 unread.
  Their codes are Tiger's `Code[0]` and `Code[1]` (0x00000002 and the address), and their frame is `av_self_illegal
  + 0`.
- **What it gives QD0:** the programs that ended at an illegal word, with dates to match against the desk log's
  boots, so only `l3t`'s count.
- **The G5 half (built 18:33):** each `E` line also carries frame 0's image path, from the entry's binary images.
  `tools/qd0-g5word.py IMAGEPATH SYMBOL OFFSET` reads the word at that place in the G5's copy of Tiger (`otool
  -arch ppc -tv -p` over SSH). It says TRAP22, vector or scalar, and fails on a missing symbol or an offset past
  the function.
  - 3,298 of the Xbox's 3,301 files have the G5's MD5 (section 7). The other 3 differ only in `dcbz` words (X4).
    So the same place can be read there.
  - Tried on the G5 [m]: CoreGraphics' `_layer_blit_stack_scanline_altivec + 1724` is `vmhraddshs` (TRAP22), `+ 0`
    is `mfspr r0,lr` (scalar), `+ 13296` is past the function, and an unknown symbol fails.
  - The disassembly stays in the G5 folder and a scratch folder.

**What follows from the list.**

- **The sittings, at least [i]:** row 232's (2 starts: Q1 to Q5, which give QD1, QD2, QD3 and QD8 once), then a
  second `l3q` boot for QD4's three runs and the night (QD5), the morning's QD1 and QD2, and QD6. Then QD7. That is 2
  more starts of `l3q` with the owner's own words, and 2 of `l3t`.
- **QD0 can be looked at first, and only on `l3t`.** If it finds nothing, I would not propose `l3q` as the default: it
  would carry the hook and the per-exception cost with nothing that uses them. It then stays a test entry and the
  base of the lead's candidate (c), the key for G4 programs, which has gains of its own to name (Toast Titanium on
  this disk).
- **Not a criterion here:** the estimates' difference from the 970 (section 6). On `l3q` no program that asks
  reaches them, and QD1 holds them to `l3v`'s bytes.

## 11. What letting G4 programs through the grader would need (the lead's candidate (c), 2026-12-27)

Read on the G5 from X4's copies of the Xbox's own files (`vecscan/x27/x4/cand/`). Counts only are committed; the
disassembly stays in the G5 folder.

**The one G4-only program on the Xbox** is Toast Titanium's main program [m]: `i386` + `ppc7400` (subtype 10), MD5
`e14460b8…`, 30,531,324 bytes. Every other of the 33 Toast files, and Roxio's kext, has a `ppc` slice, which Tiger
already starts. That includes `Toast Video Player`, with 1,793 words of the 22.

**Its `ppc7400` code** [m]:

- 1,359,064 words. `otool` decodes all but 11,993, and those are data: 11,978 have primary opcode 0, and 15 are
  small negative numbers (jump-table offsets [i]). None has the vector opcode 4.
- **17 vector words in 5 forms:** `lvx` 6, `stvx` 6, `vavgub` 3, `vxor` 1, `vperm` 1. **None of the 22.** All 5 work on
  the Xenon by the census of 12-07.
- VRSAVE: 3 reads and 6 writes. No other special register but `lr` and `ctr`. No `dcba`, `dcbz` or `dcbzl`, no
  `dst` family, no `mfvscr` or `mtvscr`.
- **Where they sit:** two video blends (`BlendBlock`, `USimpleDeinterlace::Blend422`: `lvx`, `vavgub`, `vperm`,
  `stvx`), and `FileList::Read` (`vxor` and 4 `stvx`; by its shape, a compiler's clearing of a structure [i]).

**What follows [i]:**

- None of its vector words reaches the emulator, so speed is not this program's question.
- **It needs `pfAltivec` on.** `FileList::Read` stores vector registers without asking anything; this is read from
  the code's shape, not traced. On `l3t` that word takes the vector-unavailable trap and the program ends with
  EXC_BAD_INSTRUCTION (section 10). On `l3q` it runs.
- So a key for G4 programs belongs on an entry with `l3q`'s firmware bit, never alone. Together they are the one gain
  for QD0 known on this disk, if the owner wants Toast Titanium.
- On the Xbox's disk the key changes only this one program: no other file has a G4 or G5 slice (section 7, X4) [m].
  A fat program installed later with a `ppc7400` slice would get that slice instead of its `ppc` one.

**What the key must do, and whose it is** (`platform`'s, section 8): let subtype 7400 through `wrapGradeBinary` to
Tiger's grader, behind a key that is off by default. 7450 can go with it; no file on the disk has that subtype.
970 stays refused until the 970-only behaviour is read (section 8).

**What another G4 program may use beyond Toast's 5 forms:**

- Any AltiVec form. Of the census's 175: 150 work, the 22 trap and are emulated (AV-4, AV-5), and 3 differ where the
  manual allows (`vsl`, `vsr`, `vlogefp`).
- The four estimates differ from the 970's within the manual's bound, except that `vexptefp` with NJ 0 gives +0 for
  a denormal result (section 6).
- The stream instructions (`dst`, `dstt`, `dstst`, `dststt`, `dss`, `dssall`) work [m, census].
- `dcba` is not in the census, and not read for the Xenon.
- A G4 program assumes a 32-byte cache line for `dcbz`. XenonPE rewrites `dcbz` words in pages as they are mapped
  (`wrapPmapEnter`; the count test of 15:45) [r, platform]. That would cover a G4 program's pages too [i].

**Needed, in order:**

1. The owner's word that Toast Titanium, or another G4-only program, is wanted.
2. `platform`'s key in `wrapGradeBinary`.
3. An entry on `l3q`'s base with the key on.
4. A row whose criteria are written before the run. At least: the program starts; 0 EXC_BAD_INSTRUCTION entries and
   the 11 counters +0 over its start and one task; and on `l3q` without the key, the refusal still stands, so the
   key is what changes it.
