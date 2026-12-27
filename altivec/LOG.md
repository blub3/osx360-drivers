# OSX360 AltiVec log

Log of the `altivec` thread (track AV of `docs/OSX360-GRAND-PLAN.md`). Branch
`altivec/reference`, folder `altivec/`. What the folder holds and how to use
it: `README.md`.

## 2026-12-05: task AV-1, start

Thread started by the lead. Host lane only: this computer and the G5. The Xbox
was not used, not even for a look.

### What was found before any run

**The instruction list has a source on the G5.** Apple's "PowerPC Help"
(Shark 4.7.0, part of the CHUD tools of Xcode 3.1) holds `PPCISA.pdf`, 418
pages. 168 of them are chapter 6, "AltiVec Instructions", of the "AltiVec
Technology Programming Environments Manual" (manual pages 6-9 to 6-177). Each
instruction page gives the mnemonic, the form and an encoding figure with the
opcode numbers. `tools/pdftext.py` (on the G5) writes the text of the PDF,
`tools/extract_list.py` reads the chapter and writes `instructions.tsv`:
**159 instruction pages, 175 mnemonic forms** (13 pages also give a record
form, `dst` and `dstst` also give `dstt` and `dststt`, `dss` also gives
`dssall`). The page index of the same help (`PPCISA.pagemap`) lists the same
175 mnemonics on the same 159 pages; it spells one of them `adduwm`, the page
itself says `vadduwm`. The PDF and its text are Apple's and are not in the
repository.

Not in that PDF: the chapter of the manual that defines the status register
(VSCR). Its bits were measured instead, see below.

**Measured on the G5** (PowerPC 970, `hw.cpusubtype` 100, Mac OS X 10.5.8,
probe in `~/osx360-build/altivec/probe/`):

| Question | Result |
| --- | --- |
| VSCR of a new process | `0x00010000` |
| VSCR after writing all ones | `0x00010001`: two bits exist |
| VSCR after `vaddubs` of `0xFF` and `0x01`, from 0 | `0x00000001`: this bit is SAT |
| `vaddfp` of the smallest denormal and 0, VSCR 0 | `0x00000001` (the denormal) |
| The same with VSCR `0x00010000` | `0x00000000`: this bit is NJ, as the manual describes it ("every denormalized operand element is truncated to a 0") |
| VRSAVE of a new process | `0x00000000` |

So Mac OS X starts a program in non-Java mode (NJ = 1). The test sets the mode
itself for every run.

**What makes the console's kernel refuse a program** (read in
`XenonPlatform/src/PE/XenonPE_Patcher.cpp`, commit `3be406d`): the driver
replaces the kernel's `grade_binary` (Tiger) with `wrapGradeBinary`, which
returns 0 for a Mach-O CPU subtype of `CPU_SUBTYPE_POWERPC_970` (100),
`CPU_SUBTYPE_POWERPC_7450` (11) or `CPU_SUBTYPE_POWERPC_7400` (10) and passes
every other subtype to the kernel's own function. Nothing else is checked: not
the instructions in the file, not the libraries. So the test program must have
subtype `CPU_SUBTYPE_POWERPC_ALL` (0) in its Mach-O header. Apple's assembler
sets a 7400 subtype as soon as it sees an AltiVec mnemonic, and refuses the
mnemonic for `-arch ppc`, unless `-force_cpusubtype_ALL` is given
(`man as` on the G5). The probe built with `gcc-4.0 -arch ppc
-isysroot MacOSX10.4u.sdk -mmacosx-version-min=10.4 -force_cpusubtype_ALL`
has `cputype PPC, cpusubtype ALL` in `otool -hv`.

Not read: what the kernel's own `grade_binary` accepts on a processor that is
reported as a G3. Subtype ALL is the assumption.

**The same file holds a second fact that matters for the test.** The dcbz
patcher (`wrapPmapEnter`) rewrites, in every executable page of a user
program, each word `w` with `(w & 0xFF0007FF) == 0x7C0007EC`. A test input or
an instruction word of that shape in the program's text would be changed on
the console. The program therefore keeps its inputs in the data segment, the
generator refuses a stub word of that shape, and each run prints a checksum of
the inputs and of the stubs as they are in memory.

### Pass criteria for the reference (item 4) and for the proof (item 5)

Written before the first run of `avtest`. Numbers are counts of lines or of
instructions; "form" means one of the 175 mnemonic forms of
`instructions.tsv`, "stub" means one form with one value of its immediate.

Build checks, before a run counts:

- **B1** Every stub word computed from the list equals the word the G5's
  assembler (`cctools-698.1`) produces for the mnemonic and operands: all
  stubs equal, 0 different.
- **B2** Apple's disassembler (`otool -tv`) names every stub word with the
  list's mnemonic: all stubs, 0 different.
- **B3** `otool -h build/avtest`: cputype 18, cpusubtype 0. `otool -L`: only
  `libSystem.B.dylib`.
- **B4** The compiled C code (`avtest.o`) contains no AltiVec instruction: 0
  lines of its disassembly carry a mnemonic of the list.

Reference (item 4):

- **R1** The run on the G5 ends with an `end` line whose line count equals the
  number of non-comment lines in the file.
- **R2** Every one of the 175 forms has at least one result line. Every value
  of every immediate range of the list has a line. Every floating-point form
  (test kinds `fp`, `fpest`, `fx2fp`, `fp2fx`) has lines with `nj=0` and with
  `nj=1`. Every record form has `cr6=` on each of its lines. Every line with a
  vector result has `sat=`.
- **R3** The header says `changed=0` for the stubs.
- **R4** Exactly 2 lines hold `TRAP`: `selftest illegal` (expected: `TRAP ILL
  at=insn`) and `selftest badaddr` (expected: `TRAP MEM at=insn`). No
  instruction of the list traps on the G5. No line reports a side effect
  (`vscr=`, `vscrhi=`, `cr=`, `a!=`, `b!=`, `c!=`, `d!=`, `ra`, `rb` after the
  `>`), except `cr6=` and `vscr=` on the `mtvscr` lines.
- **R5** The stored file has a SHA-256, a SHA-1 and an MD5 checksum beside it,
  and the SHA-1 computed on the G5 equals the SHA-1 computed on this computer.

Proof that the test can fail (item 5):

- **P1** Three runs on the G5 give three files with the same SHA-256.
- **P2** `avcompare.py` of the reference against another run: 0 differences,
  exit status 0.
- **P3** Five planted errors, each in a copy of the reference, each reported
  as exactly 1 difference of the right kind, on the planted line, with exit
  status 1:
  1. one hex digit of one `d=` result changed: "wrong result";
  2. `sat=0` changed to `sat=1` on one line: "wrong result";
  3. `cr6=` changed on one line of a record form: "wrong result";
  4. one result replaced by `TRAP ILL at=insn`: "traps";
  5. one result line removed: "missing".
- **P4** A wrong instruction, not only a wrong file: `avtest -swap vaddubm
  vaddubs` runs the tests of `vaddubm` with the stub of `vaddubs`. Compared
  with the reference, differences are reported for `vaddubm` only (more than
  0 lines), all other 174 forms are reported as equal.
- **P5** The two self-test lines of R4 are followed by the results of all 175
  forms: a trap ends one run, not the program.

Not covered by these criteria, and not claimed: that the program runs on Mac
OS X 10.4.11 or on the console. It is built for 10.4 (B3) and was run only on
the G5 (10.5.8).

### Results

Branch `altivec/reference`. Build host and test machine: the G5 (Power Mac G5
`PowerMac11,2`, "PowerPC G5 (1.0)", 2 processors, `hw.cpusubtype` 100, Mac OS
X 10.5.8), `gcc-4.0` (4.0.1, build 5493), `MacOSX10.4u.sdk`, assembler
`cctools-698.1`. The Xbox was not used. Everything below is the output of
`tools/g5-run.sh`, last run at 21:11.

**A fault found by criterion P1, and fixed before the reference was taken.**
The first three runs gave three different files. One line showed v4, v5 and
v6 as `7fffdead7fffdead...` after the run: the registers were lost at a
context switch. Cause, measured on the G5 with a probe: Mac OS X keeps a
vector register across a context switch only if its bit in VRSAVE is set, and
after a `siglongjmp` out of a signal handler VRSAVE is `0x00000FFF` (v20 to
v31 only), whatever it was before. The program had set VRSAVE once at its
start, and the two self-test traps at the start of every run cleared it. Fix:
`av_run` sets VRSAVE to all ones for each run and restores it after. Since
then 27 of 27 runs are identical: 3 in a row, and 24 run four at a time beside
two busy loops. This matters for tasks AV-2 and AV-5 as well: a kernel path
that drops VRSAVE loses registers silently.

A second fault, found by the comparison tool: two result lines of the
one-operand forms had the same key. Each vB is now used once per form.

| Criterion | Result |
| --- | --- |
| B1 stub words against the assembler | pass: 459 of 459 equal |
| B2 stub words named by `otool -tv` | pass: 459 of 459 named with the list's mnemonic |
| B3 Mach-O header and libraries | pass: cputype 18, cpusubtype 0; only `/usr/lib/libSystem.B.dylib` |
| B4 no AltiVec in the C code | pass: 0 of 115 distinct mnemonics of `avtest.o` are in the list; in the linked program they are only in `_av_run`, `_av_pre_*` and `_av_stubs` |
| R1 end line | pass: `end lines=33422 traps=2`, 33,422 non-comment lines |
| R2 coverage | pass: 175 of 175 forms have result lines (33,119 lines); 16 of 16 forms with an immediate have every value; 26 of 26 floating-point forms have `nj=0` and `nj=1`; 13 of 13 record forms have `cr6=` on every line; 0 forms lack `sat=` |
| R3 stubs unchanged | pass: `changed=0` |
| R4 traps and side effects | pass: 2 `TRAP` lines, `selftest illegal > TRAP ILL at=insn` and `selftest badaddr > TRAP MEM at=insn`; 0 lines with a side effect |
| R5 checksums | pass: SHA-1 `8f2e6b09a4bdcaa3b1916aa0068c7e59b8e6e1f5` on the G5 and here; SHA-256 `1750a1d82d79efb191b3425771228f2be51791abed2bea0b8caec180e090d59e`; MD5 `68d5b49c41ce5de07bbe8e478a8e0a4e` on both |
| P1 repeatable | pass: 3 of 3 runs have the same SHA-256 (and the 27 above) |
| P2 equal files | pass: 0 differences, exit status 0 |
| P3.1 one hex digit of `d=` | pass: 1 difference, "wrong result", `vmsumshs a=v035 b=v034 c=v032` (line 21710), exit status 1 |
| P3.2 `sat=0` to `sat=1` | pass: 1 difference, "wrong result", `vaddsws a=v000 b=v001` (line 2158) |
| P3.3 `cr6=2` to `cr6=0` | pass: 1 difference, "wrong result", `vcmpgtub. a=v000 b=v000` (line 12975) |
| P3.4 result to `TRAP ILL at=insn` | pass: 1 difference, "traps", `vperm a=v000 b=v006 c=v028` (line 24491) |
| P3.5 one line removed | pass: 1 difference, "missing", `lvsr ea=r6+r7 off=2` (line 679). The tool also notes that the file is one line short of its end line's count |
| P4 a wrong instruction | pass: `vaddubm` run with the stub of `vaddubs` gives 147 differences, all "wrong result", all for `vaddubm`; the other 174 forms, the `pre` lines and the self-tests are equal |
| P5 the program goes on after a trap | pass: the two self-test traps are lines 305 and 307 of 33,811 |

P3.1 to P3.4 were run both ways: the planted copy as the candidate, and the
planted copy as the reference with a real run against it (the brief's
wording). Each way reported the one planted line and nothing else. With the
planted copy as the reference, P3.4 is reported as "wrong result", because
then the real run holds a result where the reference holds a trap.

One check beyond the criteria: `tools/avmodel.py` holds a second description
of 76 forms, written in Python after the manual's pseudocode, and compares it
with the output: **13,524 lines, 0 mismatches**. It shows that `a=`, `b=` and
`c=` on a line are vA, vB and vC, that the immediates, `sat=` and `cr6=` are
the right ones, and that loads and stores see the memory the program says.
The swapped run of P4 gives 147 mismatches there too.

### What the G5 does where the manual leaves it open

Recorded in the reference as comments or marked lines, for task AV-4:

- `lvebx`, `lvehx`, `lvewx` load the whole aligned quadword (the `#raw`
  lines), not only the element.
- `mtvscr` with all ones leaves `0x00010001`; the upper 96 bits of `mfvscr`'s
  result are zero.
- The estimates gave the same bits in all 27 runs. `vrefp` of 1.0 is
  `0x3F7FF800`, not 1.0.

### Stored

- `instructions.tsv`: 159 instructions, 175 mnemonic forms, each with manual
  page and opcode numbers.
- `src/`, `Makefile`, `tools/`: the program and its checks.
- `reference/g5.txt` (2,274,488 bytes) with `.sha256`, `.sha1`, `.md5`.

### Not done, not known

- The program has not run on Mac OS X 10.4.11 or on the console.
- What the kernel's own `grade_binary` accepts on a processor reported as a
  G3 was not read.
- The definition of VSCR in the manual (its chapter 2) was not read; the two
  bits were measured.
- Not covered by the test: see "What the test does not cover" in `README.md`.

## 2026-12-05: the source study (`VMX128-SOURCES.md`)

Done after AV-1, as the brief asks. Ten public sources read at first, thirteen
after the addition below; nothing saved to disk, nothing measured on a
console. Every line of the study is marked read, computed or guess.

- **Said to be missing: 22 instructions,** all named by one source, a post on
  the GCC list of 2007 that gives no source of its own: the eight multiplies
  even and odd, the five sums across, `vmhaddshs`, `vmhraddshs`, `vmladduhm`
  and the six `vmsum`. The emulator Xenia does not implement these 22; in its
  fork Canary of today they are the only AltiVec instructions left without an
  implementation. Its tracker gives the GCC post as the reason.
- **Computed:** the 22 are every line of the list with form VX and opcode
  number 8 plus a multiple of 64, and with form VA and opcode number 32 to
  41; no other line is in these groups. They have 3,586 of the reference's
  33,119 result lines.
- **Computed:** no line of the list overlaps a published VMX128 encoding
  (`tools/vmx128_overlap.py instructions.tsv`: 159 lines, 26 patterns, 0
  overlaps). Xenia's opcode table has the manual's opcode word for 156 of the
  159 lines; `dst`, `dstst` and `dss` are not in it.
- **Not known:** which instructions are unsupported (the 22 are unverified),
  whether each of the others works, the data stream instructions, the
  estimates' bits, the reserved bits of VSCR. The list is in section 5 of the
  study; AV-3 answers the first seven points.
- **Not read:** two Microsoft archives (downloads), the second version of the
  binutils patch (a binary attachment), IBM's slides of 2005 and an IEEE
  Micro article (one web search found neither).

### The three Internet Archive copies (added 21:45)

The owner's word in this thread, 2026-12-05 about 21:40: "Yes, read them", to
the question whether the three Internet Archive copies may be read. Read in
the browser, nothing saved. The study is rewritten with them (S11, S12, S13).

- **IBM's own article** (Jeffrey Brown, chief engineer of the processor,
  developerWorks, 2005-12-06) says that VMX128 is binary compatible with a
  subset of VMX only: a few vector floating-point and vector integer
  instructions are not supported, and executing one ends in the system's
  illegal instruction handler. It names none. This is the only statement from
  the maker, and it changes two things: the trap is now read in a source and
  no longer a guess, and floating-point instructions are affected too, which
  the GCC post with its 22 integer names does not cover. No source names a
  floating-point instruction.
- **The IBM Research page** that Wikipedia gives as its source for "integer
  operations were removed" does not say it. It is about the 128 registers
  only.
- **The old Free60 page** is the Biallas text that was already read, and
  nothing else.

So the expectation for AV-3 is: "traps" for the 22 integer instructions of
the GCC post (3,586 lines) and for a few of the 22 floating-point
instructions (12,566 lines in all), unknown which.

Small correction in `README.md`: the `#undef` comments are 32 for `vsl` and 32
for `vsr`, 64 lines, not 32.

## 2026-12-06: AV-4, the emulator (branch `altivec/emulator`)

The owner's word for this window, in `coordination/xbox/log.md` (09:46),
quoted there from the lead: work on anything of the grand plan that does not
need the owner and can be tested when the owner is back. The task is section
"Task 2" of the brief. Host lane only: nothing on the Xbox, no download.

**The set (32 instruction pages, 35 forms).** Every instruction that a source
of `VMX128-SOURCES.md` names as missing or not implemented: the 22 integer
instructions of the GCC post, the seven in doubt (`mfvscr`, `mtvscr`,
`vaddcuw`, `vsubcuw`, `vpkpx`, `vupkhpx`, `vupklpx`), and the data stream
instructions (`dst`, `dstt`, `dstst`, `dststt`, `dss`, `dssall`), which change
no register. No source names a floating-point instruction, so none is in the
set (see "Not in the set" below).

**What is written** (folder `emu/`):

- `av_emu.h`, `av_emu.c`: the emulator. `av_emu(word, state)` decodes the
  word (opcode, extended opcode, register fields, reserved fields) and
  changes a state of 32 registers of four words and the VSCR word; it returns
  "not mine" for every other word and for a set word with a reserved field
  that is not zero. Every result follows the pseudocode of the manual page
  named in the source. One behaviour is measured and not read: `mtvscr`
  keeps only NJ and SAT (AV-1). Plain C, no include, no vector type, no
  floating point, no division.
- `harness.s`: runs one word on the processor with all 32 vector registers,
  VSCR, r6 and r7 loaded from memory, and stores all of them back.
- `emutest.c`: for each instruction 1,048,576 random cases, 262,144 from the
  edge values of AV-1 and 262,144 mixed; new random register numbers every
  256 cases, so `vD` is sometimes also a source; VSCR in one of its four
  states. Compared: all 32 registers (4,096 bits) and the VSCR word.
- `Makefile`: builds the emulator with `-mkernel` (gcc-4.2 and gcc-4.0) and
  the kernel checks.

### Pass criteria, written before the first run

- **K1** Built with `gcc-4.2 -mkernel` and with `gcc-4.0 -mkernel`, without a
  warning (`-Werror`), the emulator object has no undefined symbol (`nm -u`
  is empty: no library call, no helper for 64-bit division, no `memcpy`).
- **K2** Its disassembly has no vector and no floating-point instruction.
- **E3** The base word of each of the 32 test lines equals the word computed
  from `instructions.tsv` (the manual).
- **E8** Of the 175 forms of the list, the emulator takes exactly the 35 set
  forms, names each by its base mnemonic, and refuses the other 140. It
  refuses the 12 words with a reserved field set that `emutest` tries.
- **E4** Every instruction of the set: 1,572,864 cases (1,048,576 random,
  262,144 edge, 262,144 mixed), 6,144 blocks of random register numbers.
- **E5** 0 mismatches in all 50,331,648 cases (32 x 1,572,864).
- **E5b** Saturation is exercised: for each of the 9 saturating
  instructions, `sat_set` (cases where the real instruction set SAT from 0)
  is above 0. `mtvscr` also changes SAT; its count is reported, not required.
  (Corrected after the first small run and before the full run: the
  criterion first said 11; the pages of the set name SAT under "Other
  registers altered" for 9: the five sums across, `vmhaddshs`,
  `vmhraddshs`, `vmsumuhs`, `vmsumshs`.)
- **E6** Two full runs give the same file (SHA-1 equal).
- **E7** The test can fail. With `-scale 64`:
  `-plant-bit vmsumshs 1000` gives exactly 1 mismatch, on vmsumshs case 1000;
  `-plant-sat vsum4ubs 2000` exactly 1, on vsum4ubs case 2000;
  `-swap vmhraddshs vmhaddshs` more than 0, all on vmhraddshs;
  `-swap vmsumuhs vmsumuhm` more than 0, all on vmsumuhs.

### Results, 2026-12-06 09:57 to 09:59

`altivec/tools/g5-emu.sh` (build from clean, two full runs, four self-tests,
fetch, `tools/emucheck.py`). Machine: the Power Mac G5 of AV-1, Mac OS X
10.5.8; another thread's compiler was running there at the same time (load
1.0 to 1.7), so the runs were made with `nice`; no time is part of a
criterion.
The outputs are kept in `emu/results/` (`run1.txt` with its SHA-256).

| Criterion | Result |
| --- | --- |
| K1 | pass: `nm -u` empty for both objects (gcc-4.2 and gcc-4.0, `-mkernel -Werror`) |
| K2 | pass: 1,339 instructions (gcc-4.2) and 1,251 (gcc-4.0), none vector, none floating point |
| E3 | pass: 32 test lines, every base word equal to the word from `instructions.tsv` |
| E8 | pass: of 175 list forms, 35 taken with the right name, 140 refused; 12 of 12 reserved-field words refused |
| E4 | pass: 32 instructions, each 1,572,864 cases (1,048,576 random, 262,144 edge, 262,144 mixed), 6,144 register blocks |
| E5 | pass: 50,331,648 cases, 0 mismatches |
| E5b | pass: `sat_set` above 0 for all 9 saturating instructions (45,068 to 713,919) |
| E6 | pass: two full runs, SHA-1 `d3df880d9062cbbb977e0afd12a00d1f262b6d83` both, on the G5 and here |
| E7 | pass: `-plant-bit vmsumshs 1000`: 1 mismatch, vmsumshs case 1000, bit 0 of v0; 0 on others |
| E7 | pass: `-plant-sat vsum4ubs 2000`: 1 mismatch, vsum4ubs case 2000, VSCR real 00000001 emu 00000000; 0 on others |
| E7 | pass: `-swap vmhraddshs vmhaddshs`: 24,177 mismatches, all on vmhraddshs |
| E7 | pass: `-swap vmsumuhs vmsumuhm`: 22,311 mismatches, all on vmsumuhs |

All criteria passed. A full run takes about a minute on the G5.

The table the brief asks for (mismatches: the emulator against the real
instruction, all 32 registers and the VSCR word compared in every case):

| Instruction | Cases | Random | Edge | Mixed | Register blocks | SAT set by the G5 | Mismatches |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `vmuloub` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vmulouh` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vmulosb` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vmulosh` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vmuleub` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vmuleuh` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vmulesb` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vmulesh` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vsum4ubs` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 45,068 | 0 |
| `vsum4shs` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 64,915 | 0 |
| `vsum2sws` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 416,524 | 0 |
| `vsum4sbs` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 64,890 | 0 |
| `vsumsws` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 341,618 | 0 |
| `vmhaddshs` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 485,532 | 0 |
| `vmhraddshs` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 484,397 | 0 |
| `vmladduhm` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vmsumubm` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vmsummbm` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vmsumuhm` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vmsumuhs` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 713,919 | 0 |
| `vmsumshm` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vmsumshs` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 258,615 | 0 |
| `mfvscr` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `mtvscr` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 393,659 | 0 |
| `vaddcuw` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vsubcuw` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vpkpx` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vupkhpx` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `vupklpx` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `dst` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `dstst` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| `dss` | 1,572,864 | 1,048,576 | 262,144 | 262,144 | 6,144 | 0 | 0 |
| all 32 | 50,331,648 | | | | | | 0 |

"SAT set by the G5" counts the cases with SAT 0 before the run and 1 after
it; for `mtvscr` that is SAT moved in from vB.

What the self-tests showed: a single flipped result bit and a single flipped
SAT bit were each reported as exactly one mismatch, on the planted case.
Emulating `vmhaddshs` for `vmhraddshs` (they differ only by the rounding
constant 0x4000) gave 24,177 mismatches in 24,576 cases, the first ones off
by one in the last bit of a half word; emulating `vmsumuhm` for `vmsumuhs`
(modulo against saturation) gave 22,311. So the inputs reach the rounding
and the saturation paths.

### What this does not show

- The emulator has run only in a user process on the G5, not in a kernel
  and not on the console. The kernel side (fetching the word on the illegal
  instruction trap, the thread's saved vector registers, stepping past the
  word) is not written; it is AV-5's and needs the `platform` thread
  (`coordination/notes/platform.md`, entry of 2026-12-06).
- Whether the console lacks these instructions at all is AV-3's question.
- Words of the set with a reserved field set are refused (the kernel would
  then send the signal as today). What the G5 does with such words was not
  tried.
- `mtvscr` keeps NJ and SAT only: measured on the G5 (AV-1), not read; the
  manual's chapter 2 is not in the PDF that was read.
- **Not in the set:** floating-point instructions. IBM's article says a few
  are unsupported (study, section 2) and no source names one. If AV-3 finds
  some, their emulation needs floating point in the kernel or an exact
  software version, and the NJ mode; that is a task of its own.

### Read after the run: Tiger's kernel source (2026-12-06, 10:00 to 10:08)

To make the note for the `platform` thread concrete, Tiger's kernel source
was read on GitHub (`apple-oss-distributions/xnu`, tag `xnu-792.24.17`, the
version `osx360-drivers/docs/gpu-panic-and-interrupts.md` names), a public
page under the owner's "Yes to both" of 09:49. Nothing saved, nothing run.
The note (`coordination/notes/platform.md`, entry of 10:08) has every line
number; its 10:05 version is replaced, and a guess in it is withdrawn. In
short:

- `trap()` calls `perfTrapHook` before it turns an illegal instruction into
  `SIGILL` (`trap.c:138-139`, `509-523`): a place for the emulator that a
  kext can find at run time. CHUD uses the same pointer.
- VSCR of the trapping thread is in the trap's savearea, word 3 of
  `save_vscr` (`lowmem_vectors.s:2045-2064`, `status.c:379`); the 32
  registers are live or in the thread's `savearea_vec`, and the kernel's own
  read and write of them (`status.c`) show how to reach them. A register the
  program did not mark in VRSAVE is not saved.
- **Found for AV-2:** with `featAltivec` set, the kernel itself runs four
  instructions of the set in supervisor mode: `mfvscr` and `mtvscr` on every
  exception entry and exit, `vpkpx` when a thread is given the vector unit,
  `dssall` in several places. If one of them traps on the Xenon, the kernel
  fails before any emulator could act. Whether one does is not known.

## 2026-12-06: AV-3 prepared, the census kext (branch `altivec/census`)

Task 3 of the brief (lead, 10:20; go on again at 11:49 after the usage-limit
stop). The design, with every source and every way the test could take the
kernel down: `census/DESIGN.md` (`b430082`). In short: a kext loaded by hand
sets the kernel's trap hook `perfTrapHook` only around each probed word, with
interrupts off. `trap()` calls the hook before anything else, and with
`featAltivec` off a "vector unavailable" trap also arrives there as a program
trap. The hook takes only a trap at the probed word's address, steps over it
and records it.

### What is written (`1a5c2f9`)

| File | What |
| --- | --- |
| `census/words.awk` | the 175 forms of `instructions.tsv` as words, register fields chosen so that rA/rB are never r1 or r3; order: `mfvscr`, `mtvscr`, `vpkpx`, `dssall`, then `lvx`, `stvx`, `vxor`, then the rest |
| `census/harness.s` | runs one word: saves every register to a fixed address and puts it back from there; kernel: sets MSR[VEC], reads it back, skips the word if VEC did not stick, sets VEC again after the word; phase A runs no vector instruction but the word |
| `census/census_core.c`, `census.h` | phase A (does the word trap?) for all 175; phase B (results on four input sets, NJ=1) only if `lvx`, `stvx`, `mtvscr`, `mfvscr` ran |
| `census/AVCensus.cpp`, `Info.plist` | the kext: checks the hook's address (`AVCensusHook` 0x3639cc) and the code in `trap()` that loads it (`AVCensusTrapCode` 0xa7d18, words `0x3C400036 0x818239CC`), refuses if the hook is in use; results as the properties `CensusA`, `CensusB`, `CensusState`, a summary in the system log |
| `census/twin.c` | the same core and harness as a user program: the G5 reference |
| `tools/g5-census.sh` | the G5 build from clean, two twin runs, the checks |
| `tools/census-decode.py` | decodes the kext's `ioreg` output or the twin's; `compare` gives the table: works, traps, differs |

### Host results, 2026-12-06 11:56 to 11:58 (G5, load 0.98)

| Check | Result |
| --- | --- |
| Tiger's kernel on the G5 | MD5 `def99c6ef0231ea3c2a627dd26201371` (the Xbox's); `_perfTrapHook` 0x003639cc; its load found in `_trap` at 0x000a7d18 |
| Build from clean | kext and twin built, 0 errors (`census/results/g5-build.txt`) |
| K1 imports | 355 (`census/results/kext-imports.txt`) |
| K2 | no vector or floating-point instruction in the C and C++ parts |
| K3 | 2 imports not defined in Tiger's kernel: the reserved vtable slots `IORegistryEntry` 5 and `IOService` 3. The project's other kexts import the same two (the G5's `smp-imports.txt`, `ref-imports.txt`, `rt-imports.txt`). Tiger's link check decides |
| Twin on the G5 | phase A: 175 ran, 0 trapped; phase B: 700 records. Two runs identical, MD5 `de89a10a990cea267a311b71df494dfd` (`census/results/g5-twin.txt`) |
| Sanity | `mfvscr` gives VSCR = NJ as set; `vsldoi` (SH 5) on bytes 0x10.. and 0x20.. gives 0x15..0x24; `vctsxs` sets SAT on set 3 |
| The comparison can fail | twin against itself: works 175. A planted bit (vD of `vctsxs`, set 2): differs 1, exactly that word and set. A planted trap (`vpkpx`): traps 1 |

### Tiger's no-load link check

Allowed by the lead (`coordination/notes/altivec.md`, 11:33): only
`kextload -n -t -z` and `kextload -n -z -s` on a copy in `~/osx360-altivec/`,
never without `-n`, not while a claim says `quiet=yes`. Not at 11:57 (the
Xbox had just booted `smcsen` for the `platform` thread's idle test; from
11:57 its claim said `quiet=yes`), nor during the lead's shutdown chain
(12:16 to 12:21).

Run 2026-12-06 12:21 to 12:22:56, on the `au1` boot of 12:19:02 (cache boot,
one processor, nothing loaded by hand), in `~/osx360-altivec/census`; output
`census/results/xbox-link-check.txt`:

| Check | Result |
| --- | --- |
| The copy | `/mach_kernel` MD5 `def99c6ef0231ea3c2a627dd26201371` (the one the addresses came from); `AVCensus` `e9a59185deb9cac47ed578f440f6f20d` and `Info.plist` `a1ae226ca90c4e8255aaecfb337b0424`, both equal to the G5 build |
| `kextload -n -t -z` | exit 0, "appears to be valid" |
| `kextload -n -z -s sym -a fish.goldfish64.osx360.AVCensus@0x1e4bd000` | exit 0, symbol files written (`fish.goldfish64.osx360.AVCensus.sym` 89,988 bytes, `com.apple.kernel.6.0.sym` 184,532), so every import resolved, the two reserved vtable slots included. The form with `-a` is the one the `platform` thread used (`docs/platform-log.md:92`); without `-a` kextload asks for load addresses and links nothing (exit 1, first try at 12:21) |
| `kextstat` afterwards | no `AVCensus` (0 lines) |

**A rule broken:** the second check ran at about 12:22:53 to 12:22:56, inside
the `audio` thread's claim of 12:22 with `quiet=yes` (the owner's listening
test). My command printed the desk status but did not stop on it. About 3
seconds of processor time, nothing loaded. Written into the desk log (12:23),
`coordination/notes/audio.md` and the lead's notes. From now on a check of the
desk and the run on the Xbox go in one command that stops when a claim says
`quiet=yes`.

### Pass criteria for the sitting (written before any run on the Xbox)

Before the load:
- **P1** Base state: the default (`gdvfix` when written; **`rfsh1` since
  18:42**, see "The census on the base `rfsh1`"), a fresh boot, one
  processor, nothing loaded by hand (`desk.sh state`). The `altivec` thread
  holds the desk.
- **P2** `sysctl hw.optional.altivec` = 0.
- **P3** The copy on the Xbox is the one built: MD5 of
  `Contents/MacOS/AVCensus` and of `Contents/Info.plist` equal to the
  G5 build's.
- **P4** Tiger's link check passed (`kextload -n -t -z`: valid;
  `kextload -n -z -s`: exit 0).
- **P5** The state is written to the desk log and the system log
  (`logger`) before the load: a panic leaves nothing behind.
- **P6** The owner is at the console; announce, wait 5 seconds.

The run: `sudo kextload` of the copy (once), `ioreg -l -w0 -r -c AVCensus`
into a file, `sudo kextunload`, then `tools/host/xbox-health.sh`.

Pass, for the test itself (whatever the census finds):
- **C1** No panic. `kextload` returns 0 within 60 s; SSH answers within
  10 s after it.
- **C2** `CensusState` is `done` or `done, phase B not possible` (not
  `not run: …`). `CensusA` is 4,200 bytes (175 × 24), `CensusB` 67,200
  (700 × 96).
- **C3** All 175 A records carry the word of `words.txt`, and each outcome is
  `ran`, `TRAP` or `vecoff`.
- **C4** The system log has the summary line, and one `trap` line per A
  record that trapped (the counts are equal).
- **C5** `kextunload` returns 0; `AVCensus` is gone from `kextstat`.
- **C6** `xbox-health.sh` passes: SSH, WindowServer, Finder, Dock, the
  Ethernet transfer, audio.

The census's result is the `compare` table against `g5-twin.txt`. For AV-2
it means (`census/DESIGN.md`, section 3):
- None of `mfvscr`, `mtvscr`, `vpkpx`, `dssall` traps, and their phase B
  records match the G5: `featAltivec` can be tried in a sitting of its own.
- One of them traps or differs: the kernel cannot set `featAltivec` as it
  is; that goes to the `platform` thread.
- `vecoff` for all: MSR[VEC] cannot be set, so there is no AltiVec in
  supervisor mode; the track stops.

If it panics: the owner power-cycles; nothing loads the kext at boot (it is
only in `~/osx360-altivec/`). Record what was seen; no second try in the same
sitting.

**Replaced at 13:16 by "The census in groups" below**: the run is no longer
one load of all 175 words. The copy `~/osx360-altivec/census/AVCensus.kext`
of 12:22 is the old one-load build and must not be loaded.

### The census in groups (the lead, 12:59; written 13:05 to 13:16)

The lead's check of 12:59 (`coordination/notes/altivec.md`) found one thing
to change, by "a panic leaves nothing behind": `start()` ran all 175 words in
one load, so a stop at word N would name nothing. Now one load runs one
range of words, given in the plist, and between loads the PC keeps what ran.

What changed (branch `altivec/census`):
- `census/words.awk`: the words in eleven groups by kind (below), each form in
  exactly one group (checked); `out=g` writes `groups.txt`.
- `census/census_core.c`, `census.h`: `cs_run(r, first, count, do_b)`. Phase A
  over the range; with `do_b`, phase A over the range and over `lvx`, `stvx`,
  `mtvscr`, `mfvscr`, then phase B over the words of the range that ran.
  Every record outside the range says "notrun" and carries its word.
- `census/AVCensus.cpp`, `Info.plist`: the keys `AVCensusFirst`,
  `AVCensusCount` (0 = a dry load: the address checks, then "ready, nothing
  run", the hook never set), `AVCensusPhaseB`, `AVCensusGroup`; the
  properties `CensusFirst`, `CensusCount`, `CensusPhase`; the group in every
  log line.
- `census/Makefile`: one bundle per load, `run/g00` to `run/g12`, the same
  executable in each, and `run/loads.txt`. K4 checks that.
- `census/twin.c`: `census_twin first count phaseB`, the same ranges.
- `tools/census-decode.py merge`: one file from the loads of a sitting, with
  the checks C2 and C3 per load and the repeat check (below).
- `tools/census-sitting.sh`: `stage` (copy and link check), `pre` (P1 to P3),
  `run G` (one load), `merge`.

The loads (`run/loads.txt`):

| Load | Words | Count | What |
| --- | --- | ---: | --- |
| G00 | none | 0 | dry load: the address checks only, nothing armed |
| G01 | 0 to 3 | 4 | `mfvscr`, `mtvscr`, `vpkpx`, `dssall` (the kernel's own) |
| G02 | 4 to 6 | 3 | `lvx`, `stvx`, `vxor` (phase B's harness) |
| G03 | 7 to 16 | 10 | the other loads and stores (`lvebx` … `stvxl`, `lvsl`, `lvsr`) |
| G04 | 17 to 21 | 5 | streams (`dst`, `dstt`, `dstst`, `dststt`, `dss`) |
| G05 | 22 to 41 | 20 | integer add and subtract |
| G06 | 42 to 59 | 18 | average, maximum, minimum (integer) |
| G07 | 60 to 82 | 23 | logical, select, integer compare (with the record forms) |
| G08 | 83 to 104 | 22 | multiply, multiply-add, sum |
| G09 | 105 to 132 | 28 | permute, merge, splat, pack, unpack |
| G10 | 133 to 148 | 16 | shift and rotate |
| G11 | 149 to 174 | 26 | floating point, estimates, conversions |
| G12 | 0 to 174 | 175 | phase A again, then phase B over every word that ran |

**Host results, 13:11 (G5, load 0.04)**, `tools/g5-census.sh`:

| Check | Result |
| --- | --- |
| Kernel, addresses | MD5 `def99c6ef0231ea3c2a627dd26201371`; `_perfTrapHook` 0x003639cc; its load in `_trap` at 0x000a7d18 |
| Build from clean | 0 errors |
| K1 | 355 imports, **the same list as the 11:58 build** (`census/results/kext-imports.txt`): no new import |
| K2 | no vector or floating-point instruction in the C and C++ parts |
| K3 | the same 2 reserved vtable slots as before (Tiger's link check of 12:22 resolved them) |
| K4 | 13 bundles, one executable (MD5 `9c1579a6d879e3c93650cb677fe901e5`), plists differ only in their numbers |
| Twin by load | 13 loads, each run twice, the two runs identical |
| Merged twin | `merge` of the 13 loads: 175 of 175 words; the B load's repeat of phase A equal for 175, different for 0; `compare` against the twin over all words in one run: works 175 |
| Against the 11:58 reference | by word: phase A 175 of 175 records equal, phase B 700 of 700 (the order changed, the results did not) |
| The merge can fail | planted: a record that ran outside its load's range, a word in two A loads: both found (exit 1); a changed outcome in the B load's repeat: "different for 1: 10 lvsl"; a stop after G04: notrun 153, ran 22 |

**Tiger's link check of this build: passed** (P4), by the 11:33 terms
(`kextload -n` only, never while another thread's claim says `quiet=yes`),
on the `gdvfix` boot of 13:15:57 (base state, the lead's release of 13:19).
Record: `census/results/xbox-link-check-groups.txt`.
- 13:14:33: "No route to host" (the Xbox was off the network from 12:53 to
  13:16).
- 13:17:06 to 13:19:41, `stage`: the 13 bundles copied to
  `~/osx360-altivec/census-r/`, all 26 files equal to the G5 build by MD5;
  `uname`: xnu-792.24.17; `/mach_kernel` MD5 `def99c6e…`; `kextload -n -t
  -z` "appears to be valid", exit 0, for `g00` to `g11`. Then it stopped by
  itself: the network thread had claimed the desk with `quiet=yes` at 13:19.
  It ran inside the lead's claim of 13:17 (`quiet=no`, the lead's health
  check at 13:18), and its last step (`g11`, about 10 s) may have run into
  the first seconds of the network thread's claim (desk log, 13:20).
- 13:26:32: refused at once (the audio thread's claim, `quiet=yes`).
- 13:31:28 to 13:31:45, `linkcheck g12`, inside the audio thread's claim
  after it set `quiet=no` (13:31): MD5s again equal; `g12` valid, exit 0;
  `kextload -n -z -s sym -a fish.goldfish64.osx360.AVCensus@0x1e4bd000` exit
  0 for `g00` and `g12`, symbol files written (`AVCensus.sym` 91,464 bytes,
  `com.apple.kernel.6.0.sym` 184,532), so every import resolved, the two
  reserved vtable slots included; `kextstat`: no `AVCensus`.

### Criteria for the sitting in groups (written 13:16, before any run)

Before the first load: P1 to P6 as above, with these changes. **P3**: all 26
files of the 13 bundles in `~/osx360-altivec/census-r/` equal to the build
(`census-sitting.sh pre`). **P4**: the link check of this build (`stage`):
`kextload -n -t -z` "appears to be valid" for all 13 bundles, `kextload -n
-z -s … -a` exit 0 for `g00` and `g12`, no `AVCensus` in `kextstat`.

The run, each step one command from the PC (`census-sitting.sh run G`): the
announcement and 5 s; a desk note and a `logger` line with the group and its
words, and `sync`, **before** the load; `sudo kextload` (75 s at most);
`ioreg -l -w0 -r -c AVCensus` into `out/census/sitting/G.ioreg` on the PC;
`sudo kextunload`, the system log's `AVCensus` lines, `sync`; a desk note
with what ran and which load is next. Order: G00, G01 to G11, then G12 only
if G01 to G11 are all on the PC without a problem in `merge`. Then
`tools/host/xbox-health.sh`, then `census-sitting.sh merge`.

Pass, for each load:
- **C1** No stop. `kextload` returns 0 within 60 s; SSH answers after it.
- **C2** `CensusState`: G00 `ready, nothing run (count 0)`; G01 to G11
  `done`; G12 `done` or `done, phase B not possible`. `CensusA` 4,200 bytes
  and `CensusB` 67,200 for G01 to G12.
- **C3** In each record the word of `words.txt`; inside the load's range the
  outcome `ran`, `TRAP` or `vecoff`, outside it `notrun` (G12: also the four
  harness words). `merge` reports no problem.
- **C4** The system log has the load's summary line (with its group), and one
  `trap` line per A record of the range that trapped.
- **C5** `kextunload` returns 0; `AVCensus` is gone from `kextstat`.

After the last load: **C6** `xbox-health.sh` passes (SSH, WindowServer,
Finder, Dock, the Ethernet transfer, audio).

For the record, not a pass condition: **C7** the B load's repeat of phase A
equals the A loads' (`merge`: "different for 0"). A difference is a finding
about the Xenon, not a failure of the test.

**A stop in group G** (no answer within 75 s, or no SSH after the load): the
run ends there; nothing more is loaded in that sitting. The desk note and the
`logger` line written before the load name G and its words; the files of the
loads before G are on the PC. The owner looks at the screen (a photo if they
can) and restarts the console when they say so (CLAUDE.md, section 12); the
thread records what the owner saw. A later sitting runs G in halves
(`HALVE=G tools/g5-census.sh`, then `stage`) and the groups after G. No phase B in a sitting with a
stop.

### The census on the base `rfsh1` (the lead, 21:49; written 21:50 to 21:52)

The stick's default is `rfsh1` since 18:42 (`CLAUDE.md`, sections 4 and 12;
`coordination/notes/altivec.md`, 18:43): `XGDV.MKE`'s drivers with only
XenonPlatform changed (`XRF1.MKE`, XenonPlatform `b8b590fa…` from the `gpu`
thread's `bdee019`: the screen copy in bands of 16 rows, 10 ms apart, with
interrupts on). **This changes P1 only.** P1 is now: a fresh boot of
`rfsh1` with the driver cache (64684 free pages), one processor, nothing
loaded by hand, the `altivec` thread holding the desk.

Does `AVCensus` depend on anything `rfsh1` changed? Read in `bdee019`
(21:49 to 21:50):
- `AVCensus` imports only from the kernel (`OSBundleLibraries`: kernel,
  libkern, mach) and checks the kernel by the plist's two addresses and code
  words before anything runs. `rfsh1` does not change the kernel
  (`/mach_kernel` is on the SSD, not in the mkext); P3 and P4 check it again.
- `bdee019` changes one file of XenonPlatform, `XenonPE_GPU.cpp` (the
  timer's copy). Nothing in XenonPlatform at `bdee019` uses `perfTrapHook`,
  CHUD, the vector unit or floating point (`git grep`, 21:50); the
  `Emulate64` counter of `XenonPE_Patcher.cpp:345-380` is unchanged. So the
  hook is still 0 when the census starts (it refuses otherwise), and nothing
  else sets MSR[VEC].
- The copy now runs with interrupts on, from its work loop's timer, every
  10 ms while a screen is copied. The census turns interrupts off only
  around one word (`cs_arm` to `cs_disarm`, a few µs), so a band can wait
  that long at most; between words the copy may run in its own thread,
  which touches no state of the census (each word's registers and scratch
  are set again before it runs).
- `Emulate64`'s counter counts the census's trapping words too (they enter
  `Emulate64` as program exceptions): after the census the counter is not a
  count of `dcbz` traps alone.

Nothing in the kext, the bundles or the scripts needs a change for
`rfsh1`. The C criteria stay as written. C6 (the health check) is compared
with the health check of the same `rfsh1` boot before the census, not with
numbers of `gdvfix`.

**Tiger's link check on `rfsh1`: open.** At 21:49 the `audio` thread held
the desk with `quiet=yes` (its `au6` sitting with the owner), so nothing
ran. The pass of 13:31 covers the same kernel (`def99c6e…`) and the same 13
bundles; `census-sitting.sh pre` checks the copies' MD5s again at the
sitting, and `linkcheck` can run in a minute when the desk is not quiet.

**For the owner** (what the sitting asks of you): you are at the console for
about 15 minutes and watch the screen. The thread announces each of the 13
loads and waits 5 s; each load takes about half a minute. In each the kernel
runs one group of up to 28 instructions the Xenon may not have (the last
load all 175 again, with results), one at a time, with a safety catch for
each. You do nothing unless the screen freezes or shows a
panic: then you take a photo if you can and tell the thread, and it stops.
A panic would mean the Xenon reacts to one of the instructions of that group
in a way the kernel cannot catch (another kind of exception, or a wrong
decoding); that is itself the census's answer, and the group's name is
already written on the PC and in the desk log. Nothing is installed: the
kext is only in a folder of the thread, the stick and the system are not
touched, so the console ends a panic as after any restart: you switch it off
when you say so, and it starts the default `rfsh1` again (from off by the
eject button, or through Aurora and XeLL, as the lead asks). No second try
that evening.

**Ready for a stop: a group in halves** (the one host step of this block,
21:51 to 21:52). `HALVE="G05" tools/g5-census.sh` builds that group as two
loads, `G05a` and `G05b` (plist group numbers 501 and 502), the other loads
unchanged; `CENSUS_OUT` puts a test build elsewhere than the staged one.
`census-sitting.sh run G12` now accepts any set of A loads that `merge`
passes. Tested on the G5 (load 0.35), 21:51:
- the build without `HALVE`: all 26 files byte-identical to the bundles
  staged on the Xbox at 13:17 (the build is reproducible);
- `HALVE=G05`: 14 loads, `G05a` words 22 to 31, `G05b` 32 to 41, the same
  executable (`9c1579a6…`), K1 355, K4 pass; the twin of each load run twice,
  identical; the 14 loads merged: 175 of 175 words, records identical to
  the 13-load reference `census/results/g5-twin-groups.txt`.

### The sitting's terms of 2026-12-07 (the lead, 09:08; written 09:09 to 09:14, before any load)

The owner's go for the census, 09:05 in the lead's thread (desk log 09:05),
to "Do you want the AltiVec census today?": "Yes, census today". Not given
yet: the shutdown of the current boot and the eject start; nothing is
claimed or loaded before the lead's message that the base state is there.

Two faults of `tools/census-sitting.sh` (`32bcc45`) found by the lead's
looks on the Xbox at 09:06, fixed here:
- **ioreg.** Tiger's `ioreg` has no `-r`, and `-l` and `-c` exclude each
  other: the run step would have written an empty file and then unloaded the
  kext. Now `ioreg -w0 -c AVCensus` (the whole tree, the class's node with
  its properties in braces; the decoder finds the keys by name).
- **P2.** This Tiger has no `hw.optional.altivec` (`sysctl hw.optional`:
  `floatingpoint`, `64bitops`). P2 is now: `hw.vectorunit` = 0 and no
  `hw.optional` name containing `altivec`. P1: `hw.availcpu` = 1 and
  `hw.activecpu` = 1.

The run step, in this order (`census-sitting.sh run G`): announcement and
5 s; desk note, `logger` line, `sync`; `sudo kextload` (75 s at most);
**`sudo dmesg` into `G.dmesg`** at once (T3); `ioreg -w0 -c AVCensus` into
`G.ioreg`; **T1**; only then `sudo kextunload`; `system.log` by `sudo tail`
from this load's `logger` line on into `G.syslog` (T4: no `sudo grep` with
the pattern); C1 to C5 into `G.result`; desk note.

- **T1** The kext is unloaded only after `census-decode.py check` passes:
  `CensusState`, `CensusFirst`, `CensusCount`, `CensusPhase` each found once,
  the range equal to the load's, and for G01 to G12 `CensusA` 4,200 and
  `CensusB` 67,200 bytes. If not: no unload, a desk note, the run stops, the
  lead is told; the kext stays loaded and its properties readable.
- **T2** G00 (the dry load) is the test of the chain on Tiger: load, dmesg,
  ioreg, decode, unload. `run` refuses G01 and later until `G00.result` says
  `G00 pass C1 C2 C5`. G00 has no `CensusA`/`CensusB`, so whether Tiger's
  `ioreg` prints a 67,200-byte data property in full is first seen at G01
  (not known; T1 catches it with the kext still loaded).
- **T3, C4 judged so:** the properties are the result. `census-decode.py
  logcheck` takes the kernel's lines of this load (dmesg from this load's own
  `start`/`ready` line on; `system.log` lines with `kernel[0]: AVCensus: `
  from this load's `logger` line on). **pass**: the summary line and one
  `trap` line per trapped word, all agreeing with the record; **pass with
  lost lines**: lines missing, none disagreeing (counted, not a failure);
  **FAIL**: a line that disagrees with the record (a word that did not trap,
  another trap number or SRR1). A FAIL stops the run.
- **T4** `system.log` is cut at the load's `logger` line and filtered by
  `kernel[0]:`; nothing greps it with the pattern under `sudo`.
- **T5** `census-sitting.sh pre`, on the fresh boot inside the claim: P1,
  P2, P3, no `AVCensus`, then **P4, the link check on this boot** (13
  bundles valid, `-s` exit 0 for g00 and g12, no `AVCensus`), then **T6**,
  the health check before (`xbox-health.sh --no-gpu-suite`, the main
  checkout's script, its MD5 in `pre.txt`); `PRE PASS` only if all pass.
  `run` refuses without `PRE PASS` or when `kern.boottime` differs from
  pre's (a restart since).
- **T6** after the last load: `census-sitting.sh health` (the same script,
  with the crash-log count of before): C6.

C1, C2, C3, C5 and C7 and "A stop in group G" stay as written at 13:16.

**Host test, 09:12 to 09:14** (`tools/census-hosttest.py`): the G5 twin's
records of the 13 loads wrapped as Tiger's whole tree (193 node lines, the
properties in braces): T1 passes for all 13; `merge` of the 13 trees equals
`merge` of the twin's own files (175 of 175 words, repeat of phase A equal
for 175); T1 refuses a `CensusB` without its closing `>`, one 2 bytes short,
an empty output, a tree without the properties, two nodes, and the record
of another load; C4 on a record with two trapped words: all lines (pass),
one lost (pass with lost lines), only `system.log` (pass), the start line
lost so older lines are ignored (pass with lost lines), another SRR1 (FAIL),
a line for a word that ran (FAIL): 26 of 26 as expected. The group numbers
(`G05a` 501) and the `system.log` cut tested by hand. The kext and the
bundles are unchanged (no rebuild; the 26 files on the Xbox stay valid).

### The census on the Xbox, 2026-12-07 09:15 to 09:25 (the owner at the console)

The owner's go: "Yes, census today" (09:05, the lead's thread, desk log).
The state: the lead's base check of 09:15 (eject start of the default
`rfsh1`, boot 09:14:09, `kern.boottime` 1796631249, 64684 free pages with
the cache, one processor, nothing loaded by hand). Claim 09:15 (`quiet=yes`),
release 09:25. Branch `altivec/census`, the build of `cb010c1` (13 bundles,
executable `9c1579a6…`), script `88d1afd`. Records:
`census/results/sitting-2026-12-07/` (`table.md`, `merged.txt` SHA-1 in
`merged.txt.sha1`, `results.txt`, `pre.txt`, `health.txt`, the ownership
listings).

- **`pre` 09:16 to 09:17: PRE PASS** (P1 one processor, P2 `hw.vectorunit`
  0 and no `hw.optional.altivec`, P3 26 files, P4 the link check on this
  boot, HEALTH PASS).
- **G00, first attempt, 09:17:45: C1 FAIL, nothing loaded.** `kextload`:
  "not authentic (check ownership and permissions)", exit 1 after 2 s;
  `AVCensus` in kextstat 0, no line in dmesg. The copies belonged to the
  user (uid 501). **Tiger's `kextload -n -t` did not see the ownership, so
  P4 does not prove that a bundle loads.** The lead's word (09:19): the
  first load had not reached the kernel, so this was not a second try;
  `sudo chown -R root:wheel` on the 13 bundles (listings before and after:
  65 entries uid 0 gid 0, none writable by group or others), G00's records
  to `sitting/G00-attempt1/`, `pre` again (09:19 to 09:21: PRE PASS).
  **The `stage` step sets root:wheel from now on.** The owner saw Tiger's
  dialog for the refused load of 09:17:45 (the lead's note in
  `coordination/notes/altivec.md`, 09:22).
- **G00 to G12, 09:21:18 to 09:24:34: all 13 loads pass C1, C2, C3, C5;
  C4 pass for all 13, 0 lines lost.** Each load 1 to 2 s; no stop. G01's
  record: Tiger's `ioreg -w0 -c` prints `CensusA` (4,200 bytes) and
  `CensusB` (67,200) in full (T1).
- **C6** `health` after the last load: HEALTH PASS (crash logs as before).
- **C7** G12's repeat of phase A equals the A loads for 175 of 175 words.

**The census: of 175 forms, 150 work (ran, and all 4 input sets equal to
the G5), 22 trap, 3 differ.**
- **The four supervisor instructions work**: `mfvscr`, `mtvscr`, `vpkpx`,
  `dssall` ran in the kernel and gave the G5's results. The kernel's own use
  of them is not in the way of AltiVec on the Xenon (AV-2).
- **22 trap, all of group G08 (multiply and sum) and nothing else**:
  `vmhaddshs`, `vmhraddshs`, `vmladduhm`, `vmsumubm`, `vmsummbm`,
  `vmsumuhm`, `vmsumuhs`, `vmsumshm`, `vmsumshs`, `vmuleub`, `vmulesb`,
  `vmuleuh`, `vmulesh`, `vmuloub`, `vmulosb`, `vmulouh`, `vmulosh`,
  `vsum4ubs`, `vsum4sbs`, `vsum4shs`, `vsum2sws`, `vsumsws`. Each with trap
  number 0x1C and SRR1 0x02081030, one kernel line each. All 22 are in
  AV-4's emulator; its other ten forms (`mfvscr`, `mtvscr`, `vaddcuw`,
  `vsubcuw`, `vpkpx`, `vupkhpx`, `vupklpx`, `dst`, `dstst`, `dss`) do not
  trap.
- **3 differ from the G5, only on input sets 1 to 3** (set 0, all zeros,
  equal): `vsl` and `vsr` (the inputs of those sets do not have the same
  shift count in every byte; whether the manual leaves the result open for
  such inputs was not checked in this block), and `vlogefp` (an estimate:
  the low bits of the results differ, e.g. `C27AAE00` on the Xenon,
  `C27AB700` on the G5).
- No floating-point form traps (G11: 26 of 26 ran).

### The three differences against the manual (the lead, 09:49; read 09:49 to 09:50)

The pages `instructions.tsv` names, read in the text of `PPCISA.pdf` on the
G5 (`~/osx360-build/altivec/src-study/ppcisa.txt`, AV-1's extraction;
nothing downloaded). The inputs recomputed from `census_core.c`'s
`set_inputs` (vB is v5 in all three words).

| Form | Sets that differ | Example (set 1, element 0 or the whole vD) | The manual | Verdict |
| --- | --- | --- | --- | --- |
| `vsl` | 1, 2, 3 | Xenon `1022489841A2858C…`, G5 `1022489942A58B98…` | p. 6-134 (PDF 371): "The contents of the low-order three bits of all byte elements in vB must be identical to vB[125–127]; otherwise the value placed into vD is undefined." | allowed by the manual |
| `vsr` | 1, 2, 3 | Xenon `1008444231A0542C…`, G5 `100884826140A858…` | p. 6-146 (PDF 383): the same sentence for `vsr` | allowed by the manual |
| `vlogefp` | 1, 2, 3 (7 of 12 elements) | log2 of 1.36485e-19 = -62.66789: Xenon `C27AAE00` (-62.66992), G5 `C27AB700` (-62.67871) | p. 6-69 (PDF 306): "the value placed into the element of vD may vary between implementations"; the absolute error is at most 2^-5 | allowed by the manual |

- `vsl`, `vsr`: in sets 1 to 3 the low three bits of vB's bytes are not all
  equal (set 1: 0 to 7; set 2: 1 to 7; set 3: 0 to 6), so the result is
  undefined there. Set 0 (all zeros, every count 0) is defined, and there the
  Xenon equals the G5.
- `vlogefp`: all 7 differing elements are within the bound on both
  machines; the largest error is the G5's, 0.02085 (bound 0.03125); the
  Xenon's largest is 0.00512.

**What it means.** None of the three traps, so the emulator never sees them
and needs no change. A program that relies on the G5's exact `vsl`/`vsr`
result with unequal shift counts, or on the G5's exact `vlogefp` bits,
relies on what the manual leaves to the implementation; it gets other
values on the Xenon, and nothing in the kernel can change that.

## 2026-12-06: AV-5, host part: the emulator on a trap, in user mode on the G5

Task 4 of `docs/threads/altivec.md` (the lead, 12:23). Branch
`altivec/av5-host`, cut from `altivec/census` (65eeee3). Nothing on the Xbox.

### The harness (written 12:10 to 12:29)

`src/avtest.c` (AV-1's program) has four new options; without them it runs
as before.
- `-trap NAME` (may be given several times), `-trap-emu` (every form AV-4's
  emulator takes): the chosen forms run from a copy of their stub in a page of
  their own (`mmap`, 8 KB). In the copy the word's primary opcode 4 or 31 is
  replaced by 1, the other 26 bits stay; the copy is flushed to the
  instruction cache (`dcbst`, `sync`, `icbi`, `isync`). Opcode 0 is not used:
  on the 970, opcode 0 with extended opcode 256 is `attn`, and 4 -> 0 would
  turn `vaddubs` into that word. Whether `attn` is enabled on this G5 is not
  known.
- The SIGILL handler acts only on such a word in that page. It takes the
  primary opcode back from the table and the other 26 bits from the trapping
  word, copies the 32 vector registers and VSCR out of the signal context
  (`uc_mcontext->vs.save_vr`, `save_vscr[3]`), calls `av_emu`, writes them
  back, sets `ss.srr0` to the next word and returns; sigreturn loads the
  context. It refuses (and the signal goes on as an ordinary trap) when
  `vs.save_vrvalid` is not 0xFFFFFFFF (the kernel did not put every register
  in the context; AV-1's harness sets VRSAVE to all ones during a run) or
  when `av_emu` does not take the word.
- `-trap-nowrite`: a self-test; the handler steps over the word but writes
  nothing back.
- `-list-emu`: the names of the forms that `-trap-emu` forces.
- The counts go to standard error: `emulated N traps (context without all
  registers X, refused Y)`. Standard output is unchanged, so a run is
  compared with `reference/g5.txt` byte for byte.
- `Makefile`: `build/av_emu.o` from `emu/av_emu.c` as `emu/Makefile` builds it
  for the kernel (`gcc-4.2 -mkernel`), linked into `avtest`.

### Pass criteria (written 12:29, before the first run)

- **T0** `make clean all` on the G5 passes B1 to B4 (`tools/check-build.sh`).
- **T1** A run without options: its SHA-1 equals `reference/g5.txt.sha1`
  (8f2e6b09…). If not, the difference is reported and T2 to T3 are judged
  against this run instead.
- **T2** For each name of `-list-emu`, `avtest -trap NAME`: standard output
  byte-identical to the reference; standard error `emulated` > 0, `context
  without all registers 0`, `refused 0`; exit status 0.
- **T3** `avtest -trap-emu`, twice: both byte-identical to the reference;
  `emulated` equals the sum of the T2 counts; 0 and 0; exit status 0.
- **T4** The control `avtest -trap-emu -trap-nowrite`: it must differ.
  `avcompare.py --table` reports `wrong result` for every forced form that
  writes a register (all but `dst`, `dstt`, `dstst`, `dststt`, `dss`,
  `dssall`), and nothing for any other form. This shows the traps really
  happened and the write-back is what makes T2 and T3 right.

### Run 1 (12:31, commit 1da2030): failed; sigreturn ignores the vector state

G5 load 0.99 before, 1.62 after. T0 passed (B1 to B4). T1 passed: the plain
run is byte-identical to `reference/g5.txt`. Every forced word trapped and
was emulated (35 forms, 0 refused, every context held all 32 registers), and
stepping over the word worked. But the 29 forms that write a register came out
with vD unchanged (`d0d1…df`, its value before): their lines were the same as
in the control without write-back. The 6 stream forms passed. T3 also counted
4304 traps against 4313 summed in T2 (open; see run 2).

A probe (not kept; 12:33 to 12:34, `~/osx360-build/altivec/sigvec/`) found
why. A SIGILL handler on the G5 sets v3 in four ways; v3 after the return:

| The handler changes | VRSAVE 0x10000000 | VRSAVE 0xFFFFFFFF |
| --- | --- | --- |
| SRR0 only | unchanged | unchanged |
| `uc_mcontext->vs.save_vr[3]` and SRR0 | unchanged | unchanged |
| also the second copy at `uc_mcontext` + 0x408 (its `vs` at + 0x660) and its SRR0 | unchanged | unchanged |
| the live v3 (`lvx` in the handler) and SRR0 | **the new value** | **the new value** |

In every case `uc_mcsize` was 1032 (0x408: the 32-bit context with the
vector state), `save_vrvalid` equalled VRSAVE, and the two copies were equal
when the handler was entered. Read in Leopard's `libSystem` with `otool`
(`__finish_sigtramp`): for the styles 50 and 55 it compares the 32-bit
context with the copy at + 0x408 (state, then 0x108 bytes of floating point,
then for 55 the 0x240 bytes of vector state) and calls `sigreturn` with
style 35 if they differ, else with the copy and style 45 (40 or 30 without
vectors). Which of these the kernel loads the vector state for was not read
(xnu-1228's `sigreturn` is not on this computer, and web reading is paused):
**measured is only that none of the four changes the registers through
the context.** On Tiger (xnu-792, the Xbox) it is not known.

Change for run 2: the handler also loads all 32 registers and VSCR into the
unit (`av_pre_setall` in `src/harness.s`), after writing the context as
before. The criteria T0 to T4 stay as written.

### Run 2 (12:36): T2 passed; T3 and T4 failed on a count only

G5 load 0.16 before, 0.62 after. T0, T1 passed. **T2 passed: 35 of 35
forms, each forced alone, byte-identical to the reference.** Both `-trap-emu`
runs were byte-identical to the reference, and the control differed in
exactly the 29 forms that write a register. But both counted 4304 traps
against a T2 sum of 4313: `-trap NAME` chose forms by name or base name (as
`-only` does), so `-trap dst` also forced `dstt`, `-trap dss` also `dssall`,
`-trap dstst` also `dststt`: 4 + 1 + 4 = 9 traps counted twice. The harness,
not the emulator: `-trap` now takes the exact name only, so that each T2 run
forces exactly one form. The criteria stay as written.

### Run 3 (12:36 to 12:37): passed

G5 (Mac OS X 10.5.8, xnu-1228.15.4) load 0.57 before, 1.14 after. Output of
`tools/g5-trap.sh`: `emu/results/g5-trap.txt`.

| Criterion | Result |
| --- | --- |
| T0 | pass: B1 to B4 (459 stub words) |
| T1 | pass: the plain run is byte-identical to `reference/g5.txt`, SHA-1 8f2e6b09… |
| T2 | **pass: 35 of 35 forms, each forced to trap alone, byte-identical**; 0 refused, every context held all 32 registers |
| T3 | **pass: all 35 forms forced at once, twice: both byte-identical (SHA-1 8f2e6b09…), 4304 traps each, = the T2 sum** |
| T4 | pass: without write-back, 4279 of 4304 lines differ, in exactly the 29 forms that write a register; the 6 stream forms and every other form equal |

Traps per form: 163 for each two- and three-operand form, 96 for `vupkhpx`
and `vupklpx`, 12 `mtvscr`, 4 `mfvscr`, 4 each `dst`, `dstt`, `dstst`,
`dststt`, `dss`, 1 `dssall`.

So AV-4's emulator, called from a trap on the vector state of the
interrupted thread, gives AV-1's reference results bit for bit, form by form
and all at once. What this does not show: the kernel path (no kernel code
ran), Tiger's signal path, and anything about the Xenon.

### Speed (12:39 to 12:43): one instruction, real and emulated, on the G5

`emu/emubench.c`, run by `tools/g5-bench.sh`; output `emu/results/g5-bench.txt`.
G5: PowerMac11,2, 2 processors, `hw.cpufrequency` 2,000,000,000,
`hw.tbfrequency` 33,330,403 (30 ns per tick). Load 0.25 to 0.99 during the
runs (the other building threads; `nice`). Every time is the minimum over
repetitions: real 40 runs of 4096 copies, `av_emu` 5 x 200,000 calls, trap
5 x 4,000 round trips.

- **Real, independent**: 4096 copies that do not depend on each other
  (vD = v3, vA = v4, vB = v5, vC = v6), minus an empty stub: throughput.
- **Real, dependent**: every operand field v3, so each copy waits for the one
  before: latency. (For `mfvscr`, `mtvscr`, `dst`, `dstst`, `dss` the same
  word.)
- **`av_emu`**: one call on a state in memory, the kernel's object (`gcc-4.2
  -mkernel -O2`).
- **Trap round trip with emulation**: the forced word through a SIGILL
  handler that does what `avtest -trap` does (copy 32 registers and VSCR out
  of the context, `av_emu`, write the context and the unit, step over the
  word), with VRSAVE all ones.

Build C (12:42, two runs; the table is run 1, run 2 agrees within 1% for the
real and `av_emu` columns and 4% for the traps):

| Form | Real, independent: ns (cycles) | Real, dependent: ns (cycles) | `av_emu`: ns (cycles) | `av_emu`, build B: ns | Trap round trip with emulation: µs | Trap / real |
| --- | --- | --- | --- | --- | --- | --- |
| `vmuloub` | 0.50 (1.0) | 2.49 (5.0) | 235.1 (470) | 180.0 | 40.6 | 81577 |
| `vmulouh` | 0.50 (1.0) | 2.49 (5.0) | 109.6 (219) | 112.4 | 39.6 | 79562 |
| `vmulosb` | 0.50 (1.0) | 2.49 (5.0) | 309.9 (620) | 306.9 | 40.5 | 81325 |
| `vmulosh` | 0.50 (1.0) | 2.49 (5.0) | 160.1 (320) | 156.6 | 40.1 | 80548 |
| `vmuleub` | 0.50 (1.0) | 2.49 (5.0) | 235.1 (470) | 179.1 | 40.6 | 81429 |
| `vmuleuh` | 0.50 (1.0) | 2.49 (5.0) | 110.0 (220) | 109.2 | 40.1 | 80530 |
| `vmulesb` | 0.50 (1.0) | 2.49 (5.0) | 311.7 (623) | 307.6 | 39.9 | 80129 |
| `vmulesh` | 0.50 (1.0) | 2.49 (5.0) | 151.8 (304) | 146.0 | 38.8 | 77971 |
| `vsum4ubs` | 0.50 (1.0) | 2.49 (5.0) | 149.4 (299) | 146.4 | 40.1 | 80430 |
| `vsum4shs` | 0.50 (1.0) | 2.49 (5.0) | 224.1 (448) | 232.5 | 39.9 | 80188 |
| `vsum2sws` | 0.50 (1.0) | 2.49 (5.0) | 64.7 (129) | 60.1 | 40.4 | 81038 |
| `vsum4sbs` | 0.50 (1.0) | 2.49 (5.0) | 284.2 (568) | 280.0 | 40.3 | 80822 |
| `vsumsws` | 0.50 (1.0) | 2.49 (5.0) | 72.0 (144) | 58.2 | 40.3 | 80979 |
| `vmhaddshs` | 0.50 (1.0) | 2.49 (5.0) | 448.7 (897) | 466.1 | 40.7 | 81726 |
| `vmhraddshs` | 0.50 (1.0) | 2.49 (5.0) | 449.9 (900) | 459.5 | 40.7 | 81729 |
| `vmladduhm` | 0.50 (1.0) | 2.49 (5.0) | 321.6 (643) | 333.2 | 40.7 | 81769 |
| `vmsumubm` | 0.50 (1.0) | 2.49 (5.0) | 260.6 (521) | 276.9 | 39.2 | 78646 |
| `vmsummbm` | 0.50 (1.0) | 2.49 (5.0) | 336.4 (673) | 352.5 | 40.7 | 81712 |
| `vmsumuhm` | 0.50 (1.0) | 2.49 (5.0) | 189.3 (379) | 210.8 | 40.2 | 80731 |
| `vmsumuhs` | 0.50 (1.0) | 2.49 (5.0) | 235.8 (472) | 256.5 | 40.5 | 81330 |
| `vmsumshm` | 0.50 (1.0) | 2.49 (5.0) | 242.8 (486) | 267.7 | 39.0 | 78381 |
| `vmsumshs` | 0.50 (1.0) | 2.49 (5.0) | 319.4 (639) | 342.1 | 40.3 | 80826 |
| `mfvscr` | 5.49 (11.0) | 5.49 (11.0) | 44.1 (88) | 45.0 | 39.7 | 7232 |
| `mtvscr` | 5.49 (11.0) | 5.49 (11.0) | 26.0 (52) | 26.5 | 40.2 | 7318 |
| `vaddcuw` | 0.50 (1.0) | 1.00 (2.0) | 59.0 (118) | 60.2 | 40.1 | 80412 |
| `vsubcuw` | 0.50 (1.0) | 1.00 (2.0) | 62.6 (125) | 63.1 | 40.4 | 81188 |
| `vpkpx` | 0.52 (1.0) | 1.00 (2.0) | 162.3 (325) | 134.0 | 40.3 | 77411 |
| `vupkhpx` | 0.52 (1.0) | 1.00 (2.0) | 90.4 (181) | 111.2 | 40.3 | 77439 |
| `vupklpx` | 0.52 (1.0) | 1.00 (2.0) | 103.4 (207) | 106.0 | 40.4 | 77763 |
| `dst` | 4.99 (10.0) | 4.99 (10.0) | 20.0 (40) | 21.5 | 40.1 | 8036 |
| `dstst` | 4.99 (10.0) | 4.99 (10.0) | 17.0 (34) | 18.5 | 40.3 | 8074 |
| `dss` | 4.99 (10.0) | 4.99 (10.0) | 21.0 (42) | 21.9 | 39.6 | 7939 |

Once per run:

| Round trip | Run 1 | Run 2 |
| --- | --- | --- |
| Null trap (the handler only steps over the word), VRSAVE all ones | 38.3 µs | 37.0 µs |
| Null trap, VRSAVE one bit (v3) | 37.9 µs | 37.6 µs |
| One `getppid` system call, for scale (not the trap path) | 1.61 µs | 1.59 µs |

What the numbers say:
- On the G5 every form of the set runs at one per cycle (0.50 ns); a chain
  of dependent ones takes 5 cycles each for the multiply and sum forms and 2
  for `vaddcuw`, `vsubcuw`, `vpkpx`, `vupkhpx`, `vupklpx`. `mfvscr` and
  `mtvscr` take 11 cycles, `dst`, `dstst`, `dss` 10 (all in a row of 4096).
- `av_emu` takes 17 to 450 ns (34 to 900 cycles): the stream forms and
  `mtvscr` least, `vmhaddshs` and `vmhraddshs` most. For the 27 compute
  forms (59 to 450 ns) that is 118 to 900 times the real instruction's
  throughput; for `mfvscr`, `mtvscr`, `dst`, `dstst`, `dss` (17 to 44 ns
  against 5.0 to 5.5 ns) 3.4 to 8 times.
- **Placement matters**: build B (12:40; the same `av_emu.o`, at another
  address because the benchmark's own code was different) gave up to 24%
  more or less per form (column "build B"; `vmuloub` 180 against 235 ns,
  `vupkhpx` 111 against 90). Builds A (12:39) and C agree within 4%. So each
  `av_emu` number is good to about a quarter; AV-7 must measure its own
  build.
- **In user mode the signal is everything**: a round trip costs 37 to 41 µs
  (74,000 to 82,000 cycles), about 80,000 times the real instruction; a null
  trap costs 37 to 38 µs, so the emulation inside it (about 2 µs with the
  copies) is in the noise. VRSAVE did not change the null trap measurably.
  The kernel path (section 2 of the design) has no signal delivery and no
  sigreturn; it was not measured, because no kernel code may run here. The
  system call shows that one entry into Leopard's kernel and back costs
  1.6 µs on this G5; what the trap path costs in the kernel is not known.
- In each run the first emulated trap (of 640,000) found a context without
  all 32 registers (`save_vrvalid` not all ones), although VRSAVE was all
  ones at the trap: the thread's vector state had been saved earlier, under
  the VRSAVE of the C code, and was not live again. The saved state follows
  the VRSAVE of the moment it was saved. This matters for the kernel design.

### The kernel design and the note (12:44 to 12:48)

- `emu/KERNEL-DESIGN.md` (0df0f77): where the trap arrives (`perfTrapHook`,
  `trap.c:138-139`), where the registers are (live or in the savearea; two
  ways to reach them, the one in the unit proposed), VSCR and VRSAVE through
  the trap's savearea, cost, six processors, what the census must answer
  (section 7), pages to read (section 8).
- `coordination/notes/platform.md`, entry of 12:48: what `XenonPlatform`
  would need. Information only, nothing to do before the census.

### The reading for the design (12:50 to 13:03)

Web reading allowed again (the lead, 12:25, quoting the owner at 12:24:
"Yes, same terms"). Public source only, saved into a folder of its own in
this session's scratch space, never run, read with `grep`, `sed` and Python
`-I`; the addresses are in `coordination/notes/lead.md`. Offsets checked
in the Tiger kernel on the G5 with `otool -tv` (MD5 `def99c6e…`, load 0.02
at 12:58). `emu/KERNEL-DESIGN.md` now says, with file, line and address:

- **The word**: `Emulate64` has already fetched it and stored it in
  `save_misc2` (savearea + 0x58; fetch 0xb1588, store 0xb159c); the hook
  needs no `copyin`. On the way to the hook nothing changes `save_srr0`
  (only an emulated word gets + 4). A thread that runs a virtual machine
  passes along before the fetch: the hook refuses when `runningVM`
  (0x08000000) is set in `spcFlags` (per_proc + 0x14, 0xb1550).
- **Interrupts are off at the hook** for user traps too (`trap.c:151-155`;
  turned on only at `:402-403`, after the hook).
- **Every offset the hook needs**, each found in a kernel routine that uses
  it: per_proc + 0x200 from the thread, `VMX_owner` + 0x34, `cpu_number`
  + 0x0, `liveVRS` + 0x30, `curctx` thread + 0x1B0, `VMXcpu` + 0x18,
  `save_vscr` + 0x1C0 (word 3 + 0x1CC), `save_vrsave` + 0x1BC,
  `save_vrvalid` + 0x7C. Masks: illegal instruction 0x00080000, MSR[PR]
  0x00004000.
- **Lazy switching on six processors**: with more than one processor every
  context switch saves the outgoing thread's live vector context
  (`pcb.c:142-155`); `vec_save`, `toss_live_vec`, `find_user_vec` turn
  interrupts off themselves and may be called from the hook;
  `toss_live_vec` clears the owner on the other processor atomically.
  `vec_save` with VRSAVE 0 throws the live context away (way 1's limit).
  Way 1 is now fully described (for case B); the proposal stays way 2.
- **The sigreturn finding of Run 1, explained**: `sendsig` gives a thread
  with vector state the style 60 (50 + 5 + 5, dual context); neither Libc's
  trampoline nor `sigreturn` knows 60, and `sigreturn`'s `default` is the
  32-bit context without vectors. Same in Tiger's source, and every task on
  the Xbox has the 64-bit register set (`task.c:405`; `is_64signalregset`
  at 0x4142c returns that bit). So on Tiger too a handler must write the
  live registers (not measured there).

Left not known, needing the Xbox: which exception the Xenon raises for a
missing form and with what SRR0 (census); case B (user mode, VEC off, a
later sitting); whether each hardware thread has its own vector registers
(`VMX128-SOURCES.md` has no source on it); the kernel path's cost (AV-7).

## 2026-12-07: AV-4 open point: reserved fields on the G5

The lead, 06:47 by its message (the owner away for an hour): one open item of this log
that needs the G5 but neither the owner nor the Xbox. The one left is
AV-4's "What the G5 does with such words was not tried": `av_emu` refuses a
word of its set with a reserved field not zero (the kernel would then send
`SIGILL`, as today). Whether a real Mac does the same decides whether the
emulator matches it there.

`emu/rsvprobe.c` (target `build/rsvprobe`, not in `all`): the set's ten
forms that have reserved fields (`mfvscr`, `mtvscr`, `vupkhpx`, `vupklpx`,
`dst`, `dstt`, `dstst`, `dststt`, `dss`, `dssall`), each reserved bit alone
and all at once: 78 words. Each runs on the G5 in a child process through
AV-4's `harness.s` (all 32 vector registers and VSCR in and out), so a trap
ends only the child. A word that runs is compared with its form's word
without the bit, on the same inputs.

### Criteria (written 06:46, before the first run)

- **R1** Every base word runs on the G5, twice with the same registers, and
  `av_emu` takes it as its form (`bad=0`).
- **R2** Every variant is classified: trap, runs with the base's result, or
  runs with another result; `g5_other=0`; `emu_takes=0` (the emulator
  refuses all, as written).
- **R3** The self-checks: opcode 0 traps, `mfvscr` into v5 instead of v3
  shows as a difference (`selfcheck pass`).
- **R4** Two runs give byte-identical output.

The finding is the classification itself; no result of it is a failure. If
some variants run like their base, the emulator differs from a real Mac for
those words, and whether it should ignore those bits is a question for the
design (`emu/KERNEL-DESIGN.md`), not changed in this block.

### Result, 2026-12-07 06:46 to 06:47 (G5, load 0.43, commit `8147562`)

Built from clean (`make clean`, `make build/rsvprobe`), run twice:
`emu/results/g5-rsv.txt` (SHA-1 `95340479…`, both runs byte-identical).

| | |
| --- | --- |
| R1 base words | pass: all 10 run, twice the same, `av_emu` takes each (`bad=0`) |
| R2 variants | pass: 78 classified, `g5_other=0`, `emu_takes=0` |
| R3 self-checks | pass: opcode 0 traps (`SIGILL`), `mfvscr` into v5 shows `v3,v5` |
| R4 repeat | pass: SHA-1 equal |

**Finding: the G5 ignores every reserved field of these ten forms.** All
78 variants run, none traps, and each gives exactly its base word's 32
vector registers and VSCR (for example `mfvscr` with vA and vB all ones,
`0x107FFE04`; `mtvscr` with vD and vA all ones, `0x13FF2644`; `dss` with
bits 7, 8, rA, rB and bit 31 all set, `0x7DBFFE6D`). `av_emu` refuses all
78, so for these words the emulator does not do what a real Mac does: the
kernel would send `SIGILL` where a G5 runs the word.

What this does not show: only the G5 (PowerPC 970) was measured, not a G4;
for `dst` and `dss` there is no register result, so "the same" means only
no trap and no register changed; what the Xenon does with these words is
not known (the census probes the words without reserved bits); what the
manual says about reserved fields in an instruction was not read in this
block. Compilers do not set these bits, so a program meets such a word only
by hand-written code.

Not changed: the emulator. Taking these words as their base form (masking
the reserved fields in `decode`, and `emutest`'s reserved list changing
from "refused" to "taken as the base") is about ten lines; it is the next
host step if wanted, and the design's question in the meantime.

## 2026-12-07: the emulator takes words with reserved fields as the G5 does

The lead, 06:56 by its message: "yes, make the emulator take these words as
the G5 does (the project's rule: where results must match a real Mac, the
G5 is the reference)"; the 78 words become a host test against the G5's
recorded results, word for word; the existing tests still pass; on this
branch only, nothing merged, nothing on the Xbox, the census build
untouched.

The change: `decode` in `emu/av_emu.c` no longer looks at the reserved
fields of `mfvscr`, `mtvscr`, `vupkhpx`, `vupklpx`, `dss` and the X-form
bits 7, 8 and 31 of `dst`, `dstst`, `dss`. The test: `rsvprobe -record`
writes the G5's 32 registers and VSCR after each of the 10 base words and
78 variants, with the inputs (`emu/results/g5-rsv-regs.txt`);
`emu/rsvcheck.c` runs `av_emu` (the kernel build's object) on those inputs
and compares every register and VSCR.

### Criteria (written 06:56, before the first run)

- **T1** The recording: two runs of `rsvprobe -record` on the G5
  byte-identical; 88 records, no `norec`.
- **T2** Before the change, `rsvcheck` fails: 10 taken and equal, 78
  refused (the test sees the old behaviour).
- **T3** After the change: `rsvcheck words=88 taken=88 equal=88 bad=0`;
  with `-plant 5` exactly one record differs (`bad=1`).
- **T4** `rsvprobe` (the census of the variants): as at 06:47 except
  `emu=takes` on all 78 (`emu_takes=78`).
- **T5** The existing tests: `tools/g5-emu.sh` (E1 to E8 and K1, K2; E8's
  reserved line changed to "taken as the base form"), `run1.txt` differs
  from the stored one only in the self-check lines; `tools/g5-trap.sh`
  (T0 to T4) passes.
- **T6** Nothing in `census/` changes.

### Results, 2026-12-07 06:56 to 06:59 (G5, load 0.04 to 1.5)

| | |
| --- | --- |
| T1 recording | pass: two runs byte-identical (SHA-1 `e24b066f…`), 88 records, no `norec`; stored as `emu/results/g5-rsv-regs.txt` |
| T2 before the change | pass: `rsvcheck words=88 taken=10 equal=10 bad=78` (the 78 refused), exit 1 (`emu/results/rsvcheck-before.txt`) |
| T3 after the change | pass: `rsvcheck words=88 taken=88 equal=88 bad=0`; with `-plant 5` one difference (`mfvscr` bit 15, v3 word 3), `bad=1`, exit 1 |
| T4 `rsvprobe` | pass: the 06:47 output with `emu=takes` on all 78, `emu_takes=78`, nothing else changed |
| T5 existing tests | pass: `g5-emu.sh` K1, K2, E3 to E8 ("criteria failed: none"), 50,331,648 cases, 0 mismatches; `run1.txt` differs from the stored one only in the self-check lines (`reserved n=11 taken as the base form`, `notmine n=1`); `g5-trap.sh` T1 to T4 pass, 35 of 35 forms, 4304 traps |
| T6 census | pass: no file in `census/` changed (`git diff`) |

The emulator object is smaller: 1315 instructions (gcc-4.2, was 1339) and
1231 (gcc-4.0, was 1251), still no vector or floating-point instruction.
The stored outputs in `emu/results/` are replaced by the new run
(`run1.txt` SHA-256 `86734c03…`).

**The census build does not contain the emulator.** `census/Makefile` and
`tools/g5-census.sh` on `altivec/census` name no file of `emu/`; the kext
probes words and records traps, it emulates nothing. Queue entry 16's
bundles need no rebuild for this change, and none was made.

Still not measured: a G4 (only the PowerPC 970 was), and the Xenon (the
census probes the words without reserved bits). For `dst` and `dss` the
G5's "same result" means only no trap and no register changed. Compilers
do not set these bits; a program meets such a word only in hand-written
code. What the manual says about reserved fields in an instruction was not
read.

## 2026-12-12: AltiVec words in the G5's own Leopard (the lead, 13:38; host lane, G5 only)

For queue 65, the first Leopard try (firmware `LEO1.ELF` hides AltiVec, as
the default does for Tiger). Task: count the AltiVec instruction words in the
programs and libraries a Leopard start passes up to the desktop, read in
place on the G5 (10.5.8, 9L31a, `/`); say what static evidence shows about a
capability check before them; predict which program would first run one
without asking; the same count on the G5's `Macintosh HD Tiger` (10.4.11,
8S165). Nothing copied off the G5; only counts, file names and symbol names
are kept.

**The tool:** `tools/vecscan.py` (Python 2.5 on the G5). The file list, the
decoding and the evidence are in its head comment.

### Pass criteria, written at 13:46 before the first counted run

- **S1** On a file with AltiVec words, the scanner's count for `__text`
  equals the number of lines of `otool -tv` on the G5 whose mnemonic is one
  of the 175 forms (exact; the scanner also reads the other instruction
  sections, which `otool -tv` does not).
- **S2** A planted file (assembled on the G5 from a source of known words:
  each of the 35 set forms once, 10 other forms, 2 VRSAVE moves, one
  capability read with its test) gives exactly those numbers.
- **S3** Every program of the start list is found on `/`, or named as
  missing.

### The runs and the criteria

The runs were on the G5, by its clock. The load was 1.1 to 2.0 (the `gpu`
thread was building), and the scans ran at `nice 10`.

- A first pass, from 13:46 to 13:50.
- After two additions to the scanner, the counted runs:
  - Leopard: from 13:50:56, 170 s.
  - Tiger: right after, 54 s, done at 13:54:47.
- The two additions were `/bin/launchctl` on the start list and the
  "moves" count.

All three criteria pass:

- **S1 pass.** For `libSystem.B.dylib`, `otool -tv` gives 290 (ppc) and
  406 (ppc64), and the scanner gives 290 and 406. For `launchd`, both give
  10.
- **S2 pass.** The planted object gives 45 AltiVec words, 35 of the set,
  22 trapping, 6 stream, 2 VRSAVE, 1 capability read with its test, and
  4 moves: exactly what was built.
- **S3 pass.** Every start-list program is found, except
  `/usr/libexec/UserEventAgent`, which is not at that path on either
  system. Tiger also lacks `/usr/sbin/pboard`.

The results are in `results/leopard-vecscan-2026-12-12/`; its `README.md`
lists the files. The full per-function lists stay on the G5 in
`~/osx360-build/altivec/vecscan/`.

**The file list.** It covers 209 entries on Leopard (206 Mach-O files with
a ppc slice) and 124 on Tiger. It is made of:

- `dyld`, `launchd` and `launchctl`;
- `loginwindow`, `WindowServer`, `Finder`, `Dock`, `SystemUIServer`,
  `ATSServer`, `coreservicesd` and `pboard`;
- the programs of every job in `System/Library/LaunchDaemons` and
  `LaunchAgents` that starts at load (`RunAtLoad`, `KeepAlive`, or Tiger's
  `OnDemand` false);
- every library these load, closed over the libraries.

Not on the list:

- plug-ins loaded by `dlopen` (graphics drivers, bundles);
- Tiger's `StartupItems`.

**The disk for the try.** All 209 entries were compared by MD5 with
`/Volumes/xBox Leopard` on the G5. 207 are byte-identical. The 2 absent
are `UserEventAgent` (absent on `/` too) and `distcclaunchdconfig`, Xcode's
distcc job on the G5. So these counts are also the counts of that disk.

### 1. The count (ppc slices)

| | Leopard 10.5.8 | Tiger 10.4.11 |
|---|---|---|
| Files with a ppc slice | 206 | 124 |
| Instruction words | 23,263,049 | 14,351,139 |
| AltiVec words | **240,315** in 119 files | **143,443** in 61 files |
| Of the emulator's set (32 instruction pages, 35 mnemonic forms) | 6,250 | 3,597 |
| Of the 22 forms that trap on the Xenon (census G08) | 5,262 | 2,592 |
| CPU subtype of the ppc slices (fat headers, read) | 7400 (G4) for all but 24 files; those are subtype ALL: CoreGraphics, vImage, vecLib, libGLImage, libJPEG, libauto, libgcc_s and others; VideoToolbox is 7450 | ALL for all 124 |

**The start path** (ppc). Each cell gives the AltiVec words / the words
that are only moves / the words of the 35 forms / the words of the 22
forms.

| File | Leopard | Tiger | What the static evidence says (Leopard) |
|---|---|---|---|
| `dyld` | 24 / 24 / 0 / 0 | 3 | **Checked (read).** All 24 are in `__setjmp` and `__longjmp`, and each reads the AltiVec byte of the commpage (0xFFFF8024) in the same function. |
| `/sbin/launchd` | 10 / 10 / 0 / 0 | 0 | **No check; reached only on side paths (inferred).** The binary is stripped. The 10 words sit in one function that calls `wait4`, `strsignal` and `mach_absolute_time` (the stub names were read). The binary carries launchd-258.25's source paths. In that source (read on the web), `job_reap` holds two `memset(&ru, 0, sizeof(ru))`: one for an anonymous job, one after a failed `wait4`. So launchd runs these words when it reaps an anonymous job or `wait4` fails, not at a normal job's exit. |
| `/bin/launchctl` | 2 / 2 / 0 / 0 | 0 | **No check; where they sit is unknown.** The binary is stripped. Through `launch_msg` it also reaches libSystem's `launchd_msg_send` (next row). |
| `libSystem.B.dylib` | 290 / 290 / 0 / 0 | 108 | **No check in 26 ordinary functions.** In those functions every AltiVec word is a move, and none reads a capability. Among them are `launchd_msg_send`, `glob`, `regcomp`, `initgroups`, `__vfprintf`, `__find_arguments`, `asl_file_save`, `inet_ntop6` and `DNSServiceProcessResult`. The other 8 functions are `__setjmp`/`__longjmp` (checked, read) and the register save helpers. Tiger's 108 words are only in `__setjmp`/`__longjmp` (checked), `_getvec` and the save helpers. |
| `syslogd`, `securityd`, `configd`, `DirectoryService` | 3, 2, 6, 135 (all moves) | 0 or absent | No check found. `syslogd` and `securityd` are stripped; `configd` (2 functions) and DirectoryService (27) hold the words in ordinary functions with moves only. |
| CoreFoundation, Foundation, Security, IOKit, SystemConfiguration, CarbonCore, HIToolbox, AppKit | 23, 48, 181, 15, 13, 4, 117, 388 (all moves; 4, 17, 37, 2, 4, 2, 31 and 112 functions) | 0 or 24 (the save helpers) | No check in those functions. |
| `loginwindow`, `WindowServer` | 0, 0 | 72, 0 | (none) |
| CoreGraphics | 8,059 / 2,455 / 700 / 562 | 6,090 | Of its functions, 43 are marked vector variants, 27 hold only moves and 20 are plain. Functions with AltiVec words in both systems hold 1,755 words; 6,304 are in functions without AltiVec words in Tiger. The file imports `_sysctl` and `_sysctlbyname`. |
| QuartzCore | 12,852 / 4,621 / 260 / 260 | 10,321 | 21 marked, 105 plain and 11 moves-only functions; 10,638 words are in functions that also hold AltiVec words in Tiger. |
| `Finder`, `Dock`, `SystemUIServer` | 86, 89, 104 (all moves) | 24, 0, 72 | Stripped, so where the words sit is unknown. |

### 2. Is a check of the capabilities before the words? (whole list)

Every function with AltiVec words falls into one of these classes (per file
in `summary-leopard.md`):

- **Checked (read):** a read of the commpage capability word or of its
  AltiVec byte in the same function. On the whole Leopard list this is only
  `__setjmp`/`__longjmp`, in `dyld` and in libSystem. The
  `hw.optional.altivec` string appears in AppleVNCServer, QuartzComposer,
  CarbonCore and libJPEG. QuickTime and AudioToolbox build Gestalt's
  `'ppcf'` selector. vImage and libvDSP import `__cpu_capabilities`.
- **Vector variant (inferred from the name):** the name marks it as one, so
  it is chosen at run time. Example: `vecCGSTentBlur8h`.
- **Save helper (inferred):** `saveVEC`/`restVEC`/`save_world`. These are
  called by vector functions.
- **Moves only (read: only `lvx`/`stvx`/`vxor` clear/`vmr`, and no
  capability read; inferred: the compiler's copy or clear of a structure in
  an ordinary function).** These run whenever that path of the function
  runs, without asking:
  - Leopard: 94 files, 1,108 functions, 6,197 words.
  - Tiger: 6 files, 41 functions, 557 words, almost all in vecLib/vDSP.
  - All of Leopard's AltiVec words are moves in 100 of its 119 files; that
    is 5,558 words. In Tiger, 45 files are like that, mostly the save
    helpers.
  - In `launchd_msg_send` (read) the `vxor` is the 14th instruction, and no
    conditional branch comes before it or before the `stvx` that follows:
    it runs at every call. The source does `memset(&mh, 0, sizeof(mh))` at
    the top. In `regcomp`, an `stvx v31` is the 6th instruction (the
    prologue).
- **Same function in Tiger (inferred):** 122,424 of Leopard's words sit in
  functions of the same name that hold AltiVec words in Tiger's same file.
  Tiger runs on the Xbox with AltiVec hidden, so these are behind a check,
  or off the paths Tiger takes there. Of the rest, 58,686 words are in
  functions new in Leopard or stripped, and 59,205 are in files Tiger's
  list does not have.
- **Unknown:** stripped executables, and big libraries with plain names and
  no check in the file. In Tiger such libraries (libvMisc, libBLAS,
  QuartzCore) run all the same, so "no check in the file" does not mean
  "no check".

VRSAVE moves are not counted as AltiVec: B0 (2026-12-07) measured that
`mfspr`/`mtspr` VRSAVE run in user mode on the Xbox with AltiVec hidden,
without a signal. A vector word with AltiVec hidden ends in SIGILL. That
was measured under Tiger (A0d, A6, `avoff`). For Leopard's kernel it is
inferred, from Tiger's `lowmem_vectors.s`/`trap.c`.

### 3. The prediction for the try (AltiVec hidden)

1. The kernel starts `launchd`.
   - **dyld:** its words are checked (read).
   - **libSystem:** none of its functions with words is an initializer
     (inferred from the names).
   - **launchd's own words:** they are on side paths (inferred, above).
2. launchd starts `/bin/launchctl bootstrap -S System`. This is read in
   launchd-258.25's `jobmgr_init_session`, and the string `/bin/launchctl`
   is in the binary. That the boot passes the session name "System" was
   not read verbatim. launchctl is the job that loads the LaunchDaemons
   (inferred from the source's design).
3. **The prediction: `/bin/launchctl` is the first program to run an
   AltiVec word without asking.** It does so at its first `launch_msg()`
   at the latest: `launch_msg` calls libSystem's `launchd_msg_send` (read,
   from the binary's stub, named with `tools/stubnames.py`), whose `vxor`
   runs at every call. The result is
   SIGILL. It may come earlier, in launchctl's own 2 words or in `glob`;
   it is the same program either way.
4. Then no LaunchDaemon is loaded: no `notifyd`, `syslogd`, `configd`,
   `DirectoryService`, `loginwindow` or `WindowServer` (inferred). On the
   screen, nothing should follow the kernel's start.
   - launchd should live on: a crashed launchctl is not an anonymous job
     (inferred).
   - If launchd ever answers a client, its own `launchd_msg_send` runs the
     same `vxor`, and launchd is PID 1 (inferred: a panic).
   - A job with a `UserName` would die in the forked child at
     `initgroups` (inferred).
5. Even past launchctl, nearly every next program has such words in
   ordinary functions: `syslogd`, `securityd`, `configd`,
   `DirectoryService`, CoreFoundation, Foundation, Security, AppKit,
   HIToolbox, Finder, Dock and SystemUIServer. The reason is that Leopard's
   ppc slices are built for the G4 and Tiger's for any PowerPC (read).
   **So with AltiVec hidden, Leopard is not expected to reach the
   desktop.** The evidence says the try needs AltiVec visible, as on
   `avcold`, with the 22 forms that trap taken by an emulator.
6. Not checked here: which CPU subtype Leopard's kernel reports on the
   Xbox. Tiger reports 970 there (`hw.cpusubtype` 100,
   `coordination/notes/altivec.md`). Leopard's ppc slices are 7400, so a
   kernel that reports a subtype below the G4 would probably refuse them
   (inferred from how xnu grades slices; not read in this block).

**For AV-7 (AltiVec on): the files with the most words of the 35 forms**
(of the 22 in brackets):

| File | Words of the 35 | Of the 22 |
|---|---|---|
| VideoToolbox | 2,094 | 2,049 |
| vImage | 1,727 | 1,690 |
| CoreGraphics | 700 | 562 |
| libvMisc | 487 | 151 |
| libGLImage | 262 (225 stream) | 0 |
| QuartzCore | 260 | 260 |
| libJPEG | 191 | 189 |
| QuickTime | 124 | 124 |
| libvDSP | 109 | 34 |
| libBLAS | 90 | 0 |
| AppleVNCServer | 84 | 84 |
| ColorSync | 50 | 48 |
| ATS | 44 | 43 |

On the path to the desktop, the functions with the most of the 22 are
CoreGraphics' `_layer_blit_stack` (213 of the 22, 276 of the 35) and
`_CGSColorMaskCopyARGB8888` (68). In Tiger the same function names hold
words too.

### 4. Tiger, as the comparison

The Tiger figures are in the tables above. Tiger's ordinary functions on
the start path have no vector words. Its words are in:

- the vector libraries;
- `__setjmp`/`__longjmp` (checked);
- the save helpers;
- a few stripped executables: `loginwindow` 72, `SystemUIServer` 72 and
  `Finder` 24. These run daily on the Xbox with AltiVec hidden, so they are
  not on its paths, or are checked.

Leopard's new words in ordinary functions are what Tiger does not have.

**Pages read on the web** (public source, nothing saved; through a fetch
agent), all in the launchd-258.25 tag of
`github.com/apple-oss-distributions/launchd`:

- `launchd/src/launchd_core_logic.c`, the blob view and the raw file;
- `launchd/src/launchd.c`, the blob view and the raw file;
- `launchd/src/liblaunch.c`.

**A slip:** at about 13:47 one `otool` listing went to `/tmp/.x` on the G5
for a moment, and was removed in the next command. Since then, everything
is in `~/osx360-build/altivec/vecscan/`.

## 2026-12-12: the 22 forms in the kernel and the kexts; the first of the 22 in a start; d11 under Leopard (the lead, after 14:12; host lane, G5 only)

The lead passed on what `firmware` found: Leopard sees the Xenon as a 970
(subtype 100), so 7400 slices start; and `avcold` started Tiger on 12-07
with XenonPlatform d11 emulating the 22 forms. Two files with AltiVec
visible are being built for a possible second step (the owner decides):
`LEO2.ELF`, the default's drivers without an emulator, and `LEO3.ELF`, with
`XAVC.MKE` (d11's emulator). The three questions:

1. The 22 trapping forms in kernel code: Leopard's `mach_kernel` and the
   kexts of a USB start. Tiger's as the comparison.
2. With AltiVec visible: the first file of a start to run one of the 22
   without an emulator, and the words outside the emulator's forms with it.
3. Does d11 take a trap in supervisor mode?

The rules are as before: read in place, counts and names only, nothing on
the Xbox.

**A fault found before the counted run (14:17).** The first kernel pass read
only sections flagged as instructions. In both kernels' and all kexts'
`__text`, the flags are 0. So the kexts (43 of 43 bundles' binaries) and
Tiger's kernel showed 0 words. The 12-12 counts of the start list are not
affected: none of its 330 rows has 0 words. `vecscan.py` now also reads every
section named `__text`.

### Pass criteria for the rerun, written at 14:17

- **K1** For both kernels and for `IOUSBFamily`, the scanner's AltiVec
  words in `__text` equal `otool -tv`'s lines with one of the 175 forms.
- **K2** No ppc row of a kernel or kext binary has 0 words.
- **K3** The start-list rerun (with the per-mnemonic counts added) gives
  the same totals as the 13:50 run, per file and slice.

### Runs and results

The runs were on the G5, by its clock:

- kernels and kexts: 14:17:33 (12 s and 10 s);
- the start lists again: until 14:22:00 (170 s and 70 s);
- load about 2, `nice 10`.

One mishap on the G5: `pkill` does not exist on Leopard. The old run of
14:14:29 therefore went on while I cleared its folders. It finished at about
14:17:40 and wrote `list.tsv`, `missing.txt` and `done2.flag` into the new
folders. The new run overwrote the two lists, and I removed the flag before
waiting on it.

- **K1 pass.** `otool -tv` gives 1,005 (Leopard's kernel), 1,005 (Tiger's
  kernel) and 0 (`IOUSBFamily`), equal to the scanner.
- **K2 pass.** No ppc row of a kernel or kext has 0 words (0 of 60, 0 of
  59).
- **K3 pass** for every ppc row and for every Leopard row. 10 ppc64 rows of
  Tiger's Accelerate, which had 0 words at 13:50 (the same flag-less
  `__text`), are now counted. The tables of 13:50 used only ppc rows, so
  they stand. The results folder holds the rerun.

### 1. The 22 in code that runs in the kernel

| | Leopard 10.5.8 (xnu-1228.15.4) | Tiger 10.4.11 (xnu-792.24.17) |
|---|---|---|
| `mach_kernel`: AltiVec words (moves) | 1,005 (726) | 1,005 (726) |
| of the 35 | 10: `dss` 6, `mtvscr` 2, `mfvscr` 1, `vpkpx` 1 | the same |
| **of the 22** | **0** | **0** |
| Kext binaries of the list | 43, **0 AltiVec words** | 42, **0 AltiVec words** |
| User plug-ins in those bundles | `SCSITaskLib` 16 (moves, none of the 22) | `IOUSBLib`, `SCSITaskLib`, `IOHIDLib` 24 each (moves) |

The kexts read: IOPCIFamily; IOUSBFamily with all its plug-ins (EHCI, OHCI,
UHCI, Hub, ...); IOUSBMassStorageClass; IOSCSIArchitectureModelFamily with
its plug-ins; IOStorageFamily; IOHIDFamily; IOGraphicsFamily;
IONetworkingFamily with its plug-ins; IOAudioFamily.

The kernel's AltiVec words, by function:

| Function | Words |
|---|---|
| `_AltivecAssist` | 382 |
| `_fctx_test` | 191 |
| `_spinlock_relinquish` | 90 |
| `_bcopy_g4` | 85 |
| `_bcopy_g3` | 56 |
| `_pmap_copy_page` | 48 |
| `_vec_switch` | 40 |
| `__start` | 36 |
| `_stVectors` | 35 |
| `_memset_g4` | 20 |
| `_memset_g3` | 12 |
| `_toss_live_vec` | 4 |
| six more | 1 each |

- The 90 after `_spinlock_relinquish` are probably commpage routines
  without their own symbol (inferred).
- `bcopy_g4` and `memset_g4` are commpage routines: they run in user mode
  when the commpage picks them (inferred from the names; `firmware`: the
  same 11 routines as Tiger).
- The four forms of the 35 in the kernel work in supervisor mode on the
  Xenon (census, 12-07).
- **So Apple's kernel and these kexts run none of the 22 (read: count 0).**
  Our own kexts (`XRSN.MKE`, `XAVC.MKE`) were not scanned; they are not on
  the G5's volumes.

### 2. With AltiVec visible

**`LEO2.ELF`, no emulator.** The `closure-leopard.tsv` table gives, per
program, the words of the 22 in it and in every library it loads.

1. **Kernel, commpage, `dyld`, `launchd`, `launchctl`, libSystem: 0 of the
   22** (read). The compiler's copies and clears that stop `LEO1` work with
   AltiVec visible: 150 of the 175 forms ran equal to the G5 on the Xenon
   (census).
2. **All LaunchDaemon programs but four load no library with the 22**
   (read). That includes `configd`, `syslogd`, `securityd`,
   `DirectoryService`, `mDNSResponder`, `kextd`, `diskarbitrationd`, `mds`,
   `coreservicesd` and `ATSServer`.
   - The four are `socketfilterfw` (`com.apple.alf.agent`), `blued`,
     `ifcstart` and `RFBRegisterMDNS`. They load 2,717 to 2,999 words of
     the 22, all in libraries: vImage 1,690, CoreGraphics 562, libJPEG 189,
     libvMisc 151, ColorSync 48, ATS 43, libvDSP 34, and in two of them
     QuartzCore 260.
   - Whether they run any of them is not known. None of them is a drawing
     program (inferred from what they are).
3. **The first expected to run one of the 22 is `WindowServer`, at its
   first composite** (inferred). Its own binary has none, but it loads
   2,717 words of the 22. CoreGraphics' compositing routines hold them:
   - `_layer_blit_stack`: 213 of the 22;
   - `_CGSColorMaskCopyARGB8888`: 68.
   - In Tiger these two functions hold none of the 22 (read), so they are
     new in Leopard.
   - Then `loginwindow`, which loads 2,999. If the desktop picture is a
     JPEG, as Leopard's default `Aurora.jpg` is (inferred: which picture
     the disk shows was not read), libJPEG's `__cg_vec_jpeg_idct_islow`
     holds 60 of the 22, as in Tiger.
   - Without an emulator that is SIGILL in `WindowServer`. So `LEO2`
     should pass the boot daemons and stop at the window server (inferred).
     How loginwindow handles a crashing WindowServer was not read.
   - By mnemonic, the 22 in the start's ppc code: `vmhraddshs` 1,629 (999
     of them in VideoToolbox, 180 in CoreGraphics), `vmsumshm` 1,182,
     `vmulouh` 360, `vmladduhm` 264, `vmulosh` 256, `vsum4ubs` 232,
     `vmhaddshs` 213, and the rest under 180 each (`mnemonics-leopard.tsv`).

**`LEO3.ELF`, with `XAVC.MKE` (d11).**

- **No word of a start traps outside the emulator's forms.**
  - Every primary-opcode-4 word in the instruction sections is one of the
    175 forms: 0 others, in both systems (read).
  - Of the 175, only the 22 trap on the Xenon (census), and AV-4's
    emulator takes all 22 (E8).
  - d11 takes only primary 4 (`xav_decide`). The stream forms (primary 31)
    do not trap (census).
  - The three forms that differ from the G5 without a trap: `vsl` 140,
    `vsr` 162 and `vlogefp` 26 words in the start. Most are in libvMisc;
    `vlogefp` is also in vImage 10, VideoToolbox 8, QuartzCore 6 and
    libGLProgrammability 2. The kernel has 1 `vlogefp`. They differ only
    where the manual allows (12-07 verdict).
- **But d11 as built does not fit Leopard's kernel** (read in both kernels'
  code on the G5). d11 takes the thread's `per_proc` at thread + 0x200
  and `curctx` at + 0x1B0 (`xenon_av_hook.c`:77-78, Tiger's values from
  `KERNEL-DESIGN.md`). In Leopard's kernel the same instructions use
  **+ 0x240 and + 0x1F0**:
  - `vec_save` at 0xb2648 and `toss_live_vec` at 0xb2bac:
    `mfspr sprg1; lwz r,0x240(r)`;
  - `find_user_vec` at 0xae110 and `find_user_vec_curr` at 0xafdbc:
    `lwz r,0x1f0(r29)`.
  - Tiger's kernel, in the same functions: 0x200 and 0x1b0.
- **The rest of d11's layout is the same in both:**
  - per_proc `VMX_owner` + 0x34, `facility_context` `VMXcpu` + 0x18 and
    `VMXsave` + 0x10 (the same instructions in both kernels, read);
  - the savearea fields, per_proc `cpu_number` and `spcFlags`,
    `pfAltivec`, `runningVM`, `T_PROGRAM`, and the hook's call at the top
    of `trap()` before interrupts are enabled (read in the source of both
    tags, through a fetch agent);
  - `Emulate64` stores the word and the pass flag into `save_misc2` and
    `save_misc3` in both kernels (the same `stw` to 0x58 and 0x5c, read).
- **What happens under Leopard** (inferred): at every program trap, and the
  22 are program traps, d11 reads its `per_proc` pointer from the wrong
  field.
  - Its counters stay in its own array (indexed by `cpu_number & mask`,
    read).
  - But `cpu_number`, `spcFlags` and `VMX_owner` are read through an
    unknown pointer. A bad one faults in the trap handler with interrupts
    off: a panic.
  - A readable one gives a wrong owner check, a refusal and SIGILL, as in
    `LEO2`.
  - So `LEO3` as built is not "the emulator on Leopard". It needs d11 with
    the two Leopard offsets: platform's files (note in
    `coordination/notes/platform.md`).

### 3. Does d11 take a trap in supervisor mode?

**Yes (read).** In `xenon_av_hook.c` on `platform/av6-cold` `9084ffc`
(XenonPlatform 0.0.5d11), `xav_decide` emulates a trap with MSR[PR] = 0
when all of these hold:

- MSR[VEC] was on;
- translation was on (IR and DR);
- the word read at SRR0 equals the saved word.

It counts it as `emulated_kernel`. The cold case (VEC off) is user mode
only.

`av5-host`, in `main` since `9cdabb8`, is the user-mode harness on the G5;
the kernel hook is only on `platform/av6-cold`, not in `main`. Apple's
kernel and the kexts above hold none of the 22, so in a start the
supervisor path is not needed for Apple's code (inferred).

## 2026-12-14: R3 proposal, AltiVec in Tiger's default (the lead, 15:41; host only, written)

The proposal is `altivec/R3-DEFAULT-PROPOSAL.md` on the branch `altivec/r3-proposal` (`f6cd3d4`, made from `main`
`85f9a83`). Nothing was built, and nothing ran on the Xbox.

Read for it:

- `platform`'s log (`platform/sc1-sensors`): `avemu`, `avtold`, `avcold` and d26;
- the hook's source at `168611a`;
- the lead's Leopard collection of 12-13;
- my 12-12 tables.

Read in place on the G5 today (load 0.65; counts only, in `~/osx360-build/altivec/vecscan/gltiger2/`): Tiger's OpenGL
bundles and libraries hold **0 words of the 22**: GLEngine 108 AltiVec words, GLRendererFloat 32, libGLImage 4,033
(295 of the 35), libGLU 24, libGLProgrammability 24.

## 2026-12-14: the cold path on more than one processor, step 1: the states (the lead, 16:00; host only, reading, 16:00 to 16:07 by `date`)

**Pages read** (public source, nothing saved). The tag is xnu-792.24.17, Tiger 10.4.11 ppc:

- `osfmk/ppc/cswtch.s`, `hw_exception.s`, `pcb.c` and `cpu.c`, with line numbers by `curl | grep` and `sed`;
- `osfmk/ppc/status.c`, `osfmk/kern/thread_act.c` and `bsd/dev/ppc/unix_signal.c`, through a fetch helper (no line numbers).

All are under `https://raw.githubusercontent.com/apple-oss-distributions/xnu/xnu-792.24.17/`.

### What Tiger does with a thread's vector context [r]

1. **At a thread switch** (`machine_switch_context`, `pcb.c`:142-152; `machine_stack_handoff`, :606-616):
   - If `real_ncpus > 1` and this processor's `VMX_owner` belongs to the leaving thread, Tiger calls `vec_save` on it.
   - `vec_save` (`cswtch.s`:1089ff) saves only a context that is live on *this* processor (owner and `VMXcpu` both checked, then checked again under `VMXsync`).
   - With VRSAVE ≠ 0 it pushes an area at the context's level and **keeps `VMX_owner`**. With VRSAVE = 0 it clears the owner and saves nothing.
   - `real_ncpus` counts registered per_procs (`cpu.c`:271-276), not running ones. Whether XenonPE registers all six is not read.
2. **`vec_switch`** (`cswtch.s`:1278-1610):
   - It saves the old owner here under the old context's `VMXsync` (:1318-1475).
   - It takes the new context's `VMXsync` (:1477-1503): value 1, a spin bounded by `LockTimeOut` that ends in a panic, `isync` after.
   - It claims `VMXcpu` (:1513).
   - It clears the `VMX_owner` of the processor named by the old `VMXcpu`, found through `PerProcTable` (:1527-1546). The clear is compare-and-clear with `lwarx`/`stwcx.`.
   - It sets `VMXlevel` and this processor's owner (:1552).
   - It loads the top area if that area is at the current level; otherwise it initialises every register to `0x7FFFDEAD` (:1558-1608).
   - It unlocks with `eieio`, then a store of 0 (:1578-1580).
   - **It never reads another processor's unit.** A context that was live elsewhere is taken as saved, by point 1.
3. **`chkfac`** (`hw_exception.s`:1249-1372):
   - On leaving the active level, it claims `VMXcpu` and clears the old processor's owner **without `VMXsync`** (:1261-1282), and drops that level's copy.
   - VEC goes on only if three things hold: this processor's owner is the context, `VMXlevel` is the level being entered, and `VMXcpu` is this processor (:1333-1340).
   - A copy at that level is then popped and released (:1343-1351): **the live unit is trusted over the copy.**
4. **Every other writer of a context's chain** runs on the current thread or on a stopped one:
   - `machine_thread_get_state`/`set_state` (`status.c`): `thread_act.c` holds and stops a thread that is not the current one first.
   - `sendsig` and `sigreturn` run on the current thread.
   - Or on a thread being torn down: `machine_thread_destroy`; `act_machine_sv_free`, which takes `VMXsync`.

   So another processor touches a context's chain only as its `VMX_owner` with `VMXcpu` equal to itself, under `VMXsync`, after checking `VMXcpu` again.

### The states when one of the 22 traps with VEC off

The trap is in user mode on processor Q. L is the trap savearea's `SAVprev`, and P is the context's `VMXcpu`. Hook lines are `XenonPlatform/src/PE/AltiVec/xenon_av_hook.c` at `168611a`.

| State | How it arises [r] | The hook today | What it must do |
|---|---|---|---|
| **A.** P = Q; Q's owner ≠ ctx; top area at L | Another thread took Q's unit after ctx was saved (`vec_switch` :1434ff) | Emulates on the area (:558, :566, :482-509) **without `VMXsync`** | The same, under `VMXsync` |
| **B.** P = Q; Q's owner = ctx | Only with `VMXlevel` ≠ L; otherwise `chkfac` (:1333-1340) would have turned VEC on | Refused `LiveHere` (:62): SIGILL | Refuse as today. Measured 0 in 194 M emulated words on one processor |
| **C.** P ≠ Q; P's owner ≠ ctx; top at L | The thread migrated, and P saved it when another thread took P's unit | Refused `OtherCPU` (:64): **SIGILL** | Under `VMXsync`: emulate on the area, claim `VMXcpu` = Q |
| **D.** P ≠ Q; P's owner = ctx; top at L | The thread migrated after the switch-out save (`pcb.c`:142-152; `vec_save` keeps the owner). The likely common case with three processors | Refused `OtherCPU` (:64): **SIGILL** | Under `VMXsync`: emulate on the area, claim `VMXcpu` = Q, compare-and-clear P's owner, as `vec_switch` :1513-1546 does (reason below) |
| **E.** P ≠ Q; P's owner = ctx; no area at L | Live on P and never saved. Not reachable while `real_ncpus > 1` (`pcb.c`:142) | Refused (`OtherCPU`, :64) | Refuse: P's unit cannot be read from Q |
| **F.** No area, or the top at another level | VRSAVE was 0 at the save (`vec_save` clears the owner), or first use | Refused `NoSave` or `Level` (:66, :68) | Refuse as today (measured 0). `vec_switch` would initialise the registers, which needs `save_get` |
| **G.** ctx = 0 | Not reachable (`pcb.c`:236) | Refused `NoContext` (:60) | As today |

**Why D needs the claim.** Without it, the thread could later run on P with P's owner, level and `VMXcpu` all still matching. Then `vmxchkena` on P would pop the updated area and turn VEC on over P's stale registers (`hw_exception.s`:1333-1351). The emulated result would be lost without a trap.

**The hypotheses:**

- **H1: confirmed by the source.**
  - C and D arise after any migration in which the first vector word on the new processor is one of the 22.
  - `VMXcpu` changes only by a claim (`vec_switch` :1513, `chkfac` :1263). A claim needs a native vector word or a level exit.
  - Both states are refused at :64 today, which gives a SIGILL. The rate is unknown.
- **H2:**
  - **For today's hook** (it writes only in state A): **open, narrow.** Another processor can be inside a `VMXsync` section on ctx only if it passed its `VMXcpu` check before `chkfac`'s lock-free claim on Q (`hw_exception.s`:1263). I found no path where it would then write ctx's area at L, and none that rules it out.
  - **For any fix of C and D:** **confirmed as a hazard** unless the fix takes `VMXsync` and claims `VMXcpu`. P's `vec_switch` for the old owner pushes or pops ctx's chain under `VMXsync` (`cswtch.s`:1388-1475). And there is the loss described under D.

**The lock from the trap path is safe in Tiger's own terms.**

- `vec_switch` takes the same lock with interrupts off, in an exception handler (:1477-1503).
- Holders do short work, with no wait on another processor.
- A trap from user mode means this processor holds no kernel lock.
- On a timeout the hook should refuse, with a reason of its own, instead of panicking.

So the alternative (refuse, and let Tiger make the context live first) is not needed. It would also need a stub: on the Xenon the 22 trap as illegal even with VEC off (G13).

## 2026-12-14: the cold path on more than one processor, steps 2 and 3: the fix and its host tests (the lead, 16:00; host only, 16:07 to 16:34 by `date`)

Branch `altivec/mp-cold-fix`, cut from platform's `168611a`; commit `26186eb`, pushed. It touches only the hook's
files: `xenon_av_hook.c`, `xenon_av_hook.h`, the AltiVec install and publish in `XenonPE_Patcher.cpp`, and
`test/xav_test.c`. The key stays off by default, and `KEXT_VERSION` stays 0.0.5d28 for platform to name.
**Nothing is composed or staged.** Platform reviews it.

### What the hook does now, by state (the table of step 1)

| State | 0.0.5d28 | `altivec/mp-cold-fix` |
|---|---|---|
| A. P = Q | emulated, no lock | emulated under `VMXsync` |
| B. live here | refused `LiveHere` | the same (read under the lock) |
| C. P ≠ Q, P's owner another | refused `OtherCPU`: SIGILL | emulated under the lock; `VMXcpu` = Q (claim, `eieio`) |
| D. P ≠ Q, P's owner = ctx | refused `OtherCPU`: SIGILL | as C, and P's `VMX_owner` compare-and-cleared |
| E. live on P, never saved | refused | not reachable with `real_ncpus` > 1; it would land in F (no area at L) and be refused |
| F. no area or another level | refused `NoSave`/`Level` | the same, read under the lock |
| G. ctx 0 | refused `NoContext` | the same, before the lock |
| (new) lock taken for 1 ms | — | refused `LockBusy`, nothing stored, the holder's lock left alone |
| (new) `VMXcpu` ≥ 8 elsewhere | — | refused `BadCPU` |

How it works:

- **The lock.** The hook takes it as `vec_switch` does (`cswtch.s`:1318-1374): sniff, then `lwarx`; store 1 if the
  word is 0, then `isync`. When the lock is held, it gives up the reservation by storing back the value read, where
  `vec_switch` stores to `lgKillResv`.
- **The release** is `sync` plus a store of 0. `vec_switch` uses `eieio`; `sync` is stronger.
- **The claim and the clear** follow `vec_switch` :1508-1546. The clear is `toss_live_vec`'s loop: store 0 if the
  word equals ctx, else store back what was read, and retry until the `stwcx.` holds.
- **The words checked.** Before the key is honoured, the installer reads Tiger's own words:
  - `vec_switch`'s first words must hold `addi r15,r22,0x1C` exactly once (`VMXsync` at 0x1C);
  - `toss_live_vec` must hold its seven-word lookup exactly once;
  - the lookup's `lis`/`ori` must equal `_PerProcTable`.

  `_toss_live_vec` and `_PerProcTable` are resolved at run time. If anything differs, the cold key is cleared and
  a log line says so.
- **Read in place with `otool` on the G5, nothing stored** [m]: the same seven words in both kernels:
  `81630018 3D800036 1D6B0010 618C5000 39400034 7D6C5A14 816B000C`. Leopard's differ only in `3D800042` and
  `618CB000`. `addi r15,r22,0x1C` is `39F6001C` at word 12 of `vec_switch` in both.
- **The wait.** It is bounded by `XAV_SYNC_TICKS` = 50,000 timebase ticks, 1 ms at the Xenon's 50 MHz [inferred].
  A holder keeps the lock for a few hundred instructions with interrupts off [r]. `LockBusy` should therefore stay
  at 0 on the Xbox. The host test's `LockBusy` counts come from its simulated timebase (7 ticks per call), not from
  the kernel.

### Results [m]

| Check | Result |
|---|---|
| G5 builds (GCC 4.2.1, `ld_classic`, the SDK link the other threads use) | fix: two clean builds, both MD5 `a11ad6796acbe4dc8ab7ddc75469b788`; `168611a`: both `892d8e5334f79905ec68e10a0c31dd0f`. 0 warnings |
| Imports | `nm -u` identical to `168611a`'s, 500 symbols |
| 64-bit division, floating point | 0 `divd`/`divdu`; 0 FP instructions |
| The built code (our own binary) | `xav_cold_lock`: `lwarx`/`cmpwi`/`stwcx.`/`isync`, kill path `stwcx.` of the read value. `xav_cold_take`: `sync` then `stw 0` on a refusal; `stw` `VMXcpu` then `eieio`; the clear loop. `xenon_av_hook`: `sync` then `stw 0` after the write |
| Host test, this PC (x86-64; test 9 with C11 atomics) | XAV TEST PASS, 3 of 3. Test 9 with 3,000,000 passes: 2,242,258 claims seen whole, none in part |
| Host test, the G5 (ppc, test 9 with the hook's own `lwarx`/`stwcx.` on two processors) | XAV TEST PASS, 3 of 3 (0.41 s real, 0.78 s user each). 3,000,000 passes: 581,871 claims seen whole, none in part, 582,092 lock waits |
| The same test against a lock without the reservation (`lwz`/`stw`), the G5 | FAIL 3 of 3: 774,125, 831,561 and 849,401 passes saw part of the hook's work |
| Eight broken copies of the hook (scratch, not committed) | all FAIL: no claim (24, incl. the round trip: back on 0 VEC on over the stale unit), claim without clear (19, incl. "1 processor names a freed context" after `toss_live_vec`), no lock (160), the 0.0.5d28 refusal (59), release before the write (123), the top read before the lock (8), the lock let go on a timeout (7), a clear without the compare (3) |
| `xav_find_sync` on the kernels' own words (`otool -t` piped into the test, nothing stored) | Tiger (MD5 `def99c6e…`, the Xbox's): found, 0x365000. Leopard 10.5.8 (MD5 `ba94e897…`): found, 0x42B000. Another symbol: refused, both |

New published properties:

- `XenonAltiVecColdClaimed`: states C and D;
- `XenonAltiVecColdOwnerCleared`: D;
- `XenonAltiVecColdLockWaits`;
- `XenonAltiVecColdRefusedLockBusy` and `XenonAltiVecColdRefusedBadCPU`;
- `XenonAltiVecPerProcTable`: non-zero means the words were found.

`XenonAltiVecColdRefusedOtherCPU` keeps its name and stays 0.

### Not done, not known

- **Nothing on the Xbox.** Tiger's no-load link check (`kextload -n`) has not run on this build. It is needed
  before any staging (CLAUDE.md section 9).
- **Not measured:**
  - the cost of the lock per cold word (one `lwarx`/`stwcx.`/`isync` and a `sync`, on 2.3 µs);
  - how often C and D occur with three processors;
  - state F on three processors.
- `XAV_SYNC_TICKS` assumes the 50 MHz timebase of the HookTicks numbers.
- The model of Tiger's code in test 7 (`tiger_*`) is my reading of the source, not Tiger running.

## 2026-12-14: Quake 3 and the 22 forms; one Xbox core against one G5 core (the lead, about 20:21; host part 20:22 to 20:38 by `date`)

The owner asked whether three Xbox processors are on par with a dual G5, and whether the AltiVec work is that demanding.
At 20:21:37 the owner said "Yes please" to two measurements. Both are mine; the tools are on `altivec/q3-bench`.

**1. The scan (queue row 142, S1), ready, waiting for a slot.**

- `q3scan` (`16d4e81`) counts AltiVec words as `vecscan.py` does: per Mach-O ppc slice or PEF code section, and in the
  system libraries the files load. It prints counts and paths only. A file whose name contains "key" is never opened.
  Any other file is read whole only when its first 8 bytes are a Mach-O, fat or PEF header. Links are not followed.
- Checks on the G5: two builds `c13fa3eb`, 0 warnings, 0 AltiVec words in itself. On the G5's Tiger volume, 124 start
  files and 67 OpenGL-closure files: 0 differences from `vecscan.py` in every column and in each of the 22. The planted
  test file shows each of the 22 once. Fat (i386 slice skipped) and PEF are handled (68 code words, as an independent
  parse). Two key files with mode 000 were not opened.
- Runner `q3scan-run.sh`, dry run 20:31 behind a fake ssh (xbox to the G5), five cases, each as intended.
- What the census already says for the libraries a Carbon/OpenGL game loads:
  - Tiger's OpenGL has none of the 22.
  - Tiger's start set holds 2,592 of the 22: vImage 857, libRaw 485, CoreGraphics 465, QuartzCore 188, libJPEG 154,
    libvMisc 151, QuickTime 124, ColorSync 48, ATS 43, ATSServer 43, libvDSP 34.
  - All of it runs only when Tiger reports a vector unit. On `l3s` it reports none.

**Row 142 ran: PASS** (the lead's go of 20:37; claim 20:39, release 20:39:54; `l3s`, the boot of 16:57:51, three
processors; results `altivec/q3-bench` `befab15`, `altivec/results/q3scan-2026-12-14/`):

- Times: 20:39:21 to 20:39:50 by `date`; the scan took 12 s, rc=0, errors=0, 89 code files read.
- The criteria:
  - (1) PASS.
  - (2) PASS: all 4 bundles counted.
  - (3) PASS: no Quake process before or after, only `out.tsv` and `err.txt` fetched, and no file name in the folder
    contains "key".
  - (4) PASS: `/tmp/av-q3` removed, crash logs 20 before and after, HEALTH PASS.

| Code file | AltiVec words | Of the 22 |
|---|---:|---|
| Quake3.app | 0 | 0 |
| Quake3 10.2.app | 24 (all moves) | 0 |
| Quake3 10.1.app | 24 (all moves) | 0 |
| Quake3 10.2 G4.app | 170 (102 moves) | 4: vmulesh 2, vmulosh 2; no AltiVec check found in the file |
| MacQuake3 (PEF) | 6 | 0 |
| PunkBuster pbag, pbcl, pbsv | 24 each (moves) | 0 |

- The closure: 81 system libraries, 141,817 AltiVec words, 2,425 of the 22.
  - All 2,425 are in vImage 857, libRaw 485, CoreGraphics 465, QuartzCore 188, libJPEG 154, libvMisc 151, ColorSync 48,
    ATS 43 and libvDSP 34.
  - OpenGL, libGL, libGLU and libGLImage hold none.
  - Every library's counts equal the G5's census of Tiger: 0 differences in 81.

**2. The benchmark (queue row 143, B1, and the G5 part).**

- `scalarbench` (`a4af0f1`): nine tests with fixed work and checksums, one thread and N threads, 3 repetitions each.
- Built on the G5: `f090f503` twice, 0 warnings, 0 AltiVec words, no library call in a timed part, no 64-bit
  instruction.
- The G5: PowerMac11,2, one dual-core 970MP at 2.0 GHz, 1 MiB L2 per core.
- At 20:25 to 20:37 the G5's load was 2 to 4: gpu's tests, Spotlight, a Carbon Copy Cloner rsync. The G5 part runs
  when the load stays at or below 0.30 twice a minute apart (a waiter in the background since 20:38).
- `bench-dry.sh`, six cases behind a fake ssh, each as intended after one fix: the busy check read "3,0" under the PC's
  locale (now `LC_ALL=C`).

**Row 143 ran: PASS** (the lead's word of about 21:50; claim 21:50:53, release 21:55:59; `l3s`, the boot of
21:11:22, a cache boot, three processors; the lead's stall watch alongside; results `altivec/q3-bench` `1f8b207`,
`altivec/results/bench-2026-12-14/`):

- Times: the run 21:54:13 to 21:55:52 by `date`, the program 84 s, rc=0.
- The criteria:
  - (1) PASS: other processes 0.7 %, free + inactive pages 43,047.
  - (2) PASS: the md5 matched; checksums agree across threads and repetitions.
  - (3) PASS: all nine checksums equal the G5's, the three floating-point ones too.
  - (4) PASS except the time: `/tmp/av-sb` removed, crash logs 20 and 20, HEALTH PASS. The claim lasted 5 min 6 s,
    6 s over; the run itself took 1 min 39 s.
- Two guard stops came first:
  - 21:50:59: the look's own root `sshd` counted at 29.7 %, and Tiger's `ps` has no `comm`. The dry run had faked a
    layout Tiger never prints. Fixed in both modes: the look's own chain and the `ps` are skipped. The dry run now
    uses Tiger's real layout.
  - 21:53:20: the screen saver was running. It was ended at 21:54:08 by `gpu`'s `saver-wake` `310a660e` (row 133's
    binary, a pointer move); the copy was removed.
- Best of 3 in ms, one thread / three: int-alu 1247.0/1254.5, int-crc 701.1/705.8, int-sort 1123.3/1183.0,
  fp-mm 1995.0/2071.4, fp-xform 1681.6/1695.4, fp-mandel 3671.0/3703.9, mem-read 1529.2/1597.8, mem-write 548.4/782.3,
  mem-chase 631.5/867.4.
- Three cores scale 2.85 to 2.98 on computing; memory write and the chase scale 2.10 and 2.18.
- The G5's timed part was not run then. The first waiter (20:38 to 21:54) could never have started it: it counted its
  own `sshd` (about 20 %). It was replaced at 21:54 by one with the fixed check. At 21:55 a Carbon Copy Cloner backup
  was running on the G5 (`rsync` 18 and 15 %).

**The G5 part ran 2026-12-15 02:15:08 to 02:15:48** (`altivec/q3-bench` `cb3b071`):

- The second waiter gave up at 01:55 after 240 looks. The backup's `rsync` ran until 00:42 and gpu's `test-raster`
  until 01:00. From 01:12 only Carbon Copy Cloner's app stood above 5 %: the owner's, a steady 8 to 10 %, with its
  disk image still mounted.
- DirectoryService (about 28 % in every second look) and `update` turned out to be the look's own login and the
  disk flush in bursts.
- So I revised the criterion before the run (queue row 143 at 01:57, the runner `1b18346`): load at most 0.30, and
  nothing above 5 % except that app at no more than 10 %. A third waiter started the run at 02:15 at load 0.06, with
  the app at 6.3 %.
- The G5's checksums agree and equal the Xbox's. Its two-thread scaling on computing is 1.88 to 1.93, so its
  two-core numbers may be up to about 5 % slow.
- One Xbox core against one G5 core: **0.51** (geometric mean of nine). By group: integer 0.57, floating point 0.41,
  memory 0.57. The range is 0.22 (mem-read) to 1.04 (int-crc).
- Three Xbox cores against two G5 cores: **0.78**. By group: 0.88, 0.63, 0.85. The range is 0.47 (fp-mm) to 1.61
  (int-crc).
- Scalar code only. The G5's AltiVec, the compiler's scheduling for an in-order core and the two systems are not
  covered (`SUMMARY.md`).

**3. Four lines for the owner** (from this log and the R3 proposal):

- The default has AltiVec off, so the emulator costs nothing today.
- With AltiVec on, the hook alone costs 2.28 to 2.37 µs per word (console, measured). The whole trap is not measured.
- 31,800 words/s is the `avcold` desktop rate with one processor: 7.5 % of it in the hook.
- The multi-processor fix (`26186eb`) touches only the cold path (3.6 words/s on `avcold`). The cost of one lock take
  is not measured.

## 2026-12-26: the second game, the static survey (the lead, 22:27; 22:29 to 22:54 by `date`)

The owner's second game. Host lane, G5 only: the game not started, nothing in its folder changed or copied off, its
data files not opened; the disassembly and strings stay in a folder of their own in `~/osx360-build/altivec/`. The report is
the survey document on `altivec/second-game-survey` (`30f3ad9`). This computer restarted at 22:42 in the
middle; the G5's files were intact.

- **The program:**
  - Version 1.03. A `ppc`-only Mach-O executable (5.5 MB, symbols kept), the Bink library, and four PEF Miles
    modules.
  - Every framework it links exists on Tiger 10.4.11.
  - No ReadMe is installed. The launcher's coded checks are system 10.2.0, QuickTime 4.0, Sound Manager 3.4, two
    QuickTime components and free disk space.
  - The CPU type and 500 MHz tests never fail in this file: unconditional branches.
- **The 22:**
  - None in the game's code.
  - The executable's 28 AltiVec words are the CodeWarrior runtime's vector save in `__throw_vec` and its restore.
    `___throw` takes that path only when `sysctl` {6, 13} (`hw.vectorunit`) answers non-zero, and the default
    answers 0.
  - The one word in Miles is data.
  - Tiger's 80 closure libraries hold 2,361 of the 22 (vImage, libRaw, CoreGraphics, libJPEG, libvMisc, QuickTime,
    ColorSync, ATS, libvDSP). 78 of them equal the census.
- **OpenGL:**
  - 121 gl and 20 AGL imports (pbuffers; no CGL) and 26 extension names.
  - Program texts: 18 ARB and 17 NV vertex programs, 1 ATI text fragment shader, no GLSL.
  - NV register combiners; named paths without shaders.
- **Memory:** no RAM minimum and no video-memory query. 4.3 GB on disk; Tiger has 272 MiB here.
- `altivec/tools/gestalt-calls.awk` decodes Gestalt selectors per function.

## 2026-12-26/27: the second game on the Xbox, the copy checked and the first start's watcher ready (the lead, 23:35)

Looks only, every 2 to 3 minutes; details in the first-start document on `altivec/second-game-survey` (`4342073`).

- **The copy:** the folder in `/Applications`, copied by Finder from a disc image. It was 4,484,812 KiB at 00:00:18
  and at 00:02:33.
- **Two programs, neither the G5's file:**
  - the main one is 1.03b, a different link: 74 of 85 blocks differ;
  - `_orig` is 1.03: only the first 64 KiB block and one text key differ.
- **Counts in place** (`od` on the Xbox, checked on the G5's file first): both have 0 of the 22 in their code and 2
  words of opcode 4 (the VSCR moves), 3 s each. An awk-heavy count was too slow on Tiger: two ran past their time
  limits, and I ended my leftover processes by pid at 00:09:53 and 00:16:19. The second ran into the lead's claim of
  00:15 (quiet=no).
- **The watcher:** the watcher script (`altivec/second-game-survey`) (`9e1921f`), dry run passed behind a fake ssh.
- **The expectations,** written before the start (`6d9c1de`): the display is the likely first stop (the program names
  only 4:3 and 5:4 full-screen sizes, and the framebuffer offers 1920x1080 and 1280x720); no processor trap.

## 2026-12-27 00:10 to 00:33: the second game's first crash, read statically (the lead's order of 00:02)

The owner started 1.03b on `l3t` before the watcher was ready; it crashed at 23:59:17 in `GLRender::RequestPool+52`.

- **The cause (read in 1.03 on the G5; 1.03b inferred from the same instruction pair, found in place on the
  Xbox):**
  - The pool-manager pointer is null because `GLRender::InitExtensions` never ran.
  - It runs only after `CAurInternalGL::Initialize` has a context.
  - That function's pixel format always holds `AGL_ACCELERATED` and `AGL_NO_RECOVERY` (10.4u `agl.h`), with no
    retry.
  - On the default there is no accelerated renderer for applications, so no context is made, and the game goes on to
    its main menu and dies.
- **The settings:** the game's settings file under `~/Library/Preferences/`. Its `Graphics Options` hold only
  `EnableHardwareMouse=1`, and no key removes the attribute.
- **Report:** the first-start document (`altivec/second-game-survey`) (`8ba6455`). Both points went to the lead at 00:26 and 00:33.

## 2026-12-27 08:48 to 08:56: AltiVec to the default, the write-up; the migration load `avmig` (the lead, 08:48)

The owner's question (read by the lead at 08:46:54): when does AltiVec come to the default. Host and G5 only; no
look at the Xbox (the owner plays).

- **The write-up:** `altivec/docs/ALTIVEC-TO-DEFAULT.md` on `altivec/to-default` `7df92a1`, from `main` `de7e1a2`.
  It covers AV-1 to AV-8, the pieces K1 to K5 with their owners, the sittings S1 to S3, and the criteria D1 to D6
  for the default.
- **`avmig`** (its part 5, item 1): `altivec/avmig/` on `altivec/to-default`. Threads (default 6) each load fixed
  inputs into v20 to v22 (non-volatile in the ABI, VRSAVE all ones), give the processor away (yield, spin, sleep
  1 to 500 us; or yield then one native word), then run one of the 22 as the first vector word. Every result, the
  VSCR word and v20 to v22 after the form are checked against `av_emu`. The sequence per thread is seeded, so the
  output but the S line is fixed. Without `hw.vectorunit` 1 it refuses to run (exit 4).

### Pass criteria, written at 08:56 before the first run (the G5)

| | Criterion |
|---|---|
| M1 | Two builds from clean give the same MD5; `make check` passes: cputype 18, subtype 0; no vector word outside `avmig_ops.o`; 0 warnings |
| M2 | `avmig` (6 threads, 20,000 iterations each, modes `nyszY`): exit 0, `E 0`, 120,000 iterations done, every one of the 22 drawn at least 4,000 times, 0 mismatches |
| M3 | A second run: output identical to the first except the S line |
| M4 | `-P 8,100` (vmsumshs, set 100): exit 0 "found exactly", drawn above 0, 0 mismatches elsewhere |
| M5 | `-R` (v21 cleared): exit 1, the register count at least 99 % of the iterations |
| M6 | `-t 1 -m n` (no yield, one thread) and `-t 12`: exit 0, 0 mismatches |

Not testable on the G5: the refusal without a vector unit (exit 4), and the cold path itself (the G5's forms do
not trap). What M2 to M6 show is that the check is sound and what the reference is.

### Results, 08:56 to 09:00 (the G5, correctness only; load 2.6 before, up to 11 with the 6- and 12-thread runs, all `nice`d)

| | Result |
|---|---|
| M1 | PASS: two clean builds `f994b8b4148d5cdc426ab3be36924106`; check PASS (18/0); 0 vector words in `avmig.o` and `av_emu.o`, 162 in `avmig_ops.o` (the check counts them, so it can fail); 0 warnings |
| M2 | PASS: exit 0, `E 0`, 120,000 iterations, 0 mismatches; each form drawn 5,342 to 5,566 times; 39.8 s |
| M3 | PASS: identical but the S line |
| M4 | PASS: vmsumshs set 100 drawn 25, 25 mismatches there, 0 elsewhere, "found exactly" |
| M5 | PASS: exit 1, registers 120,000 of 120,000 (VSCR 9,352 too: with v21 cleared the saturation changes) |
| M6 | PASS: 1 thread no yield 20,000, 12 threads 240,000: 0 mismatches |

Reference `avmig/reference/g5-t6-n20000.txt` (34 lines, SHA-1 `76ba03c56f98bdcfb201546c155476da01b973aa`), commit
`7aa788b`. Platform's (b) and (c) read and written into the document (`e3d619d`) and `coordination/notes/platform.md`.

### Three copies at once on the G5 (K5): criteria written at 09:02, before the run

`b2b` from `altivec/census-g14`'s committed `altivec/b2b/` (built as `tools/g5-b2b.sh` builds it), `avtest` from
`main`'s `altivec/` (`make clean all`), in `~/osx360-build/altivec/to-default/` on the G5.

| | Criterion |
|---|---|
| R1 | Both build without a warning; `b2b`'s MD5 equals the one in `b2b/reference/g5-build.txt`, or the difference is named |
| R2 | Three copies of `b2b -cold`, started together: each exit 0, and each output's non-comment lines equal `b2b/reference/g5-cold.txt`'s |
| R3 | The same for `b2b -yield` against `g5-yield.txt` |
| R4 | Three copies of `avtest`, started together: each output's SHA-1 equals `reference/g5.txt.sha1` |

**Results, 09:02 to 09:03 (load 2.4 to 2.6, `nice`d):**
- R1: PASS, the difference named. `avtest` `dd5f33e7` (B1 to B3 pass), 0 warnings. `b2b` `46ec0183` is not the
  recorded `ffcb0c80`, because `g5-build.txt` is from `8a78dfe` and `ec7d0e8` changed `b2b.c` after it. The G5's own
  build of `ec7d0e8` (`b2b-tree`) is `46ec0183` too, with the same sources.
- R2: PASS, cold 61 of 61 in all three copies, exit 0.
- R3: PASS, yield 61 of 61 in all three, exit 0. 460 in the R3 proposal is its count of runs, not of lines.
- R4: PASS, `avtest` SHA-1 `8f2e6b09…` in all three.
- The document says so (`altivec/to-default`, K5).

**What ran beside these runs and `avmig`'s (08:56 to 09:03 on the G5):**
- `gpu`'s raster runs: two `./test-raster` processes, seen at 09:04:30 at 71.9 % and 66.6 %. The loads at 08:56,
  09:00 and 09:02 (2.6 to 11) included them.
- The lead's message of 08:52 reached me at about 09:04, after these runs. It says the G5 is `gpu`'s until about
  10:50, and that nothing is to be timed there before then.
- Nothing of mine was timed: every criterion was a comparison, and `avmig`'s S line is not a result.
- My runs took about 4 minutes in all, `nice`d, with up to 12 threads, partly spinning. They may have slowed
  `gpu`'s runs in that time; I told the lead.
- Notes for K1 to K4: `coordination/notes/platform.md` and `firmware.md`, 09:05.

### V2 of queue row 224 on `l3v`: the run script and criteria, written at 10:47 on 2026-12-27, before any run

The lead's message of about 10:38: the owner is asked for S1 (row 224); `platform` runs V1, then I run V2 under my
own claim from frozen copies, then `platform`'s V3. Host only; the G5 is `gpu`'s until about 10:50 (nothing timed
there, nothing run there for this).

- **The command** (from `altivec/` on `altivec/to-default` `30d0d58`, under my claim, after `platform`'s release):
  `tools/v2-xbox.sh run out/v2/l3v-1`. It refuses without the claim, with an existing OUTDIR, or when a build is not
  the G5's. It goes on from frozen copies in OUTDIR (script, judge, references, the three builds). The owner's word:
  `tools/v2-xbox.sh stop out/v2/l3v-1`.
- **The builds** (the G5's, fetched to `out/v2/bin/`, not committed): `b2b` `46ec0183` (census-g14 `ec7d0e8`),
  `avtest` `dd5f33e7` (main's `altivec/`), `avmig` `f994b8b4` (`7aa788b`), each cputype 18, subtype 0 (ALL), so
  `wrapGradeBinary` does not refuse them.
- **The criteria** are row 224's V2, made exact:
  - `b2b -cold`, `b2b -yield`: in each of three copies started together, exit 0 and the 61 lines that do not start
    with `#` equal to `b2b/reference/g5-cold.txt` and `g5-yield.txt` (`247bac8b`, `fc4e8fa6`).
  - `avtest`: in each of three copies, exit 0 and the 33,131 lines that do not start with `#` and are not lines of
    `vsl`, `vsr` or `vlogefp` (291 lines set aside) equal to `reference/g5.txt`, its `end lines=33422 traps=2`
    included (the two traps are its self-test).
  - `avmig -t 6 -n 20000 -D 300`: in each of three copies, exit 0 and the 33 lines but `S` (the time) and
    `I hw.model` (the machine's name) equal to `avmig/reference/g5-t6-n20000.txt`. **The `I hw.model` line is an
    amendment against the row's "every line but S": the reference says `PowerMac11,2`, which the Xbox is not.**
    The reference holds no `S` line; the Xbox's is recorded.
  - 0 SIGILL (an exit of 132 is named), 0 new or grown crash reports of the three programs, 0 new
    EXC_BAD_INSTRUCTION in any crash report, 0 new "Illegal instruction" lines in `system.log`, the same boot.
  - Before the start the script refuses a boot without `hw.vectorunit` 1 and `hw.ncpu` 3, or without the four
    temperatures (SC-1 could not be watched).
  - Recorded, not V2's criteria (they are `platform`'s V3): the counters' changes over each step
    (`EmulatedUser`, `ColdClaimed`, `Mismatch`, `RefusedNoVec`, `RefusedIntsOn`, the `ColdRefused*` sum).
- **The stop rules** (row 224): a step that fails ends the run, its later programs do not run (then V3 and the way
  back are `platform`'s and the lead's); SC-1 every 10 s while a step runs (CPU 80.00, GPU 76.00, eDRAM 71.00,
  chassis 50.00 C, or more than 5.00 C within 60 s) kills the programs and stops; SSH gone for 5 min: nothing more
  on the Xbox; the owner's word: `stop`.
- **The time, from records:** about 4 minutes, at most about 19 minutes by the script's limits (150, 150, 330 and
  390 s for the four steps, plus the reads).
  - b2b: the re-run of 12-07 on `avcold` (stage, cold, yield, with the state reads) took 20:10 to 20:11:29.
  - avtest: A6 (12-07, `avemu`, one copy, one processor, 33,191 SIGILLs caught by the program) took 36 s. On `l3v`
    the 22 are emulated in the kernel instead; not measured.
  - avmig: one copy on the G5 took 37.0 to 39.8 s, with 12 threads 45.7 s, and 1 thread without the waiting modes
    0.03 s: the time is the waiting modes (`sched_yield`, `usleep`), not the work. On the Xbox not measured.
- **The dry run** (`tools/v2dry/run-dry.sh`, a fake Xbox behind a fake ssh): 13 of 13 cases as designed: the
  pass; no claim (exit 3); no vector unit (exit 2); a b2b line; a SIGILL; a `vsl` line (set aside, PASS); an
  `avtest` line; an `avmig` CRC; exit 5; a crash report; an "Illegal instruction" line; SC-1 at 81.00 C (killall
  sent); SSH gone. Nothing ran on the Xbox.

### V2 on `l3v`, 11:02:30 to 11:03:21 on 2026-12-27: FAIL at `avtest` by the written criteria; `avmig` not run

- **The state:** the `l3v` boot of 10:58:57 by eject (XenonPlatform 0.0.5d31, `XenonAltiVecEmulate` and
  `XenonAltiVecColdEmulate` on, three processors PIR 0, 2, 4, a cache boot, nothing loaded by hand), after
  `platform`'s V1 PASS (8 of 8 + HEALTH, released 11:01). The owner's go for S1: "Yes, one more colour test first,
  then the AltiVec sitting" (10:47, the lead's claim of 10:56 in the desk log). My claim 11:02:19, released
  11:05:01. `tools/v2-xbox.sh run out/v2/l3v-1` from `altivec/to-default` `30d0d58`, frozen copy `75052ff7`.
- **Before:** `hw.vectorunit` 1, `hw.ncpu` 3; CPU 71.72, GPU 68.21, eDRAM 63.19, chassis 41.80 C. SC-1 never
  came near its limits (CPU at most 72.22).

| Step | Result | Counters (delta) |
|---|---|---|
| `b2b -cold` ×3, 11:02:40 | PASS: 61 of 61 lines, exit 0, in each copy | `EmulatedUser` +2,802, `ColdClaimed` +8 |
| `b2b -yield` ×3, 11:02:54 | PASS: 61 of 61 lines, exit 0, in each copy | `EmulatedUser` +3,360, `ColdClaimed` +7 |
| `avtest` ×3, 11:03:07 | **FAIL**: 33,075 of 33,131 lines, exit 0, in each copy; 3 new EXC_BAD_INSTRUCTION | `EmulatedUser` +10,758, `ColdClaimed` +0 |
| `avmig` ×3 | not run (the stop rule) | |

- Over all three steps: `Mismatch`, `RefusedNoVec`, `RefusedIntsOn` and every `ColdRefused*` +0; 0 "Illegal
  instruction" lines; the same boot.
- **What failed, read after the run:**
  - **The 56 lines:** the three copies are byte-identical (`5e9aae5f`). All 56 differing lines are estimate
    instructions on the Xenon's own unit, which never reach the emulator: `vexptefp` 52 (27 with NJ 0, 25 with
    NJ 1), `vrefp` 2 and `vrsqrtefp` 2 (NJ 0). Every line of the 22 emulated forms and of every exact
    instruction equals the G5's. The census of 12-07 (its own inputs) had found `vexptefp`, `vrefp` and
    `vrsqrtefp` equal, so my criterion set only `vlogefp` aside. `avtest`'s inputs show the Xenon's estimates
    differ there too. The manual's bound (`avcompare.py --table`) holds for all but 4 lines: 2 `vexptefp`, and 2
    `vrefp` 1 apart in the last bit of a denormal result. I have not read those 4 further.
  - **The 3 EXC_BAD_INSTRUCTION entries** (`~/Library/Logs/CrashReporter/avtest.crash.log`, 11:03:08, PIDs 2517
    to 2519): each at `av_self_illegal + 0` (0x00005ab8 in `avtest` itself, no library), avtest's deliberate
    self-test ("selftest illegal > TRAP ILL" in the G5's reference too). Each copy also wrote its EXC_BAD_ACCESS
    self-test at 0x100 (`av_stubs + 256`). My criterion did not set the self-test aside.
- **So:** V2 fails as written. The emulator showed no fault in what ran: 0 mismatches, 0 refusals, the 22 equal
  to the G5 in `avtest` and in `b2b` (cold and yield), `ColdClaimed` +15. The migration load (`avmig`) did not
  run, so the criterion of V3 that needs it (`ColdClaimed` after `avmig`) has nothing to measure.
- **Records:** `altivec/to-default` `be59664`: `results/v2-xbox-2026-12-27-l3v/` (the log, the `avtest` diff and
  bound table, the MD5s, the temperatures). On the Xbox: `~/osx360-altivec/v2/l3v-1` (6,852 KiB).
- Told `platform` (V3 is theirs) and the lead at 11:05. The choice I put to the lead: `avmig` alone now on this
  boot (`V2_STEPS=avmig`, dry run 15 of 15), its criterion amended before the run, or V2 left as failed.

### V2b on `l3v` (decision 78): `avmig` alone, criterion written at 11:08 on 2026-12-27, before it runs

The lead's decision 78: V2 stays failed in the record as written; `avmig` runs alone on the same boot as a new
step V2b, its criterion written into row 224 and here before it runs; I claim only after `platform` has released
(V3, row 225's speed half, V3 again); one line to the lead after.

- **The command:** `V2_STEPS=avmig tools/v2-xbox.sh run out/v2/l3v-2b` from `altivec/to-default` `ec96b6a`
  (since V2: the 11 counters are judged per step, and any new or grown crash report fails a step; dry run 19 of 19).
- **PASS when all hold:**
  - 3 of 3 copies, started together, of `avmig -t 6 -n 20000 -D 300` (`f994b8b4`): each exit 0, and its 33 lines
    but `S` (the time) and `I hw.model` (the machine's name) equal to `avmig/reference/g5-t6-n20000.txt`;
  - 0 SIGILL (exit 132);
  - no new or grown crash report during the step. The three self-test entries of V2 are before it and in the
    step's first read: `~/Library/Logs/CrashReporter/avtest.crash.log`, EXC_BAD_INSTRUCTION at
    `av_self_illegal + 0` (0x00005ab8) of PIDs 2517, 2518 and 2519 at 11:03:08, with their three EXC_BAD_ACCESS
    self-test entries at 0x100 (`av_stubs + 256`);
  - the 11 mismatch and refusal counters (`Mismatch`, `RefusedNoVec`, `RefusedIntsOn`, the eight `ColdRefused*`)
    +0 over the step, all 11 read;
  - 0 new "Illegal instruction" lines in `system.log`; the same boot.
- **Recorded, not judged:** `ColdClaimed` and `EmulatedUser` over the step, the time on the Xbox, the temperatures.
- **Stop rules:** V2's (SC-1 every 10 s, SSH gone for 5 min, the owner's word).
- **The time:** about 1 to 2 min, at most about 7 by the script's limits (390 s for the step, plus the reads).

### V2b on `l3v`, 11:12:31 to 11:12:56 on 2026-12-27: PASS

- **The state:** the same `l3v` boot of 10:58:57, after `platform`'s V3, row 225's `l3v` half and V3 again
  (its release of 11:10: "The desk is free for altivec's V2b"). My claim 11:12:10, released 11:13:12.
  `V2_STEPS=avmig tools/v2-xbox.sh run out/v2/l3v-2b` from `ec96b6a`, frozen copy `b68479fc`. The criterion
  above ("V2b on `l3v`"), written at 11:08.
- **Results, all criteria PASS:**
  - 3 of 3 copies of `avmig -t 6 -n 20000 -D 300`: exit 0, 33 of 33 lines equal to the G5 (set aside: `I hw.model
    Xenon` and `S 11.46 s`, about 10,470 iterations/s in each copy);
  - 0 SIGILL; 0 new or grown crash reports; the 11 mismatch and refusal counters +0, all 11 read; 0 "Illegal
    instruction" lines; the same boot.
  - CPU 72.65 C before, 73.85 C after; SC-1 far from its limits.
- **Recorded:** `EmulatedUser` +360,000 (9,684,125 to 10,044,125), exactly 3 copies × 6 threads × 20,000: one
  emulation per iteration, and none from other programs in those 25 s. `ColdClaimed` +90,985 (109 to 91,094),
  `EmulatedCold` +154,181, `ColdOwnerCleared` +706, `ColdLockWaits` +1.
- **What it shows:** the cold path under `VMXsync` (`26186eb`) ran 90,985 claims and 154,181 cold emulations on
  three processors, with 18 threads moving between them, and every result equalled the G5's. That is the first run
  of the multi-processor fix in a kernel. V2 stays failed as written (decision 78).
- **On the G5**, one copy took 37.0 to 39.8 s, the time of the waiting modes. On the Xbox it took 11.46 s. The two
  are not compared: different machines, loads and schedulers.
- **Records:** `altivec/to-default` `a3ab4f6` (`results/v2-xbox-2026-12-27-l3v/v2b.log`). Told `platform` and the
  lead at 11:13.
- **The host work after it** (decision 78, part 3): section 6 of the AltiVec document, `207778e`. The 56 lines,
  per instruction, are the Xenon's estimates against the 970's. Of the 4 lines beyond `avcompare.py`'s rule, the 2
  `vrefp` lines keep the manual's bound (the manual applies it to denormal results). The 2 `vexptefp` lines
  (x = -127 and -149, NJ 0) depart from the manual: the Xenon gives +0 where the manual asks for the exact
  denormal. `tools/estcmp.py`; the record is `results/.../estimates-1.txt`.

## 2026-12-27 13:26: the 22 forms in Tiger's own code on the Xbox (the lead's job of 13:26)

The job came after row 225 (V4 FAIL 4 of 8: text drawing 94.5 times slower with AltiVec visible). Three parts:

1. Which of the 22 trapping forms occur in Tiger's code on the Xbox, by library, form and function.
2. Why Tiger refuses a `ppc7400`-only program at exec on the Xbox ("Bad CPU type in executable").
3. D1's wording on the estimates, and corrected criteria for a second S1.

**What was read on the Xbox (looks, desk free, `desk.sh status` right before each):**

- 13:37:01 to 13:39:17: `md5 -r` of the 3,301 Mach-O paths of the G5's Tiger volume (`/Volumes/Macintosh HD
  Tiger`, 10.4.11 8S165, the Xbox's build too), without `/Library/Printers`.
  - All 3,301 are on the Xbox. 3,298 have the G5's MD5.
  - 3 differ: `CoreGraphics`, `OpenGL.framework/.../libGLImage.dylib` and `.../GLEngine.bundle/GLEngine`.
- 13:39:44 to 13:42:23: `find` of the files newer than `SystemVersion.plist` (2007-10-18) under `/System`, `/usr`,
  `/Library`, `/Applications`, `/bin` and `/sbin`.
  - 20,522 files. Of them, 2,921 are not in the G5's Mach-O list and not plainly data by name.
  - Their magic check did not run: at 13:43 the lead claimed the desk for `r64`, and the Xbox went down.
- The index of the G5's Tiger volume (`tools/machoindex.py`, 13:28 to 13:36): 292,726 files, 4,448 Mach-O.

**Criteria (written at 13:44, before the counted scan):**

- **X1, the scanner unchanged where it was.** The extended `vecscan.py` (forms per function, `--noclosure`), run
  as on 12-12 (the Tiger volume's start list, `--ppc64`), gives the same `files.tsv`, `funcs.tsv`,
  `mnemonics.tsv` and `list.tsv` as the 12-12 run (`tiger2` in the G5 folder).
- **X2, the sums.** In every file and slice:
  - `forms22.tsv` summed per function equals `funcs.tsv`'s `trap22` column;
  - summed per form, it equals `mnemonics.tsv`'s count of that form, for each of the 22.
- **X3, an independent count.** For the 3 files with the most words of the 22 (ppc slice), the G5's `otool -tv`
  lines whose mnemonic is one of the 22 equal the scanner's count, form by form. The disassembly is piped to a
  counter and never stored.
- **X4, coverage.** Each of the 3,301 paths is read once:
  - the 3,298 with equal MD5 from the G5's Tiger volume;
  - the 3 that differ from copies of the Xbox's files in the G5 folder, each copy's MD5 equal to the Xbox's.
  - Until those copies exist, the table names the 3 files as counted from the G5's version.
  - The Xbox-only Mach-O files of the 2,921 candidates are named as not read until their magic check has run.
- A static count is not an execution count. The result says so.

**The counted scan, 13:46:18 to 13:54:30 on the G5** (`vecscan.py` of `f9e2ff8`, `--files` with the 3,301 paths,
`--noclosure`, ppc slices; at `nice 10`, load about 1):

- **X1 PASS** (13:44:58 to 13:46:07). The 12-12 start list gives `files.tsv`, `funcs.tsv`, `mnemonics.tsv`,
  `list.tsv` and `missing.txt` byte-identical to `tiger2`.
- **X2 PASS.** 3,247 functions and 288 file-form pairs were compared, with 0 differing. The totals are 19,087 in
  each table.
- **X3 FAIL as written, 2 of 3** (the 3 files with the most of the 22).
  - XUL (Aquafox) and iDVD: `otool -tv` equals the scanner form by form. CoreGraphics and ATS, counted besides, also
    equal it.
  - QuickTimeComponents: `otool -tv` gives 2,131, the scanner 2,251.
- **The cause, read:** the 120 more words lie in its `__TEXT,__const`.
  - That section has the flag 0x400 (some instructions), and the scanner reads every section so flagged.
  - The words follow data symbols: `_sJPEGyuvrgbTables`, `_yuvs_y_bias`, zlib's `_lenfix`, `_XC_WB_SRCRB_7600` and
    others. So they are data tables that decode as words of the 22, not code.
  - Counted per section in the 46 files with the 22, `__text` alone holds exactly `otool`'s count for
    QuickTimeComponents.
  - The only other words outside `__text` are 60 in `__textcoal_nt`, which is coalesced code. `otool -tv` does not
    show that section.
- **X4:** not done yet. The Xbox went down at 13:43 for `r64`, before the 3 differing files could be read again.

**Correction, criteria written at 14:00, before the corrected scan.** `vecscan.py --code-only` reads only sections
flagged as pure instructions and the sections named `__text`, `__textcoal_nt` and `__coalesced_text`. Without the
option, the scanner behaves as before.

- **X1c.** Without `--code-only`, the 12-12 start list again gives the `tiger2` files byte for byte.
- **X2c.** As X2, on the `--code-only` scan.
- **X3c.** For QuickTimeComponents, XUL, iDVD, CoreGraphics and ATS, `--code-only`'s count of the 22 equals, form
  by form:
  - `otool -tv`'s lines;
  - plus `otool -v -s __TEXT __textcoal_nt`'s lines, where that section exists.
- **X3d.** In the 46 files, `--code-only`'s total of the 22 is the full scan's total minus the 120 words of
  QuickTimeComponents' `__const`: 18,967.

**The corrected scan, 14:02:14 to 14:10:06 on the G5** (472 s; X1c 14:01:05 to 14:02:13):

- **X1c PASS:** `tiger2` byte for byte.
- **X2c PASS:** 18,967 in every table, 0 differing.
- **X3c PASS:** QuickTimeComponents 2,131, XUL 2,183, iDVD 1,200, CoreGraphics 465 and ATS 43, form by form.
- **X3d PASS:** 18,967. Of the 3,301 files, only QuickTimeComponents changed.
- **X4 open:** the 3 differing files and the 2,921 candidates (below).
- **The result** is in `results/tiger-xbox-vecscan-2026-12-27/`: `README.md`, `summary.md`, `files.tsv` and
  `forms22.tsv`.
  - 46 files hold 18,967 words of the 22: the system 12,512, Apple's applications 4,258, other makers' 2,197.
  - No file has a G4 or G5 slice.
  - Text: CoreGraphics 465. Its top functions are `_layer_blit_stack_scanline_altivec` 202,
    `_vecCGSColorMaskCopyARGB8888` 68 and `_vecCGSScanConvolveAndIntegrate` 43.
  - ATS holds the same function, 43 words: vmsumshs 30, vsumsws 12.
  - QuickDraw, HIToolbox, AppKit, WindowServer, the Dock, Preview and TextEdit hold 0.
  - QuickTimeComponents 2,131 in 209 functions; vImage 857.
- The first table went to the lead at about 14:02. It said "254 functions" for QuickTimeComponents, which is the
  uncorrected count; the corrected count is 209.
- **Parts 2 and 3** are written in `altivec/docs/ALTIVEC-TO-DEFAULT.md` (`altivec/to-default`), sections 8 and 9.
  - The refusal at exec is XenonPlatform's `wrapGradeBinary`.
  - Tiger's grader in xnu-792.24.17 accepts 7400 with grade 3 on subtype 100.
  - dyld-46.16 picks library slices itself.
  - The source was read on GitHub's Apple mirror, tags `xnu-792.24.17` and `dyld-46.16`. Eight xnu files and one
    dyld file were saved into folders of their own in the session's scratch folder. They are never run.

## Next step

- **2026-12-12, the Leopard count** (the lead, 13:38): done, see "AltiVec
  words in the G5's own Leopard". The prediction for queue 65 with
  AltiVec hidden: `/bin/launchctl` dies of SIGILL at its first
  `launch_msg()` (libSystem's `launchd_msg_send` clears a structure with
  `vxor`/`stvx`), so no LaunchDaemon starts. Leopard needs AltiVec
  visible. Open: where the stripped executables' words sit. (The
  subtype: `firmware` read 970, 100; 7400 slices start.)
- **2026-12-12, the follow-up** (the lead, after 14:12): see "the 22 forms
  in the kernel and the kexts". Apple's kernel and kexts hold none of the
  22. With AltiVec visible and no emulator (`LEO2`), the first expected to
  run one is `WindowServer` (CoreGraphics' compositor). **d11 (`LEO3`)
  reads two thread fields at Tiger's offsets (0x200, 0x1B0); Leopard's
  are 0x240 and 0x1F0**, so `LEO3` as built cannot emulate on Leopard and
  may fault. That fix is platform's. Nothing more unless the lead asks.

- *(This list joins the two "Next step" lists of `altivec/census` `2db450b`
  and `altivec/av5-host` `4714e00` at their merge of 2026-12-11; the
  thread's later state is on `altivec/census-g14`.)*

- **The census has run** (2026-12-07 09:17 to 09:24, "The census on the
  Xbox"): 150 work, 22 trap (G08, multiply and sum), 3 differ (`vsl`,
  `vsr`, `vlogefp` on sets 1 to 3). The bundles on the Xbox stay in
  `~/osx360-altivec/census-r/` (root:wheel), not loaded.
- **The 3 differences are allowed by the manual** (09:50, "The three
  differences against the manual"): no finding against the Xenon. AV-2 (the
  `platform` thread's decision) now has its answer: the four supervisor
  instructions work. AV-5, the emulator in the kernel, needs only the 22
  forms that trap; it is the `platform` thread's files or wherever the lead
  decides.

- **Task 4 (AV-5, host part) is done**: items 1 to 4 above, branch
  `altivec/av5-host`. Not merged; it is cut from `altivec/census`.
- **The sitting** (owner at the console): the census, P1 to P6 (P4, the link
  check, passed at 12:22), the load, C1 to C6, then
  `tools/census-decode.py compare` and the table in this log. The queue
  entry is with the lead (`coordination/notes/lead.md`, 11:59 and 12:23).
  The copy on the Xbox is `~/osx360-altivec/census/AVCensus.kext`.
- **The reading is done** (13:05): `emu/KERNEL-DESIGN.md` has no point left
  that reading can settle; what is still not known needs the Xbox.
- After the census: AV-2 (the `platform` thread's decision); then the
  emulator in the kernel by the design, in `XenonPlatform` (the `platform`
  thread's files) or wherever the lead decides; then AV-7 measures its cost
  on the Xbox. If the census finds forms outside the emulator's 32 that
  trap, adding them is a new task for this thread.
- **Reserved fields: the emulator takes them as the G5 does** (2026-12-07
  06:59, the lead's order of 06:56): T1 to T6 pass; `rsvcheck` against
  the G5's recorded registers is part of the host tests now. Not merged.
  The census bundles are unaffected. Nothing else for this thread on the
  host that needs neither the owner nor the Xbox.
- **2026-12-14, R3** (the lead, 15:41): the proposal is written (`altivec/r3-proposal` `f6cd3d4`). Next, only on the
  lead's word: G5 references for V2 (cold, yield, `avtest`), and a check of `platform`'s multi-processor fix.
- **2026-12-14, step 1 of the multi-processor cold path** (the lead, 16:00): the states are written (section "the cold
  path on more than one processor"). Next: step 2, the fix on `altivec/mp-cold-fix` from `168611a`, and step 3, the
  host tests on the PC and the G5.
- **2026-12-14, steps 2 and 3 of the multi-processor cold path** (the lead, 16:00): the fix is on `altivec/mp-cold-fix`
  `26186eb` (pushed) with its host tests, PASS on the PC and the G5 (section "steps 2 and 3"). Next: platform's
  review. Nothing is composed or staged without the lead's word. Before any staging: a version name from platform
  and Tiger's `kextload -n` on the Xbox.
- **2026-12-14, Quake 3 and the benchmark** (the lead, about 20:21): queue rows 142 (the scan) and 143 (the benchmark on
  the Xbox) are written with criteria and dry-run; the lead names the slots. Row 142 ran at 20:39: PASS (above).
  Row 143 ran at 21:54: PASS (above). The G5's part ran 2026-12-15 02:15 under a criterion revised before it; the
  ratios (0.51 one core against one, 0.78 three against two) are with the lead. Nothing more unless the lead asks.
- **2026-12-26, the second game** (the lead, 22:27): the static survey is done (above,
  `altivec/second-game-survey` `30f3ad9`). The running part is `gpu`'s. Open for the lead: the executable is not checked
  against the publisher's file (the note for the lead). Nothing more unless the lead asks.
- **2026-12-27 00:17, the second game's first start:** run the watcher script from the osx360 folder when the lead passes the
  owner's words for the start; afterwards compare the record with the first-start document's expectations. No look on
  the Xbox while a claim says quiet=yes or during the play sitting's restart.
- **2026-12-27 00:33:** the next start of the second game makes sense only on a renderer that answers `AGL_ACCELERATED` (gpu's
  App GLD: gpu's check with the test in the first-start document); nobody here changes the game's program (the lead,
  00:28). After the sitting and the restart, on the lead's word only: the looks, then the watcher script for the next start, on
  the lead's word. Nothing more unless the lead asks.
- **2026-12-27 03:48, the memory copy and fill (the lead's order of about 03:30; AV-8, CP-7):** `copybench` is on
  `altivec/copybench` `b58d78f` (worktree `drivers-altivec-copy`; built on the G5 in `~/osx360-build/altivec/copybench`).
  What exists:
  - Tiger's own routines on this processor (capability bits k64Bit and kCache128 without kHasAltivec, from
    `docs/threads/firmware.md`): `memcpy`/`bcopy` are the commpage's `bcopy_64` (64-bit `ld`/`std`, 64 bytes a loop,
    `dcbt`/`dcbtst`, no block clear); `bzero` is `bzero_128` (`dcbz128`, 128-byte lines). Read in xnu-792.24.17,
    `osfmk/ppc/commpage/`.
  - A `dcbz` or `dcbzl` in a user program is rewritten by XenonPE's pmap patcher (every executable user page) and
    emulated by the kernel. So the real 128-byte clear reaches a user program only through the system's `bzero`.
  - The default and `ft6` give a user program no vector unit (`hw.vectorunit` 0; the AltiVec profiles were test
    entries). So the vector candidates are timed on the G5 only.
  - Rows 142 and 143 measured scalar speed, not copies.

  Checks pass on the G5. The runner `copybench-run.sh` passed its dry run, 9 of 9 (`1f400d6`).
- **2026-12-27 04:09, the copy job, done except the G5's timing:**
  - Rows 207 (03:54), 210 (04:02) and 211 (04:06) PASS on `ft6`; records in `gpu-work/copybench/xbox-*`.
  - The deliverable `fastcopy.c`, `fastcopy.h` and `fastcopy-ppc.s` (`3ec92d5`): `ld`/`std` or `lwz`/`stw` with
    `dcbt` on the source only.
  - At 16 MiB: 1,624 against `memcpy`'s 503 MB/s aligned, 1,431 against 416 four bytes off. A `dcbtst` on the
    destination costs.
  - `RESULTS.md` (`fd55e9a`); notes in `coordination/notes/gpu.md` and `gpusys.md`.

  - The lead's message of 04:06 (it reached me at 04:10, after row 211 had run 04:06:01 to 04:07:03): stop until the
    lead writes again after 08:20, with no G5 timing and no Xbox row tonight. I stopped the G5 waiter at 04:10; it had
    timed nothing, and no copybench process is left on the G5.

- **2026-12-27 05:33, the G5's run (on the lead's message of 05:31):** final binary `76f4b094`, load 0.00, 26.6 s, all
  checks 0. There the system's AltiVec `memcpy` is the best (1,764 MB/s at 16 MiB against `fastcopy`'s 1,292), so
  `fastcopy` is for the Xenon only, where it reaches 92 % of the G5's `memcpy`. `RESULTS.md` `26e92a4`; a line added
  to the notes for `gpu` and `gpusys`. The copy job is complete.

  Next: nothing open for the copy job. Waiting for the lead. Whether `fastcopy` helps the copy into picture memory is
  for `gpu` and `gpusys` to measure.

- **2026-12-27 09:01, AltiVec to the default** (the lead, 08:48):
  - **AltiVec to the default** (`altivec/to-default` `e3d619d`), part 5 of the document, still mine and host only:
    - the G5 references for three copies at once of `avtest`, cold and yield: done 09:03 (R1 to R4 PASS);
    - later, for D1 and D3: a comparison of Apple's vector libraries on fixed inputs, on the G5 with and without
      AltiVec.
  - `platform` decides on (a) and on composing K1; nothing of it is mine. What `platform` and `firmware` need from
    me (K1 to K4, V1 to V6) is in their notes (09:05). No timing on the G5 before about 10:50 (`gpu`'s raster runs).
  - Nothing on the Xbox for this. The copy job (`altivec/copybench` `26e92a4`) is complete.
- **2026-12-27 10:47, V2 of row 224** (the lead, about 10:38): `tools/v2-xbox.sh run out/v2/l3v-1` from
  `altivec/to-default` `30d0d58`, under my claim after `platform`'s V1 and release; about 4 min, at most about 19.
  The criteria above ("V2 of queue row 224"), the `I hw.model` amendment told to the lead.
- **2026-12-27 11:05, V2 FAILED at `avtest`** (estimates `vexptefp`, `vrefp`, `vrsqrtefp`, and the self-test's
  crash entries; my criteria, not the emulator); `avmig` not run. Waiting for the lead: `avmig` alone on this boot
  (`V2_STEPS=avmig`), or V2 left failed. For any later V2: the criterion sets aside the four estimates by the
  manual's bound and `avtest`'s self-test entries, written before that run.
- **2026-12-27 11:13, V2b PASSED** (`avmig` alone on `l3v`: 3 of 3 equal, `ColdClaimed` +90,985, the counters +0).
  The estimates finding is in the document's section 6 (`207778e`). The D1 wording for the estimates is the lead's
  open point. Nothing of mine is on the Xbox's schedule; `~/osx360-altivec/v2` (6,984 KiB) stays there.
- **2026-12-27 14:15, the lead's job of 13:26**, parts 1 to 3 written:
  - the table is in `results/tiger-xbox-vecscan-2026-12-27/`;
  - the exec answer and D1 with the second S1's criteria are in sections 8 and 9 of the AltiVec document.
  Still open, for the next free desk (looks only):
  - (a) the code sections' MD5 of CoreGraphics, libGLImage and GLEngine on the Xbox against the G5's, with a copy
    and a scan of their own if they differ;
  - (b) the magic check of the 2,921 candidates;
  - (c) `sysctl hw.cpusubtype`, read myself.
  For a second S1, host work: `v2-judge.py` gets D1's estimate rule; `v2-xbox.sh` records PIDs and names the
  self-test entries. Each gets a dry run first, after the lead's word on the wording.
- **2026-12-27 14:16, the lead's message of 13:45** (it crossed my report of about 14:16): no look at the Xbox until
  `gpu` has released and the lead sends a word. So X4's three looks (the 3 files' code sections, the 2,921
  candidates, `hw.cpusubtype`) wait for that word, not for a free desk alone.
  - Nothing of Apple's was copied off the Xbox: only MD5s, a `find` listing and sizes.
  - My last look ended at 13:42:23. One more SSH try at 13:43:12, before the message, timed out with the Xbox
    already going down; nothing was read.
- **2026-12-27 14:21, the lead's decision 82** (D1's wording and the second S1's V2 and V3d stand as written in
  section 9; X4 waits for the lead's word; no look before it).
  - Point 4 is done: how the hot code decides, in `coordination/notes/platform.md` (14:21).
    - CoreGraphics follows one flag, `_CGSUseVelocityEngine`, read through its pointer by 52 functions, the blit
      and the convolver among them.
    - The flag is set from `sysctl` {CTL_HW, HW_VECTORUNIT} by number, and `hw.vectorunit` is the boot processor's
      `pfAltivec` (xnu `machine_routines.c`:549-550) [r].
    - ATS asks once in `SystemHasAltivecSupport()` (its name not read). QuickTime's test is not read.
  - **Next, host work (decision 82, point 1):**
    - `tools/v2-judge.py`'s `avtest` step gets D1's estimate rule: the manual's bound against the exact value, by
      `estcmp.py`'s arithmetic; case 2 exactly 2 elements per copy; anything else of the four fails; `vsl` and
      `vsr` set aside; the three copies byte-identical.
    - `tools/v2-xbox.sh`:
      - record each copy's PID (`$!`);
      - after `avtest`, read the new entries of `avtest.crash.log`: exactly one EXC_BAD_INSTRUCTION at
        `av_self_illegal + 0` and one EXC_BAD_ACCESS at 0x100 in `av_stubs + 256` per PID, nothing else;
      - `RefusedNotMine` +3 over `avtest`, +0 over the other steps.
    - Then dry runs in `tools/v2dry/` with planted faults: an out-of-bound estimate; a third vexptefp flush; a
      NaN mismatch; one copy unlike the others; a missing or extra self-test entry; an entry under a foreign PID;
      `RefusedNotMine` +2 and +4.
    - V2's own records must pass the new `avtest` judge.
    - Commit on `altivec/to-default`.
- **2026-12-27 14:32, decision 82 point 1 is built** (`altivec/to-default` `ce384cd`):
  - `v2-judge.py` judges `avtest` by D1 and gains a `crash` mode. `v2-xbox.sh` records the PIDs, judges the crash
    entries and checks `RefusedNotMine`.
  - V2's own `avtest` records pass the new judge. Per copy: 32,840 of 32,840 lines equal; 277 estimate elements
    differ from the G5, 275 of them case 1 and 2 case 2 (x = -127, -149).
  - Dry run 31 of 31 as designed, 13 new cases.
  - Found on the way: the old dry case `avtvsl` (`avtest:1:vsl`) never changed a line, because its sed matched
    nothing. It was counted "as designed" in the dry runs before V2 and V2b, without testing the `vsl` set-aside.
    It now changes copy 1 and fails as not byte-identical; `avtvslall` changes all three and passes.
  - **Open before a second S1** (a look, after the lead's word): the crash entry format the judge reads is Tiger's
    as remembered [i]. Check it against V2's six entries in `~/Library/Logs/CrashReporter/avtest.crash.log` on
    the Xbox, through `v2-judge.py crash`. The copy goes to the scratch folder only, never committed: it holds a
    host name and a path. An unreadable entry fails, so a wrong memory can cost a false FAIL, never a false PASS.
  - Together with X4's three looks, about 6 minutes on the Xbox.
- **2026-12-27 15:19 to 15:21, X4 and the crash format** (the lead's word of 15:16; claim 15:19:17, release 15:21:26;
  looks only on the TEST entry `ram1`, boot 14:15:30, three processors, `hw.vectorunit` 0; the screen saver ran, so
  nothing was timed). Results in `results/tiger-xbox-vecscan-2026-12-27/README.md`, "X4".
  - `hw.cpusubtype` 100, read myself.
  - **The 3 differing libraries** count the same in the 22 forms as the G5's: 465, 0 and 0. They differ only in
    `dcbz`/`dcbzl` words rewritten to primary 0: CoreGraphics 35, libGLImage 4, GLEngine 10.
  - CoreGraphics' MD5 changed between 13:37 and 15:19 with the same time. Told `platform` (15:25), [i] on how.
  - **The 2,921 candidates:** 81 are Mach-O. 47 are the project's own, with no vector words; 33 are Toast 8; 1 is
    Roxio's kext. `Toast Video Player` has 1,793 words of the 22. Toast Titanium itself is `i386` + `ppc7400`
    only: a real G4-only program on the disk.
  - **`machoindex.py` fixed:** its magic constants were negative on Python 2.3, so 0 matched. The fixed version
    finds 81; the G5's runs are unaffected (39 = 39 in `/bin`).
  - **The crash format check PASSED.** `v2-judge.py crash avtest` on V2's real six entries (bytes after 3,846 of
    the 15,660 in `avtest.crash.log`, host field and account name cut on the way) read PIDs 2517, 2518 and 2519:
    each one EXC_BAD_INSTRUCTION at `av_self_illegal + 0` and one EXC_BAD_ACCESS at 0x100 in `av_stubs + 256`.
    So the remembered format holds for these entries. The copy stays in host scratch.
  - Nothing is open of the lead's job of 13:26 and decision 82. Left on the Xbox: `~/osx360-altivec/v2` (unchanged).
- **2026-12-27 15:45, the lead's count test** (a look 15:45:09 to 15:45:13 on `r64`, boot 15:34:01, `hw.vectorunit`
  0; the desk free after gpu's release at 15:44):
  - CoreGraphics has 41 rewritten `dcbz` words: the 35 of 15:19 plus 6. Its MD5 `442f843a` equals 13:37's, so
    the count fell 41 → 35 across a restart. **Not the disk:** the reads see patched resident pages.
  - libGLImage 4 and GLEngine 10, unchanged. The control QuickTimeH264.altivec has the G5's MD5 (`b20c4f17`).
  - My 15:25 reading "the rewrites reach the disk" is withdrawn (results README, platform's notes 15:45).
  - Lesson: on a running Xenon boot, an MD5 of a mapped library says nothing about the disk. Compare code with
    the `dcbz` words masked.
- **2026-12-27 16:07, Q2 of row 232 (`l3q`) is ready** (`altivec/to-default` `44a29d2`, dry run 39 of 39).
  - The command, from `altivec/` of that branch, under altivec's claim, after platform's Q1:
    `V2_ENTRY=l3q tools/v2-xbox.sh run out/v2/l3q-1`. It freezes itself and its references into the out folder.
  - It wants `hw.vectorunit` 0, `hw.ncpu` 3 and `XenonAltiVecUnitOn` 1, so it refuses `l3t`. It runs `avmig -f`.
  - `avtest` is judged against the G5 outside the four estimates (`vsl` and `vsr` included), and its 388 estimate
    lines against `l3v`'s of 12-27, byte for byte.
  - `avmig`'s `I hw.vectorunit` line must read 0, and the other 32 lines but `S` and `I hw.model` must equal the
    G5's. That makes the row's 33. The lead is asked to confirm this wording.
  - `RefusedNotMine` is recorded, not judged: row 232 does not name it.
  - About 2 minutes on the Xbox (V2 on `l3v`: 11:02:40 to about 11:04).
- **The lead's decision 86 (read 16:07), before any run:** both wording points of Q2 are confirmed.
  - `avmig`'s `I hw.vectorunit` line must read 0 on `l3q` and is otherwise set aside; any other value fails.
  - `RefusedNotMine` is recorded, not judged. In the report give it beside V2's (+3 over `avtest`) and name any
    difference.
- **Next step** (the lead, 16:01): from 18:20 to 18:58, host and G5 only, the most valuable next piece of
  ALTIVEC-TO-DEFAULT.md (the lead's candidates: (a) the criteria before `l3q` can be proposed as a default; (b) the
  22 by real execution, if a host method exists; (c) what opening the grader to ppc7400 would need). Say which at
  18:20, commit each step, report at 18:58 in five lines.
- **2026-12-27 18:20, the pick: (a)** (one line to the lead at 18:20; the 5-hour window at 0 %).
  - The criteria that must hold before `l3q` can be proposed as a default, with numbers, before any run. They
    go into a new section 10 of `altivec/docs/ALTIVEC-TO-DEFAULT.md` on `altivec/to-default`.
  - Host and G5 only. No Xbox look in this block.
- **Next step** (18:20): write section 10 (the criteria, each with its number, its source and who measures it),
  commit and push it on `altivec/to-default`, log the commit here, report to the lead at 18:58 in five lines.
- **2026-12-27 18:24, section 10 written** (`altivec/to-default` `55f67ab`, pushed): QD0 to QD9, the criteria before
  `l3q` can be proposed as the default, with numbers, before any run.
  - **QD0 first: the gain must be named.** On `l3q` only a program that executes vector instructions without asking
    gains, and none is known: the games, CoreGraphics and ATS ask; Toast Titanium stays refused by `wrapGradeBinary`.
    Without one, I would not propose `l3q`; it stays a test entry and the base of the G4 key (the lead's (c)).
  - **Read 18:24** in xnu-792.24.17 `osfmk/ppc/lowmem_vectors.s` (GitHub's Apple mirror, through `gh api`, saved
    in a scratch folder of its own, read with `python3 -I`, never run). With the AltiVec feature set, every exception
    through `xcpCommon` does vector work that `l3t` skips: :2048-2064 on the way in, :3455-3465 on the 64-bit way
    out. So QD4 adds a system-call timer, `l3q` at most 1.05 × `l3t`.
  - QD1 to QD9 cover Q2 on 2 boots, the counters, what a program can ask, speed by medians of 3, a night of 420
    minutes under row 226's load, the owner's eye, the way back, both boot kinds, and the tested bytes.
- **Next step** (18:25): build `sccost` (QD4's system-call timer: `getppid` by `syscall()`, 3 × 1,000,000,
  `mach_absolute_time`, no vector words) on the G5 in `~/osx360-build/altivec/sccost/`, try it on the G5, commit it on
  `altivec/to-default`; report to the lead at 18:58 in five lines.
- **2026-12-27 18:28, QD4's system-call timer built** (`altivec/to-default` `6624f05`, pushed). `sccost` times `getppid`
  by `syscall()`. G5 binary `53fa9ae0`, ppc, subtype ALL, no vector word, 0 warnings.
  - On the G5: medians 1,614.4 and 1,632.1 ns a call in two starts, 1.1 % apart.
  - `tools/sccost-compare.py` judges like for like, then test ≤ 1.05 × base. Its dry run gives 13 of 13 as designed.
    Two faults in my first dry script, not in the tool: a pattern off by rounding, and awk writing decimal commas
    (now `LC_ALL=C`).
  - Not run on Tiger yet.
- **Next step** (18:28): QD0's look as a script with a dry run, host only, no look now. It counts EXC_BAD_INSTRUCTION
  entries in the Xbox's crash reports by process, date and frame 0, and cuts the account name and host on the Xbox
  before anything is copied. Commit it on `altivec/to-default`. Report to the lead at 18:58 in five lines.
- **2026-12-27 18:31, QD0's look built** (`altivec/to-default` `dac18ba`, pushed; not run on the Xbox).
  - `tools/qd0-look.sh OUT` runs `tools/qd0-remote.sh` on the Xbox, reading only. The cuts happen there: no
    `Host Name:` line; `/Users/<name>`, `/var/root` and each account name in `/Users` become `U`.
  - `tools/qd0-parse.py` then prints only parsed fields for each EXC_BAD_INSTRUCTION entry, plus counts and totals.
  - Dry run 16 of 16 as designed.
  - On V2's six real entries: 6 entries, 3 EXC_BAD_INSTRUCTION, 0 unread. One fault was found that way: Tiger writes
    `Code[0]:` and `Code[1]:`, not `Codes:`, for this exception. Fixed before the commit.
- **Next step** (18:32): QD0's G5 half.
  - The parser also prints frame 0's image path from the report's binary images.
  - A G5 tool reads the word at symbol + offset in the G5's copy of that file and says whether it is a vector
    word.
  - Commit; report to the lead at 18:58 in five lines.
- **2026-12-27 18:33, QD0's G5 half built** (`altivec/to-default` `2ceb361`, pushed).
  - `qd0-parse.py`'s `E` lines carry frame 0's image path. `tools/qd0-g5word.py` reads the word at symbol + offset
    in the G5's Tiger and says TRAP22, vector or scalar.
  - Tried on the G5: CoreGraphics' `_layer_blit_stack_scanline_altivec + 1724` is `vmhraddshs` (TRAP22), `+ 0` is
    scalar, and both an offset past the function and an unknown symbol fail. One fault in the saved-output mode
    (argument count) was fixed before the commit.
  - Both dry runs again: QD0 16 of 16, `sccost` 13 of 13. No disassembly committed (it stays in the G5 folder
    `sccost/cg-blit.txt` and in scratch).
- **Next step** (18:34, for after the 18:58 report; each on the lead's word):
  1. QD0's look on an `l3t` boot with the desk free: `tools/qd0-look.sh out/qd0/l3t-1` from `altivec/` of
     `altivec/to-default` `2ceb361`. Match the dates to the desk log's boots, and read each `l3t` entry's word with
     `qd0-g5word.py`.
  2. `sccost` on Tiger once, as a try: copy it to `~/osx360-altivec/sccost/` and run it on the `l3t` boot.
  3. Q2 on `l3q` in row 232's sitting, as already logged.
- **2026-12-27 18:45 to 18:47, the name rule** (the lead's message of 18:45: in committed files, file names, branch
  names and commit messages only "the second game", since 12-26):
  - **The successor branch:** `altivec/second-game-survey` was pushed at the old survey branch's tip `b2a00392`.
    Nothing was added, and the old branch was not deleted, renamed or rewritten: that is the owner's decision. Further
    survey work goes on the successor only.
  - **Fixed by new commits, history untouched:** `ALTIVEC-TO-DEFAULT.md`, 4 lines (`to-default` `ca45bd0`; two of
    them I wrote today in section 10), and this log, 16 lines (`28b8545`).
  - **Left as they are:**
    - `altivec/copybench`: 2 files. One line is a comment; the other is the run script's working pattern for the
      game's process. A name-free form needs that pattern outside the repository.
    - The survey branch and its successor: 3 files, and 3 file names.
    - 12 published commit messages.
- **Next step** (18:47): the 18:58 report. Then, on the lead's word, reword the successor's two documents and
  rename its files by role. The watcher script and copybench's pattern need the game's process name from outside
  the repository (an environment variable or a file outside git); that is the lead's call.
- **2026-12-27 18:48, the owner's words of 18:45:31** (desk log; the lead, 18:46): "If a thread has finished he can
  continue to work, The tokens can be burned for progress." The 55 % stop is lifted. Host and G5 work goes on until
  the 5-hour window passes 65 %; the rest is for tonight's boots (row 232's Q2). The 18:58 report was sent at 18:48.
- **Next step** (18:48): (c), what opening XenonPE's grader to `ppc7400` would need, using the one G4-only program on
  the Xbox. On the G5, from the copies in `vecscan/x27/x4/cand/`: the slices of each Toast file, and in their
  `ppc7400` code the count of every vector form, plus `dcba`, `dcbz`, `dcbzl`, the `dst` family and VRSAVE.
  Match these against the census's forms (150 work, 22 trap, 3 differ). Write it as section 11 of
  ALTIVEC-TO-DEFAULT.md, commit, and send the lead one line. Then (b).
- **2026-12-27 18:51, (c) done** (`altivec/to-default` `28fc022`, ALTIVEC-TO-DEFAULT.md section 11; one line to the lead
  18:51). Toast Titanium's `ppc7400` code has 1,359,064 words.
  - 17 vector words in 5 forms (`lvx` 6, `stvx` 6, `vavgub` 3, `vxor` 1, `vperm` 1), none of the 22; all 5 work by the
    census.
  - VRSAVE 3 reads and 6 writes; no `dcba`, `dcbz` or `dst`. The 11,993 words `otool` does not decode are data.
  - `FileList::Read` clears a structure with `vxor` and `stvx` without asking, so a G4 key needs `l3q`'s
    `pfAltivec` and is never used alone.
  - Counts in the G5 folder `vecscan/c11/`, with the disassembly; neither is committed.
- **2026-12-27 18:52, (b), the 22 by real execution: no host method ready** [m]. On the G5, Leopard has `acid` and
  `shark` but no `amber` (CHUD's instruction tracer). The Tiger volume has no developer tools, and getting them
  would be a download.
  - Shark's time profile on Leopard would give the time share of vector functions in Leopard's CoreGraphics: a
    proxy only, not Tiger's code.
  - The only direct measure is `platform`'s per-form counters (`XenonAltiVecForms`, 0.0.5d32) on an entry that
    announces the unit. `l3v` ran 0.0.5d31, without them, and `l3q` hides the unit, so Tiger's code takes no vector
    path there. That would need a sitting of its own: the lead's call.
- **Stopped host work at 18:52:** the 5-hour window was at 61 % at 18:51 (32 % at 18:33), the 65 % line is near, and
  the rest is for tonight.
- **Next step** (18:52): tonight, row 232's Q2 on `l3q` under my claim after platform's Q1:
  `V2_ENTRY=l3q tools/v2-xbox.sh run out/v2/l3q-1` (`altivec/to-default`; the script unchanged since `44a29d2`).
  Then, on the lead's word: QD0's look on an `l3t` boot (`tools/qd0-look.sh`), and `sccost` on Tiger once.
- **2026-12-27 18:54, copybench name-free** (the lead's call of 18:50; `altivec/copybench` `64d09ef`, pushed).
  - `copybench-run.sh` takes the second game's process pattern from `COPYBENCH_GAME_PAT`. It must be set (by the run
    sheet, or a local file outside git), or the script stops before any SSH call.
  - The dry run uses a neutral name and passes 10 of 10. The new case c10, with no pattern, stops with 0 SSH calls.
- **The counts over my 17 branches now:** files 3, file names 3, commit messages 12. The 3 files are the same ones
  on the old survey branch and its successor. On the lead's word, the successor's two documents can be reworded and
  renamed by role, and its watcher script can take the game's names from a variable, as copybench now does.
- **Row 232 (the lead, 18:50):** I agreed to take it out of tonight unless the owner wants Toast Titanium, because
  the only known gain needs a G4 key that is not built. My Q2 script stays ready.
- **2026-12-27 18:57, the successor branch name-free** (the lead's word; `altivec/second-game-survey` `04927f6`,
  pushed; worktree `drivers-altivec-survey2`).
  - The two documents are renamed by role (`SECOND-GAME-SURVEY.md`, `SECOND-GAME-FIRST-START.md`) and reworded
    (6 and 13 lines; no line added or lost).
  - The watcher is now `second-game-watch.sh`. `KW_GAME` and the new `KW_PROC` must be set for a run, or it stops
    before any SSH call.
  - Dry run against the old script's: the same 14 event lines (names and times mapped) and 12 samples. Without the
    variables it refuses (rc 1).
  - **Counts now over my 17 branches:** files 3, file names 3, both only on the old survey branch (left as it is,
    the owner's decision); commit messages 12. The successor's tip: 0 and 0.
- **Next step** (18:57, the lead): rest until row 232 or the owner calls; row 232 is out of tonight. Ready: Q2 for
  `l3q` (`altivec/to-default`, `V2_ENTRY=l3q tools/v2-xbox.sh`); QD0's look and `sccost` on the lead's word. A run of
  the watcher sets `KW_GAME` and `KW_PROC` from the run sheet.
