# What is published about VMX128 against AltiVec

The source study of the thread brief. It prepares the census on the console
(task AV-3) and decides nothing: **nothing in this file was measured on an
Xbox 360.** All sources were opened on 2026-12-05. Nothing was saved to disk;
the pages were read in the browser or printed from GitHub's API.

Every statement carries one of three marks:

- **read**: it stands in the named source. The mark says that the source says
  so, not that the source is right.
- **computed**: arithmetic on tables that were read. The script is named and
  can be run again.
- **guess**: a conclusion of this thread, or a statement that its own source
  gives without evidence.

## In short

1. One public source names AltiVec instructions that the Xbox 360 processor
   is said not to have: a post on the GCC list of 2007 with 22 names. It does
   not say where its list comes from. (read)
2. The 22 are not a scattered selection. They are every instruction of two
   blocks of the opcode map, and together every integer multiply,
   multiply-add and sum-across instruction of AltiVec. (computed)
3. The Xbox 360 emulator Xenia does not implement these 22. In its
   maintained fork they are today the only AltiVec instructions without an
   implementation. Its tracker gives the GCC post as the reason, so this is
   not a second independent source for what the hardware does. (read)
4. No source says what the processor does with one of the 22: an illegal
   instruction trap is the expectation, and it is a guess.
5. For the other 137 instructions of the list no source claims a difference
   in the defined results. A few statements exist about results the manual
   leaves open (section 4).
6. The reference of AV-1 holds 3,586 result lines of the 22 and 29,533 of the
   other forms, so AV-3 answers all of it in one run. (computed)

## 1. Sources

### Read

| Id | Source | What it is |
| --- | --- | --- |
| S1 | Gordan Bobic, "Implementing VMX128 AltiVec Variant", gcc@gcc.gnu.org, 2007-08-21. <https://gcc.gnu.org/legacy-ml/gcc/2007-08/msg00348.html>. Replies read: msg00349 to msg00352, msg00360, msg00361 (Ian Lance Taylor, Tristan Gingold, Paolo Bonzini) | A user who wants GCC to stop emitting the instructions the Xenon lacks. The replies are about GCC only. Later messages of the thread (msg00363 on) were not read |
| S2 | Sebastian Biallas, "[PATCH] Support VMX128 Instruction for PowerPC", binutils list, 2007-03-08, with its three attachments, and the whole thread until 2007-03-26 (Segher Boessenkool, Nick Clifton). <https://sourceware.org/pipermail/binutils/2007-March/050964.html>, opcode table: <https://sourceware.org/pipermail/binutils/attachments/20070308/6edb5bb8/attachment-0002.txt> | A patch that teaches the GNU assembler the VMX128 instructions: 80 table entries, 75 instructions and 5 record forms |
| S3 | Sebastian Biallas, `vmx128.txt`, "2006/09/01 Revision 1.2". <http://biallas.net/doc/vmx128/vmx128.txt>; the same text (same first lines, same 22,943 bytes) is `docs/ppc/vmx128.txt` in Xenia | The encoding figures of the VMX128 instructions, worked out from disassemblies |
| S4 | Xenia, `github.com/xenia-project/xenia`, `master` at `95a5c3ee25` (2026-02-18): `src/xenia/cpu/ppc/ppc_opcode_table_gen.cc`, `ppc_emit_altivec.cc` and the other `ppc_emit_*.cc` | An Xbox 360 emulator: its opcode table (456 entries) and its translation of each instruction |
| S5 | Xenia Canary, `github.com/xenia-canary/xenia-canary` at `f60fa20311` (2026-12-05): `src/xenia/cpu/ppc/ppc_emit_altivec.cc` | The maintained fork of S4. Read: which instructions it does not implement, and its comments found by a word search; the code around them was not studied |
| S6 | Xenia issue 391, "Altivec tests", opened 2015-08-16, with the comment of 2015-08-20. <https://github.com/xenia-project/xenia/issues/391> | The emulator's list of instructions without tests or without an implementation |
| S7 | Wikipedia, "AltiVec", section "VMX128", as last edited 2026-04-06. <https://en.wikipedia.org/wiki/AltiVec> | One paragraph, with two sources of its own (S8 and N2) |
| S8 | US patent 7,421,566 B2, "Implementing instruction set architectures with non-contiguous register file specifiers" (Gschwind, Montoye, Olsson, Wellman; IBM). <https://patents.google.com/patent/US7421566> | How 7-bit register numbers are packed into the instruction word. Searched for the words VMX128, removed, omitted, subset, compatible, integer, multiply and others; not read from end to end |
| S9 | debian-powerpc list, "Remote access to VSX and VMX128 capable machines?", 2014-06-03 and 2014-06-04 (Konstantinos Margaritis, Hiroyuki Yamamoto, Lennart Sorensen). <https://lists.debian.org/debian-powerpc/2014/06/msg00007.html>, msg00009, msg00011 | Three developers asking each other what VMX128 is |
| S10 | Free60 wiki as it is today, `github.com/Free60Project/wiki`, `docs/Hardware/Console/Xenon_(CPU).md` | The console hackers' wiki. Its present form has no page about VMX128 |
| L | `instructions.tsv` and `reference/g5.txt` of this folder | The AltiVec list from the manual and the G5's results (task AV-1) |

### Not read

| Id | Source | Why not |
| --- | --- | --- |
| N1 | IBM developerWorks, "The Microsoft Xbox 360 CPU story" (Wikipedia's source for the purpose of VMX128) | The page is gone from IBM's site. Wikipedia links a copy in the Internet Archive, which this thread did not open: the browser tool asks for the owner's word first |
| N2 | IBM Research, "Using data-parallel SIMD architecture in video games and supercomputers" (Wikipedia's first source for "integer operations were removed") | As N1 |
| N3 | The old Free60 page `wiki.free60.org/Xenon/VMX128` that S2 names as its documentation | The address is dead and the present wiki has no such page. S3 has the same author and the same subject; that it is the same text is a guess |
| N4 | Microsoft, "Case Studies in VMX128 Optimization" and "Using VMX and SSE Instructions for Performance" (two zip archives, named in S9) | A download; needs the owner's OK |
| N5 | Microsoft's Xbox 360 development kit documentation and IBM's processor documentation | Not public (S2: "official documentation" is behind an agreement, in the author's own guess) |
| N6 | The second version of the patch in S2 (`vmx128.patch`, 2007-03-26) | A binary attachment; opening it would be a download. The first version was read |

## 2. Said to be missing

| Mark | Statement | Source |
| --- | --- | --- |
| read | The Xenon's VMX128 is VMX with some instructions missing, and that is why code built with `-maltivec` does not run. The missing ones are named: the 22 below | S1 |
| read | S1 gives no source and no measurement for its list | S1 |
| read | "These instructions are unsupported on the Xenon CPU", followed by the same 22 names, with a copy of S1 as its source | S6, comment of 2015-08-20 |
| read | The issue's list, as it stands today, marks 32 instructions as not implemented: the 22, and `dss`, `dst`, `dstst`, `mfvscr`, `mtvscr`, `vaddcuw`, `vsubcuw`, `vpkpx`, `vupkhpx`, `vupklpx` | S6 |
| read | In S4 (2026-02) the translation of 27 instructions consists only of "not implemented": the 22, and `mfvscr`, `mtvscr`, `vpkpx`, `vupkhpx`, `vupklpx` | S4 |
| read | In S5 (2026-12-05) the same is true of exactly the 22 and of nothing else (one branch of `vrlimi128` aside) | S5 |
| read | VMX128 lacks some VMX instructions and has some that VMX lacks. No names, no source | S9, msg00011 |
| read | A number of integer operations were removed to make room for the larger register file and for new operations. No names | S7 |
| read | S8, which S7 gives as a source for that sentence, says that VMX128 keeps the operation repertoire "substantially" and adds operations. In the passages found by the word search it names no removed instruction | S8 |
| computed | All 22 are in the list of AV-1. They are exactly the list's lines with form VX and an opcode number of 8 plus a multiple of 64 (13 lines), and with form VA and an opcode number from 32 to 41 (9 lines). No other line of the list is in these two groups | L |
| guess | The Xbox 360 processor does not have the 22. Reason for the mark: one author's unsourced list (S1); S6 repeats it; S4 and S5 show only that the emulator never needed them to run the console's games, which says what Microsoft's compiler emits and not what the processor decodes | - |
| guess | Executing one of the 22 on the console raises an illegal instruction trap. No source says what happens | - |

The 22, with their lines in the reference (`reference/g5.txt`); every one has
test kind `int`:

| Group | Instructions | Form, opcode numbers | Result lines |
| --- | --- | --- | --- |
| Multiply even and odd | `vmuloub` `vmulouh` `vmulosb` `vmulosh` `vmuleub` `vmuleuh` `vmulesb` `vmulesh` | VX: 8, 72, 264, 328, 520, 584, 776, 840 | 8 × 163 = 1,304 |
| Sum across | `vsum4ubs` `vsum4shs` `vsum2sws` `vsum4sbs` `vsumsws` | VX: 1544, 1608, 1672, 1800, 1928 | 5 × 163 = 815 |
| Multiply and add | `vmhaddshs` `vmhraddshs` `vmladduhm` | VA: 32, 33, 34 | 3 × 163 = 489 |
| Multiply and sum | `vmsumubm` `vmsummbm` `vmsumuhm` `vmsumuhs` `vmsumshm` `vmsumshs` | VA: 36, 37, 38, 39, 40, 41 | 6 × 163 = 978 |
| | 22 instructions | | 3,586 of 33,119 |

## 3. What VMX128 adds

This is the better documented half, and it matters here only where it could
touch an AltiVec instruction.

| Mark | Statement | Source |
| --- | --- | --- |
| read | 128 vector registers instead of 32. Only the new instructions (names ending in `128`) reach registers 32 to 127 | S1, S2 (mail of 2007-03-09), S10 |
| read | The old and the new instructions are not exclusive: a program can mix them | S2, mail of 2007-03-09 |
| read | The new instructions have primary opcode 4 (17: the loads and stores, `lvsl128`, `lvsr128` and `vsldoi128`), 5 or 6 (all others) | S2, S3 |
| read | A `128` form exists for: the floating-point arithmetic, compares, rounding, estimates and conversions (the conversions under other names); `vand`, `vandc`, `vnor`, `vor`, `vxor`, `vsel`, `vperm`, `vsldoi`, `vslo`, `vsro`; the eight packs without `vpkpx`; of the integer instructions only those on words (`vrlw`, `vslw`, `vsrw`, `vsraw`, `vcmpequw`, `vmrghw`, `vmrglw`, `vspltw`, `vspltisw`) and `vupkhsb`, `vupklsb`; `lvsl`, `lvsr`, `lvewx`, `lvx`, `lvxl`, `stvewx`, `stvx`, `stvxl` | S2 |
| read | Instructions without an AltiVec counterpart: `vmulfp128`, `vmsum3fp128`, `vmsum4fp128`, `vmaddcfp128`, `vpermwi128`, `vrlimi128`, `vpkd3d128`, `vupkd3d128`, and loads and stores "left" and "right" (`lvlx128`, `lvrx128`, `stvlx128`, `stvrx128`, each also with `l`) | S2, S3 |
| read | The emulator's table also has the left and right loads and stores for registers 0 to 31 (`lvlx`, `lvlxl`, `lvrx`, `lvrxl`, `stvlx`, `stvlxl`, `stvrx`, `stvrxl`, primary opcode 31) and `dcbz128` | S4 |
| read | The author of S2 and S3 worked from disassembler output that somebody else made for him, without the official documentation. He calls his list exhaustive and says it matches that output; S3 itself warns of errors and missing instructions | S2 (mail of 2007-03-09), S3 |
| read | VMX128 is not part of the PowerPC architecture | S2, mails of Segher Boessenkool |
| read | None of the 22 has a `128` form | S2, S3, S4 |
| computed | No AltiVec line of the list overlaps a published VMX128 pattern: 159 lines against 26 patterns with primary opcode 4 or 31 (17 from S2, 9 from S4), 0 overlaps. The list uses no other primary opcode. `tools/vmx128_overlap.py instructions.tsv` | L, S2, S4 |
| computed | The emulator's table has the same opcode word as the manual for 156 of the 159 list lines. The other three are not in it at all: `dst`, `dstst`, `dss` | L, S4 |
| read | The GNU assembler: S1 (2007) says binutils has a `-mvmx128` flag; S9 (2014) says the opcodes are not in the binutils of that day. The thread of S2 ends with the second version of the patch and no word that it went in | S1, S2, S9 |
| guess | So if an AltiVec instruction is missing on the console, no published table says that its word now means something else. A missing instruction that runs silently as another one is not expected, and would show in AV-3 as "wrong result" | - |

## 4. Said to be different, or left open by the manual

None of these is a claim that a defined AltiVec result differs. They concern
results the manual leaves open, and instructions whose state in the emulator
changed over time.

| Mark | Instruction | Statement | Source | Lines in the reference |
| --- | --- | --- | --- | --- |
| read | `vsl`, `vsr` | With shift counts that differ between the bytes of vB (undefined in the manual) the console shifts each byte by its own count and takes the bits from the neighbour byte. The comment does not say how this was found | S5, comment above `InstrEmit_vsl_vsr_` | 32 `#undef` lines each, with the G5's result |
| read | `mtvscr` | What it does with the unused bits of VSCR is implementation defined, and the emulator's authors do not know what the console does | S5, comment in `InstrEmit_mtvscr` | 12; the G5 turns all ones into `0x00010001` |
| read | `mfvscr`, `mtvscr` | Not implemented in S4, implemented in S5 | S4, S5 | 4 and 12, and the `pre` lines |
| read | `vpkpx`, `vupkhpx`, `vupklpx` | Not implemented in S4, implemented in S5 | S4, S5 | 163, 96, 96 |
| read | `vaddcuw`, `vsubcuw` | Marked not implemented in S6, implemented in S4 | S6, S4 | 163 each |
| read | `dst`, `dstt`, `dstst`, `dststt`, `dss`, `dssall` | Not in the emulator's opcode table; marked not implemented in S6 | S4, S6 | 21 (only a trap can be seen) |
| read | `vmaddfp` | A test on a POWER8, not on the console, showed that denormal inputs are flushed to zero whatever the NJ bit says | S5, comment in the `vmaddfp` code | 577, with denormal inputs in both modes |
| read | `vnmsubfp` | The hardware leaves the sign of a NaN result alone | S5, comment in the `vnmsubfp` code | 577, with NaN inputs |
| guess | `mfvscr`, `mtvscr`, `vpkpx`, `vupkhpx`, `vupklpx`, `vaddcuw`, `vsubcuw` | The console has them: the emulator added them later, and the likely reason is that a game needed them. The emulator's history is the only evidence | - | - |
| guess | the estimates | `vrefp`, `vrsqrtefp`, `vexptefp`, `vlogefp` may give other bits than the G5: the manual allows it, and no source was found that gives the console's values | - | 388 lines marked `~` |

## 5. Not known

No source read here answers any of these. AV-3 answers the first six.

1. Whether the 22 are missing on the console at all, and what happens when
   one is executed: a trap, and which signal Mac OS X makes of it; or no trap
   and some result.
2. Whether every one of the other 137 instructions gives the G5's result on
   registers 0 to 31. No source lists them as present one by one.
3. What the console does with the data stream instructions (`dst` and
   friends).
4. The bits of the four estimates, and the cases of section 4.
5. Whether `mfvscr` and `mtvscr` work. The harness needs both for every run;
   the `pre` lines of the output test them first and alone.
6. Whether NJ and SAT of VSCR behave as on the G5, and what the reserved bits
   do.
7. Where S1 has its list from.
8. What IBM's and Microsoft's own documents say (N1, N2, N4, N5).
9. Whether the two patterns of section 2 (VX with 8 plus a multiple of 64, VA
   32 to 41) are decoded as illegal as a whole, including the opcode numbers
   in them that AltiVec does not use. The test covers only the manual's
   encodings.
10. Whether all cores and hardware threads behave alike. The census runs on
    one processor.
11. Anything about speed.

## 6. What this means for the census (AV-3)

- **One run decides.** `avcompare.py --table reference/g5.txt <console run>`
  gives one verdict per instruction. If S1 is right, the table shows "traps"
  for the 22 (3,586 lines, each `TRAP ILL at=insn`) and "works" or "estimate
  differs" for everything else. Every other outcome is a finding: one of the
  22 that works, a 23rd instruction that traps, or a wrong result.
- **Before the instruction lines, read the `pre` lines.** If `mfvscr`,
  `mtvscr`, `lvx`, `stvx` or the access to VRSAVE fail there, every later
  line fails for that reason and says `at=harness+0x..`, not `at=insn`.
- **Run it as `./avtest -s > file`.** If one instruction stops the machine
  instead of trapping, the file's last line names it, and the next run leaves
  it out with `-skip NAME`. The 22 are the first candidates.
- **The cases of section 4** are already in the reference: the `#undef` lines
  of `vsl` and `vsr`, the `mtvscr` lines with reserved bits, the denormal and
  NaN inputs of `vmaddfp` and `vnmsubfp`. `#undef` lines are comments and are
  not compared; they have to be read by eye.
- **What the census does not cover:** the VMX128 instructions themselves
  (registers 32 to 127 and the `128` forms). The program has no stub for them
  and this thread did not write any: their encodings are published only in
  S2 and S3, which their own author calls unchecked against the official
  documents.

## 7. Open, for the owner

- N1, N2 and N3 exist only in the Internet Archive. Reading them needs the
  owner's word that the archive may be used. N2 is the one that could name
  the removed operations.
- N4 is two downloads from Microsoft's server. They need the owner's OK, and
  the addresses of 2014 may be dead.
