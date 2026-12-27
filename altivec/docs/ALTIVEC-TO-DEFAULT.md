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
- Knights of the Old Republic: none in its code [m, the survey of 12-26]. Its only vector code is the C++ runtime's save and restore,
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
  refuses CPU subtypes 7400, 7450 and 970 (`3be406d`, still in `main`) [r]. Lifting that is a second, separate step.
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
| D1 | **Correct against the G5:** `avtest`'s 175 forms on each of the three processors, bit for bit except the 3 known; the cold and yield tests (61 lines each; yield runs each form 20 times, 460 runs) in three copies at once, and the migration load (part 5), all equal to the G5's |
| D2 | **No refusal:** `Mismatch` and every `Refused` counter 0 over every run; `ColdClaimed` above 0 in the migration load, or the fix is not shown |
| D3 | **No tested program slower** than on `l3t`, by medians of three runs: Finder, TextEdit and Preview launches, `cgbench`, Quake 3's demo frame rate, KOTOR if it runs, the processor time of iTunes and QuickTime playing a fixed file, a Safari page. The allowed spread is `l3t`'s own over three runs, and never more than 5 % (R3's V4 allowed 10 % only to go on testing). A slower one either gets the G3 path by a rule, or AltiVec does not go to the default |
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
