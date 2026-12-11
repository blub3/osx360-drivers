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

## 2026-12-07: the census for step A (branch `altivec/census-chain`, from `altivec/census` `2db450b`)

The lead, 10:36, passing on `platform`'s four requests (its plan, "Additions",
`platform/sc1-sensors` `5918639`; its code `platform/av5-emulate` `c001f65`):
(1) a census build that chains to XenonPlatform's AltiVec hook, (2) the
executions of each of the 22 in one full run, (3) a kernel cost group, (4)
AV-1's program for step B. Host lane only.

**Read before the design (10:36 to 10:38):** XenonPE installs
`xenon_av_hook(int trapno, void *ssp, unsigned int dsisr, unsigned long long
dar)` in `perfTrapHook` (`XenonPE_Patcher.cpp:420-451`) and publishes its
address as the property `XenonAltiVecHookFunction` of the platform expert,
**but only in `serializeProperties`** (`:453-472`, `:546`): the property
exists only after something has read XenonPE's registry entry (ioreg).
`IOService::getPlatform()` and `kOSBooleanTrue` are imported by kexts of the
booting `XRF1.MKE` (its 8 kexts, 1,516 imports; G5
`~/osx360-build/altivec/mkext/booting-imports.txt`).

**Design.**
- Plist key `AVCensusChain` (boolean). At start: `perfTrapHook` 0 → as today
  (nothing earlier to call). Not 0 → accepted only if the key is true and
  the word equals `getPlatform()`'s `XenonAltiVecHookFunction`; otherwise
  refused as today ("perfTrapHook is in use").
- The census's hook (`dar` now `unsigned long long`, as `trap.c` and
  XenonPE): a trap that is not its probe → the earlier hook, or failure if
  none. Its own probe → the earlier hook first; success = "emulated" (the
  earlier hook stepped SRR0); failure → caught as today (SRR0 + 4,
  "trap"). Disarm writes the earlier word back, not 0.
- Records: a fifth outcome 4 "emulated" (trap number and SRR1 kept); phase
  B runs on words that ran or were emulated in A.
- The cost group: plist key `AVCensusCost` = N; `vaddshs` and `vmsumshs`, N
  each, 8 words per window with interrupts off, timebase per window; the
  load stops the group if a window exceeds 1 ms. Properties: ticks of each
  word, the longest window, the count of words emulated and caught.
- The run step reads XenonPE's `XenonAltiVec*` properties before and after
  each load (`ioreg -w0 -c XenonPE`), which also makes XenonPE publish
  `XenonAltiVecHookFunction`.

### Criteria (written 10:39, before any build or run)

- **CC1** Built from clean on the G5. K1: today's 355 imports plus at most
  `__ZN9IOService11getPlatformEv` and `_kOSBooleanTrue`, both in the booting
  mkext's list; nothing else new. K2 and K4 as before.
- **CC2 Without the key, as today:** the twin's output for the 13 loads is
  byte-identical to `census/results/g5-twin-groups.txt`'s records.
- **CC3 The chain in the core (twin, emulation simulated for the 22 words of
  G08):** 175 of 175 words; the 22 "emulated" with all 4 B sets equal to the
  G5's (the G5 ran them); every other record identical to CC2's. The
  executions per word are counted: expected 6 for each of the 22 (A in G08,
  A in G12, B 4 sets in G12), 132 in all.
- **CC4 A refusal ends in a record:** (a) twin, one of the 22 refused by the
  simulated hook → "trap", B not run for it, nothing else changed; (b) the
  census's hook function on the host with a fake save area and fake earlier
  hooks, every case: not armed → forwarded; another address → forwarded;
  its probe, earlier hook succeeds → emulated, SRR0 left to the earlier hook;
  earlier hook fails → caught, SRR0 + 4; no earlier hook → caught; and disarm
  writes the earlier word back.
- **CC5 Cost group on the G5 (twin, user mode, nothing traps):** N = 10,000,
  windows of 8 words; the longest window printed in µs (from the G5's
  timebase); the code path is the kext's.
- **CC6 AV-1's program for step B:** built for 10.4 from clean; prints the
  commpage capabilities word (one line, a comment, so the result lines are
  unchanged); on the G5 the result lines equal `reference/g5.txt`; the lines
  of `vsl`, `vsr` and `vlogefp` that may differ (undefined shift counts,
  estimates) counted.

**Two amendments (10:50, still before any build or run).** (1) CC1 allows a
third new import, `_absolutetime_to_nanoseconds` (the cost group's
nanoseconds; PowerPC's absolute time is the timebase). It is in the booting
mkext's list too. (2) The hook word is now written by `census_hook.c` itself
(`cs_hook_set` puts the census's hook in, `cs_hook_clear` puts the earlier
word back), so CC4b tests the write-back on the host as well; `AVCensus.cpp`
keeps only the interrupts, the barriers and MSR[VEC]. On the Xbox the run
step reads XenonPE's `XenonAltiVecHookWord` after each load: it must equal
`XenonAltiVecHookFunction` again (**CC4c**, sitting only).

### Results on the host (10:50 to 10:53; G5 load 0.13 to 0.19 before each build)

`tools/g5-census-chain.sh`: two builds from clean in `~/osx360-build/altivec/chain-tree` (census-tree, the folder that was staged, untouched), key false (13 loads) and key true with `COST=10000` (14 loads); the twin of the second build with emulation simulated; `tools/census-chain-check.py` on the PC. Records: `census/results/chain-host-2026-12-07/`.

- First try, 10:50: did not compile (`AVCensus.cpp`: the SDK's `kern/clock.h` wraps `absolutetime_to_nanoseconds` in a macro that takes an `AbsoluteTime`; `getPlatform()` returns `IOPlatformExpert *`, whose header was missing). Fixed (a union for the `AbsoluteTime`, `IOPlatformExpert.h`), built again from clean, 10:51.
- The checker's first two verdicts on CC1 were FAIL by its own fault: it wanted K3 = 0, but the census of 09:21 already had the same two reserved vtable slots (`census/results/g5-build.txt`), and it counted "K2 pass" in make's echo of the recipe as well. Both fixed in the checker; the build was not changed.

| | Result |
| --- | --- |
| CC1 | **pass.** 358 imports: the 355 of 09:21 plus `__ZN9IOService11getPlatformEv`, `_absolutetime_to_nanoseconds`, `_kOSBooleanTrue`, each in the booting mkext's list; none gone. K3: the same two as before. The executable of the key-off and key-on builds is byte-identical (the key is only in the plist). K2 pass, K4 pass (13 and 14 bundles) |
| CC2 | **pass.** The twin's 13 loads, merged: byte-identical to `census/results/g5-twin-groups.txt`, from both builds |
| CC3 | **pass.** Emulation simulated for 83 to 104 (G08): table emulated 22, works 153; the 22 emulated in A and in all 4 B sets, equal to the G5; every other record identical to CC2. **Executions per word: 6 for each of the 22, 132 in all** (A in G08, A in G12, B sets 0 to 3 in G12) |
| CC4a | **pass.** Word 88 (`vmsumshs`) refused by the simulated hook: A record "trap" 0x1C, its 4 B records "notrun", every other record as in CC3; executed twice |
| CC4b | **pass.** `hooktest`: 12 cases, bad=0, the hook word after every arm and disarm included |
| CC5 | **pass** (the code path only). G13 on the G5 twin, n 10,000, 1,250 windows of 8 each: `vaddshs` 8.5 ns per word, `vmsumshs` 8.3 ns, longest window 2.5 µs (limit 1,000 µs). The G5's timebase is 33.33 MHz (one tick 30 ns, about one window), so these say only that the group runs; on the Xbox `vmsumshs` traps and the difference is the cost. The interrupts are off a few instructions longer than the timed part (setting and clearing the hook) |
| CC6 | **pass.** AV-1's program built from clean (B1 to B4, R1 to R4, P2 to P4 pass); against `reference/g5.txt`: 33,130 lines compared, 0 differences; the file differs only by the new comment line `# commpage capabilities=0x38020f13 kHasAltivec=1` (G5). Lines the three can touch (`tools/av1-maydiffer.py`): `vsl` 0 of 97, `vsr` 0 of 97 (AV-1's vB inputs have one shift count in every byte), `vlogefp` 86 of 97 (an element is an estimate), and 10 more whose only fixed results are QNaN (the manual's table, p. 6-69, gives no bits). 86 of avcheck's 33,119 result lines in all; avcompare counts a `vlogefp` line within twice the bound as "estimate differs", not as a difference. How many do differ, and the Xenon's capabilities word, only the Xbox shows |

Not tested here: anything on Tiger's kernel (no link check: the Xbox is not
this thread's today), XenonPE's real hook (the chain is simulated in the
twin and in `hooktest`), the Xenon's cost.

The lead, 11:17: accepted as built; `platform` now publishes
`XenonAltiVecHookFunction` at install too (`729faaa`), so the registry read
before each load is a check, no longer a need.

## 2026-12-07: B0, VRSAVE in user mode (branch `altivec/b0-vrsave`, from `altivec/census-chain` `e2ba763`)

The lead, 11:17 (from `platform`'s note of 11:12): under step B the
commpage's `bcopy_970`, `memset_g5` and `bigcopy_970` read and write
VRSAVE (SPR 256) **in user mode**, and SPR 256 is not among the census's
175 words. If the Xenon refuses it, every process that copies memory dies.
A user program decides it before B goes into a sitting. The branch starts
from my last branch, not `main`, so that this log goes on where it stands.

**Reading (11:17 to 11:19; xnu-792.24.17 `osfmk/ppc/commpage/`, read from
GitHub's `apple-oss-distributions/xnu` to the screen, nothing saved).** The
user-mode words of the three routines, by mnemonic:
- vector: `lvx`, `lvxl`, `stvx`, `stvxl`, `lvsl`, `vperm`, `vor`. All
  seven are "works" in the census (indices 4, 5, 10, 12, 16, 63, 111),
  measured in supervisor mode; under B they run in user mode. The decode
  is the same, but user mode was not measured.
- VRSAVE: `mfspr rv,vrsave` and `mtspr vrsave,…`, in all three. **The only
  words outside the census that today's commpage does not already run.**
- cache: `dcbt` and `dcbtst` (plain form, `dcbt 0,rs`, `dcbt c256,rs`),
  `dcbzl`/`dcbz128` (`memset_g5`, `bigcopy_970`). Today's `bcopy_64` has
  `dcbt`/`dcbtst`, and today's `bzero_128` has `dcbz128`.
- 64-bit integer: `ld`, `ldu`, `std`, `stdu`, `cmpd`. Today's `bcopy_64`
  (26 `ld`, 26 `std`, 4 `ldu`, 4 `stdu`) and `memset_64` have them.
- No privileged word: no `mfmsr`, `mtmsr(d)`, and no other SPR.
- "Today's commpage runs them" holds only if the Xbox's capabilities word
  selects `bcopy_64` (`k64Bit`, without `kHasAltivec`) and `bzero_128`
  (`kCache128`, `k64Bit`). The probe prints that word on the Xbox. Bits
  are from `osfmk/ppc/cpu_capabilities.h:41-62`. The G5 shows `0x38020f13`:
  kHasAltivec, k64Bit, kCache128, the stream bits, TLS, 2 processors,
  GraphicsOps, Stfiwx, Fsqrt.

**The probe** (`b0/vrsave.c`, `b0/vrsave_stubs.s`): `mfspr r3,256` and
`mtspr 256,r3`, each alone in a stub. Seven steps run before anything is
printed: read the start value; write `0xA5C3F00F`, read back; write
`0x5A3C0FF0`, read back; write the start value back, read back. A signal
inside a step (SIGILL, SIGTRAP, SIGBUS, SIGSEGV, SIGFPE) is caught by a
`SA_SIGINFO` handler, recorded with the step, the word, `si_code` and
`si_addr`, and the next step runs. `alarm(10)` ends a hang. Exit 0 works,
2 a SIGILL or a value not kept, 3 another signal.

### Criteria (written 11:20, before any build or run)

- **V1 Build** (G5, from clean, `-arch ppc`, 10.4 SDK, 10.4 target): `otool`
  shows the two stubs as `mfspr r3,256` (or `mfvrsave`) and `mtspr 256,r3`.
  The program prints their words from memory: `0x7C6042A6` and
  `0x7C6043A6` (platform's words, assembled on the G5).
- **V2 G5 reference:** three runs, each exit 0, no signal; patterns 1 and 2
  and the start value read back equal; the three outputs identical.
- **V3 The Xbox run, the frame:** the desk claimed by `altivec` (not
  quiet); the desk log's last lines read; `desk.sh state` before and after
  names the same boot (`rfsen`, 11:12:07). The program runs once, as the
  normal user (no `sudo`), from `~/osx360-altivec/b0/`.
- **V4 The Xbox result is one of three, each a result, not a stop:**
  (a) **works**: exit 0, no signal, both patterns and the start value read
  back; (b) **traps**: exit 2, SIGILL caught at a step of `mfspr` and/or
  `mtspr`, recorded with `si_code` and `si_addr`; (c) **not kept**: exit
  2, no signal, a read back differs (logged with the values). (b) or (c)
  means B cannot go into a sitting as planned.
- **V5 Stop** (nothing more is run; desk note; the lead told): exit 3 (a
  signal other than SIGILL), exit 4, death by any signal (SIGALRM
  included), no `end` line, or SSH not answering afterwards.
- **V6 After:** `desk.sh state` the same boot, nothing loaded by hand, and
  the Xbox released: "left: nothing; files in ~/osx360-altivec/b0/".

### Results (11:20 to 11:22)

Records: `b0/results-2026-12-07/` (G5 build and run, the Xbox's run and
frame, without the user's name).

- **V1 pass** (G5, 11:20, load 0.63). First build with `gcc-4.2`: `-Werror`
  stopped it, because the step counter could be clobbered by `siglongjmp`
  (it is static now). It also linked `libgcc_s`. Rebuilt with AV-1's flags
  (`gcc-4.0 -mcpu=750 -force_cpusubtype_ALL -static-libgcc`): cpusubtype
  ALL, libSystem only, in `vrsave.o` 0 vector or float words and 0 SPR words
  other than lr/ctr/xer. `otool`: `mfspr r3,VRsave`, `mtspr VRsave,r3`;
  the program reads `0x7C6042A6`, `0x7C6043A6`. Binary MD5 `04b16153…`.
- **V2 pass** (G5): three runs, exit 0, outputs identical (`57f15c64…`).
  Start value `0x00000000`; both patterns and the start value read back.
  Commpage `0x38020f13`.
- **V3 pass** (Xbox): claimed 11:21:29 (not quiet) after reading the desk
  log. Boot 11:12:07 `rfsen`, one processor, nothing loaded by hand, before
  and after. The copy's MD5 equals the build. Run as the normal user, no
  `sudo`, 11:21:43.
- **V4 result (c), "not kept":** exit 2, **no signal**, `end steps=7`.
  `mfspr r3,256` and `mtspr 256,r3` both run in user mode, but every read
  is `0x00000000`: the start value, after `0xA5C3F00F` and after
  `0x5A3C0FF0`. So VRSAVE keeps no value in user mode on today's boot. The
  Xbox's commpage is `0x00060812` (k64Bit, kCache128, TLS, ncpus 6; no
  AltiVec, no stream bits). So today's commpage runs `bcopy_64` and
  `bzero_128`, as the reading assumed. `hw.optional.altivec` does not
  exist on Tiger (-1); `kern.osrelease` printed "?" (the sysctl failed;
  why is not known).
- **V5:** nothing of it. **V6 pass:** the same boot after, released 11:22:08
  ("left: nothing loaded, nothing changed …; the probe's files in
  ~/osx360-altivec/b0/").

**What the 0 can be (reading, 11:22, xnu-792.24.17 `osfmk/ppc/`).** Today
(featAltivec off) the exception entry stores 0 into `savevrsave` without
reading VRSAVE ("li r19,0 ; Assume no Altivec", `lowmem_vectors.s:2037`,
`:2048`, `:2064`). Every exception exit writes that back ("noavec2s: mtspr
vrsave,r27", `:3455`, `:3465`). So any exception between a write and its
read gives 0. Two readings, which this run cannot tell apart:
- **H1:** the Xenon keeps no user write to SPR 256 (or reads it as 0 in
  user mode).
- **H2:** the user `mtspr` enters the kernel (an exception that Tiger
  returns from without a signal), and the exit writes 0.

Why it matters for B: Tiger's context switch trusts VRSAVE ("Check VRSave
to see if we really need to save anything", `cswtch.s:1396`; "The VRSave
was 0, so there is nothing to save", `:1435`; `vr_store` "according to
vrsave", `:1455`). Under H1, a process in `bcopy_970` would lose its vector
registers at a switch: silent corruption, not a SIGILL. Under H2 with
MSR[VEC] on for the thread (as B would have it), it may simply work.
Neither is measured. A timebase read around each step, as a user program
on today's kernel, would show a trap (microseconds rather than
nanoseconds) and tell H2 from H1. That is a second run, the lead's to
order. Whether VRSAVE keeps a value with MSR[VEC] on, or in supervisor
mode, only a run under B (or a kext) shows.


## 2026-12-07: B0b, VRSAVE timed (the lead, 11:26: "B0b: yes", on B0's terms)

The lead's three additions: (1) rule out H3, an exception between the write
and the read (a system call, a fault, a timer interrupt), which today
clears VRSAVE on the way out whatever the register does. So the write, the
read back and the timebase reads are consecutive instructions in one stub,
repeated some thousand times. (2) Read what xnu does with `mfspr`/`mtspr`
256 on a machine it believes has no AltiVec (the lead's memory: `Emulate.s`).
(3) The cost and risk of a supervisor-mode census group; build it only on
the lead's word.

**Reading (11:27 to 11:29, xnu-792.24.17 `osfmk/ppc/`, on GitHub, to the
screen).** The lead's memory does not hold for this version: no file
handles VRSAVE for a machine without AltiVec.
- `Emulate.s:66-67`: on a 64-bit CPU it jumps to `Emulate64` at once. Its
  32-bit path handles only `lhbrx`, `lwbrx`, `sthbrx`, `stwbrx`, `dcbz`,
  `lswx`, `stswx`, `stswi` and `lswi` (`:95-126`).
- `Emulate64.s:54-60`: of the illegal instructions it emulates only `dcba`
  (ignored) and `mcrxr`.
- A VMX-unavailable exception on a CPU without AltiVec becomes a program
  exception, "invalid instruction" (`lowmem_vectors.s:3021-3025`). A
  program exception not emulated becomes EXC_BAD_INSTRUCTION
  (`trap.c:509-529`), that is SIGILL.
- So by reading, a trap of the user `mtspr` today would have given SIGILL,
  which B0 did not see. H2 needs a path these files do not show (the
  Xenon's own, or something outside xnu). **Not known; B0b measures it.**

**The program** (`b0/b0b.c`, `b0/b0b_stubs.s`). One stub: a sentinel
`0x13579BDF` into r7, then `mftb`, `mtspr 256,r3`, `mftb`, `mfspr r7,256`,
`mftb` as consecutive instructions, then the stores. The record is touched
before the timed part, and nothing is called in between. A control stub has
the same layout, with `mr` in place of the two SPR words. Both run N =
4,000 times, interleaved, with a different pattern each time. VRSAVE is
restored at the end. A kernel round trip, `getppid()`, is timed 200 times
for scale. The output gives readback counts (equal, 0, the sentinel, which
means rD was not written, other), tick distributions (min, median, 99th
percentile, max, buckets) and the records of interest.

### Criteria (written 11:29, before any build or run)

- **W1 Build:** G5, from clean, AV-1's flags, libSystem only. `otool` shows
  the probe stub as `mftb`, `mtspr VRsave`, `mftb`, `mfspr VRsave`, `mftb`
  in a row, and the control with `mr`. No vector, float or other SPR word
  in `b0b.o`.
- **W2 G5 reference:** a run finishes (exit 0, `end n=4000`). The probe's
  readback equals its pattern in 4,000 of 4,000 (the G5's kernel keeps
  VRSAVE across exceptions). The median `mtspr` and `mfspr` ticks are
  within 5 of the control's.
- **W3 Frame:** as V3. The desk is read before the claim (the lead uses it
  for some minutes now), claimed only when free, one run as the normal
  user, no `sudo`.
- **W4 The Xbox's verdict, by the numbers:**
  - **H1** (the Xenon keeps no user VRSAVE): the probe's readback is 0 (or
    the sentinel) in at least 3,960 of 4,000. Its median `mtspr` and
    `mfspr` ticks are within 5 of the control's, and below half the
    `getppid` median: no trap.
  - **H2** (a silent trap): the median `mtspr` (or `mfspr`) is at least
    half the `getppid` median.
  - **H3** (exceptions clear it): the readback equals the pattern in at
    least 3,960 of 4,000; the misses lie only in long windows.
  - Anything else is written down as it is, with no verdict.
- **W5 Stop:** exit 3, death by a signal (SIGALRM after 30 s included), no
  `end` line, or SSH not answering afterwards.
- **W6 After:** the same boot, nothing loaded, released with what is left.


### Results (11:29 to 11:31)

Records: `b0/results-2026-12-07/b0b-*`.

- **W1 pass** (G5, 11:29, load 0.49): `otool` shows the probe stub as `mftb
  r5`, `mtspr VRsave,r3`, `mftb r6`, `mfspr r7,VRsave`, `mftb r8` in a row,
  and the control as the same stub with `or` (`mr`). Words `7CAC42E6
  7C6043A6 7CCC42E6 7CE042A6 7D0C42E6`. In `b0b.o`: 0 vector or float
  words, 0 SPR words other than lr/ctr/xer. libSystem only. Binary MD5
  `f7d904a5…`.
- **W2 pass** (G5, three runs): the probe reads back its pattern 4,000 of
  4,000 each time. Median `mtspr` and `mfspr` 0 ticks, the control the
  same. `getppid` median 52 to 53 ticks (33.33 MHz, about 1.6 µs).
- **W3 pass:** the desk read at 11:29:56 (the lead's claim of 11:26 was
  released), claimed then, not quiet. Boot 11:12:07 `rfsen`, before and
  after. The copy's MD5 equals the build. One run as the normal user, no
  `sudo`, 11:30:02.
- **W4: H3.** Exit 0, `end n=4000`, no signal. **The probe reads back its
  pattern 4,000 of 4,000** (0 zeros, 0 sentinels, 0 others). Ticks at 50
  MHz (`mach_timebase_info` 1000000000/50000000, 20 ns per tick; Tiger has
  no `hw.tbfrequency`):

  | | median | 99th | max |
  | --- | ---: | ---: | ---: |
  | control `mr` 1 | 1 | 2 | 2 |
  | control `mr` 2 | 1 | 2 | 2 |
  | `mtspr 256` | 1 | 2 | 2 |
  | `mfspr 256` | 2 | 3 | 3 |
  | `getppid()` | 151 | 162 | 531 |

  No trap (a kernel round trip costs about 150 ticks, 3 µs). No interrupt
  fell into any of the 4,000 windows (max 3 ticks). **The Xenon's VRSAVE
  is a real register in user mode (with MSR[VEC] off): it keeps what is
  written.**
- **W5:** nothing of it. **W6 pass:** the same boot after; released 11:30:30
  ("left: nothing loaded, nothing changed …; the probes' files in
  ~/osx360-altivec/b0/").

**B0's zeros explained (reading, 11:30, Libc-391, Tiger's line;
`ppc/sys/setjmp.s:53-69`).** `sigsetjmp(env, 1)` falls through to
`setjmp`, which calls `sigprocmask` ("make a syscall to get mask"). B0
called it before every step, so a system call sat between each write and
its read. Its exit wrote VRSAVE := 0, because today's kernel stores 0 at
entry with featAltivec off (`lowmem_vectors.s:2037`, `:2064`, `:3465`).
B0 was H3, as the lead suspected. Whether 10.4.11's Libc is exactly 391
was not checked; the measurement does not depend on it.

**What it means for B.** Under B (featAltivec on) the exception entry
reads VRSAVE in supervisor mode (`mfspr r19,vrsave`, `lowmem_vectors.s:2052`)
and the exit writes it back (`:3274`, `:3465`), so a user value survives
exceptions. The context switch saves by it (`cswtch.s:1396`, `:1435`,
`:1455`). VRSAVE is therefore no reason to keep B out. Not measured: a
**supervisor** `mfspr 256` (today's kernel does not run it, `:2048` skips it
with featAltivec off), and VRSAVE with MSR[VEC] on.

**The lead's point 3, a supervisor census group (not built; the lead's
word).**
- What it would answer: does `mfspr 256` run in supervisor mode, and does
  VRSAVE keep a value there, with MSR[VEC] off and on. Under B, Tiger runs
  that `mfspr` at every exception entry, in the low-level vector code where
  no hook can catch it. So this is the one word B depends on that nothing
  has run yet.
- What it costs: host work about 45 minutes: four stub words (`mtspr`,
  `mfspr` with VEC off and on), a record, the decoder, the twin on the G5.
  The executable would be its own (G14, the same source with a build flag),
  so G00 to G13 stay byte-identical. In the sitting: one more `kextload`
  after G13, about 10 s, no restart.
- What it risks: the same as any census word. The words run in supervisor
  mode with interrupts off and the census's hook armed, so a refused
  `mfspr` is caught (XenonPE refuses opcode 31 as "not mine") and ends in
  a "trap" record, not a panic. A supervisor `mtspr 256` runs today at
  every exception exit (`:3465`), so it adds nothing new.


## 2026-12-07: G14, VRSAVE in supervisor mode (branch `altivec/census-g14`, from `altivec/b0-vrsave` `c63b0f5`)

The lead, 11:33: "G14: yes, build it". Under B, Tiger reads VRSAVE in
supervisor mode at every exception entry (`lowmem_vectors.s:2052`), where
nothing can catch a refusal. The group runs `mtspr`/`mfspr 256` in
supervisor mode with MSR[VEC] off and on, interrupts off, and the hook
armed. Its executable is its own, so G00 to G13 stay byte-identical. It
must not hold up step A: it runs by hand under my claim, on `avemu` after A6
or on the sitting's last boot after `gpu`'s release, never before `gpu`'s
run on the default's boot.

**Staged at 11:34 to 11:39** (a look, desk notes 11:34 and 11:39). The 14
bundles of `e2ba763` (source equal on the G5, executable `788fd167…`, key
true) are in `~/osx360-altivec/chain-r`, root:wheel, none writable by group
or others, all valid by `kextload -n -t`, `-n -s` exit 0 for g00 and g12,
nothing loaded. AV-1's program (`avtest` `1c5f72a2…`, `e2ba763`'s
source) is in `~/osx360-altivec/av1`. `census-sitting.sh` now takes
`CENSUS_OUT` and `CENSUS_RDIR`; the census of 09:21 stays in `census-r`.

**Design.** A build flag `CS_G14` (`make VRSAVE=1`) makes a second
executable, `AVCensus-g14`, from the same sources plus `census_vr.c` and
`vrstubs.s`: `cs_vr_w` (`mtspr 256,r3; blr`) and `cs_vr_r` (`mfspr
r3,256; blr`; r3 enters as a sentinel, so a caught read shows it). For VEC
off, then VEC on, with interrupts off for the whole sequence of 7 steps:
read the start value, write `0xA5C3F00F`, read, write `0x5A3C0FF0`, read,
write the start value back, read. Each word is armed alone, so a trap names
its step. The hook word goes in and out as in G00 to G13. Records: 14 × 32
bytes, `CensusVRSave`; state "vrsave done". G14's plist is the template's,
with count 0 and cost 0.

### Criteria (written 11:40, before any code is built)

- **G1 G00 to G13 untouched:** the default build (`VRSAVE=0`) gives the
  executable `788fd167…` again, byte for byte.
- **G2 Build:** from clean on the G5 with `VRSAVE=1`. `AVCensus-g14` has
  the same imports as `AVCensus` (no new one). K2 (no vector or float word
  in the C and C++ parts, G14's included) and K4 (G00 to G13 one
  executable; g14 holds `AVCensus-g14`) pass.
- **G3 Host:** the twin runs G14's code path on the G5 in user mode
  (VRSAVE works there, B0b): both VEC states "works". A refusal planted in
  the twin ends in a "trap" record, never anything else. CC1 to CC5 still
  pass.
- **G4 On the Xbox, later, by hand** (not run now): the verdict per VEC
  state is "works" (every read equals what was written), "traps" (a
  step's word caught by the census, trap number and SRR1 kept), or "not
  kept". Stop: anything other than a record (no answer, a panic, the state
  not "vrsave done"); the state is written to a log first.

### Results on the host (11:42 to 11:47; G5 load 0.23 to 0.29 before each build)

`tools/g5-census-chain.sh` with `VRSAVE=1`, `CHAIN_G5DIR=chain14-tree` (the
staged `chain-tree` stays as it was) and `CHAIN_STAGED` set to the staged
build's `out/census-chain`. Both builds from clean. Files:
`census/results/g14-host-2026-12-07/`.

- **G1 pass.** `AVCensus` in G00 to G13 of both builds is `788fd167…`.
  G00 to G13 of the new key-on build equal the staged build's file by file,
  executable and plist. The first try failed CC1 on a bundle count:
  `VRSAVE=1` from my command line reached the key-off build through the
  environment (14 bundles, not 13). The script now sets `VRSAVE=0` for that
  build. No result was taken from the first try.
- **G2 pass.** `AVCensus-g14` is `213d607e…`. It has the same 358 imports
  as `AVCensus` (K1 in both builds). K2 covers G14's objects and passes.
  K4: 13 and 15 bundles, and g14 holds `AVCensus-g14`. G14 runs only with
  group 14, count 0 and cost 0, so the same executable in another bundle
  would be a dry load.
- **G3 pass.** The twin (user mode on the G5) gives "works" for both VEC
  states: start value 0, then `0xA5C3F00F` and `0x5A3C0FF0` read back,
  then 0 again. Two runs were identical. With record 9 (VEC on, step 2)
  refused, that record says "trap" 0x1C and the VEC-on verdict is "traps";
  VEC off stays "works". T1 passes on the twin's record (448 bytes).
- **CC1 to CC5 pass** as at 10:53. CC5: 8.5 and 8.2 ns per word, longest
  window 2.4 us.
- `census-sitting.sh run` now also decodes `CensusVRSave` and names a count-0
  load by its label. Before this, G13 would have been announced as "dry
  load".
- At 11:47 G14 was not yet on the Xbox; it ran at 11:57 (below).

### G14 on the Xbox, 2026-12-07 11:54 to 11:57 (the lead, 11:35: run it on the running boot; the owner's words of 11:34 in the desk log)

- **Boot and claim:** the boot of 11:12:07, `rfsen`, one by one. One
  processor; XenosGPU b22 was loaded by `gpu`. This is not a base state; the
  lead: "it is no base state for anyone". I claimed at 11:54, after `gpu`'s
  release at 11:54, with quiet=no. No restart, nothing on the stick.
- **Staging (11:54 to 11:55):** `CENSUS_OUT=out/census-chain/on` (this
  worktree), `CENSUS_RDIR=osx360-altivec/chain14-r`, `stage`. 15 bundles,
  root:wheel, MD5 equal to the build, all valid by `kextload -n -t`. The
  no-load symbol link exits 0 for g00, g12 and g14 (g14 by hand; the
  script links only g00 and g12).
- **`pre`** (11:55 to 11:56): P1 to P4 pass (`hw.vectorunit` 0, no
  AVCensus), HEALTH PASS, PRE PASS.
- **G00** (kernel line 11:56:58, Xbox clock): the dry load passes C1, C2 and C5. perfTrapHook is 0
  on this boot ("CensusPrevHook" 0), so the census's hook is alone.
- **G14** (kernel lines 11:57:25, Xbox clock; loaded, its record read, unloaded): **G4: both VEC
  states "works".**
  - With MSR[VEC] off and with it on, in supervisor mode with interrupts
    off: `mfspr r3,256` read the start value 0, and after each write of
    `0xA5C3F00F` and `0x5A3C0FF0` it read that pattern back, never the
    sentinel.
  - The start value was written back and read again as 0.
  - All 14 records say "ran", with no trap; the census's catch was never
    needed.
  - C1, C2, C4 and C5 pass. The kernel's lines: "vrsave done; VEC off works,
    VEC on works; start values 0x00000000 and 0x00000000".
- **After:** HEALTH PASS. `kextstat` matches 11:54 (50 entries, the same
  indexes, drivers and versions); AVCensus 0. I released at 11:57; the
  bundles stay in `chain14-r`.
- **What it settles:** Tiger's supervisor uses of VRSAVE under B work on the
  Xenon. These are `start.s:379` with VEC on, and the exception entry and
  exit `mfspr`/`mtspr vrsave` (`lowmem_vectors.s:2052`, `:3465`) with VEC
  off or on. With B0b for user mode, nothing about VRSAVE is unmeasured.
  One reservation: this was measured on one processor only.
- Files: `census/results/g14-xbox-2026-12-07/`.

## 2026-12-07: AV-1 under B, criteria for `platform` to cite (the lead, 11:35, item 3; written 11:49 to 11:51, before any B run)

The run under B: AV-1's program (`avtest` `1c5f72a2`, `e2ba763`'s
`src/avtest.c`), once, as the normal user, on the `avtold` boot. Its output
is compared with `tools/avcompare.py --table reference/g5.txt RUN`.
Measured numbers come from `census/results/chain-host-2026-12-07/av1-g5.txt`
(CC6) and from the reference itself.

- **AB1 It runs to the end:** exit 0, no signal. avcompare finds the file
  complete: no "missing" and no "header" difference. Under `avoff` and
  `avemu` the same program ends in SIGILL (A0d, A6), because Tiger is not
  told about AltiVec.
- **AB2 The self tests as in the reference:** `selftest illegal > TRAP ILL
  at=insn`, and `selftest badaddr > TRAP MEM at=insn`.
  - The illegal word is `0x00000000` (`src/harness.s:142-144`), primary
    opcode 0, which is none of the 22. XenonPE's hook must refuse it, so
    that the program's own handler catches the SIGILL.
  - One refusal by the hook is therefore expected from this line:
    `XenonAltiVecRefusedNotMine` rises by exactly 1 per run. Read in
    `platform/av5-emulate` `a60c6e1`: `xav_decide` returns
    `XAV_R_NOT_MINE` for a user word 0 with VEC on
    (`xenon_av_hook.c:278-279`, and its test `xav_test.c:88`). The
    SIGILL is caught by the program; it is no stop.
  - Platform's B stops of 11:55 say "RefusedNotMine above 0" ends B. That
    clash is with the lead (`lead.md`, 11:59).
- **AB3 Results:** the reference has 33,130 result lines. Every one must be
  equal, except `vlogefp` lines, and of those only:
  - **What the numbers count** (counted 12:08 in `reference/g5.txt`): it
    has 33,422 lines that are not comments (`end lines=33422`). Those are
    33,130 result lines (a line with ` > ` or ` ~ `), 288 input lines
    (`in vNNN …`), and `format`, `stubs`, `inputs` and `end`.
  - The 33,130 result lines are what avcompare compares. They are 33,119
    lines of the 175 forms (avcheck's count, R2, and `platform`'s B3), plus
    9 `pre` lines (the harness's own checks: `mfspr-vrsave`,
    `mtspr-vrsave`, `lvx`, `stvx`, `lvx-stvx`, `lvx-stvx-copy`,
    `mfvscr`, `mfvscr-stvx`, `lvx-mtvscr`), plus the 2 self tests.
  - **B3 is judged on 33,130.** `tools/av1-xbox.sh B3` runs avcompare by
    itself afterwards.
  - **86 lines** have an element that is an estimate (positive, finite, not
    0). Each may differ within twice the manual's bound, which avcompare
    counts as "estimate differs".
  - **10 lines** have, as their only fixed results, QNaN (manual p. 6-69,
    whose table gives no bits). They may differ only in elements that are
    NaN in both files. avcompare calls such a line "wrong result": it is
    allowed and is counted apart, by element.
  - **`vsl` and `vsr`: 0 of 97 lines each may differ.** Each of AV-1's vB
    inputs has one shift count in every byte, so the undefined case never
    arises. A difference there fails the run.
  - Otherwise there must be no "wrong result" and no "traps" (beyond the two
    self tests): at most 96 `vlogefp` lines may differ from the reference.
- **AB4 The 22 in user mode:** their 3,586 lines (163 per form, in the
  reference) must all be equal; the emulator has 0 mismatches in E5.
  - Each line is one run of its stub (`run_stub`, `src/avtest.c:511-520`),
    so XenonPE's user-emulation counter must rise by at least 3,586 during
    the run. The counter's name is `platform`'s.
- **AB5 The capabilities word:** `# commpage capabilities=0x00060813
  kHasAltivec=1`. Pass if the word with the CPU count and kUP masked out
  (`& ~0x00FF8000`) is `0x00000813`.
  - The measured word today, under `rfsen`, is `0x00060812`: k64Bit,
    kCache128, kFastThreadLocalStorage, and 6 CPUs.
  - Under B it gains kHasAltivec `0x1`, and only that:
    - the firmware's `avtold` entry (`openbios` `f73ee37`, `xnu.c:255-263`)
      gives the default `kHasAltivec | k64Bit | kCache128` = `0x13` and no
      init routine;
    - `start.s:186-189` stores that default in `_cpu_capabilities`;
    - `commpage.c`, `commpage_init_cpu_capabilities`, keeps kHasAltivec
      because pfAltivec is in the features. It adds kUP only for one CPU,
      the CPU count shifted by 16, and kFastThreadLocalStorage for 64-bit.
      It adds nothing else.
  - **Unlike the G5's `0x38020f13`, the word has no** kDataStreamsAvailable
    `0x100`, kDcbtStreamsRecommended `0x200`, kDcbtStreamsAvailable `0x400`,
    kHasGraphicsOps `0x08000000`, kHasStfiwx `0x10000000` or kHasFsqrt
    `0x20000000`. Its count is 6, not 2. (Bit values: `cpu_capabilities.h:42-62`.)
- **Recorded, not judged:** the line `# machine … altivec=N`, which is
  `hw.optional.altivec`. I have not read what Tiger sets there under B;
  today the name does not exist on this machine (P2).

**What kHasAltivec changes for every process** (read in xnu-792.24.17,
not measured):
- The commpage takes `bcopy_970` (needs `k64Bit+kHasAltivec`,
  `bcopy_970.s:620`) and `memset_g5` (needs `kCache128+k64Bit+kHasAltivec`,
  `memset_g5.s:162`). These replace `bcopy_64` and `memset_64`, which
  exclude kHasAltivec (`bcopy_64.s:301`, `memset_64.s:90`). `bzero_128`
  stays.
- Those routines use VRSAVE in user mode (B0b: kept), and lvx, lvxl, stvx,
  stvxl, lvsl, vperm and vor ("works" in the census).
- At start, with pfAltivec, `start.s:366-419` runs in real mode before any
  hook exists:
  - `mtspr vrsave` with MSR[VEC] on (`:379`), which is G14's VEC-on case;
  - vspltish, vspltisw, vxor, lvx, mtvscr and vor, all "works" in the census.
  - None of the 22.

## 2026-12-07: A0d on `avoff` (sitting step 2), criteria written 14:41, before the run

`tools/av1-xbox.sh A0d`, once, as the normal user, on the `avoff` boot of
14:37:36 (cache boot, 64663 free pages, XenonPlatform 0.0.5d9 with the key
off, one processor, nothing loaded by hand). Pass if all hold:

- **D1** `avtest` on the Xbox is the staged one (MD5 `1c5f72a2…`).
- **D2** The program ends in SIGILL: exit status 132. Tiger is not told
  about AltiVec, so the first vector instruction gets the kernel's SIGILL
  (`trap.c:509-523`), as on the default.
- **D3** The Xbox stays up: SSH answers after the run, `desk.sh state`
  names the same boot (14:37:36), one processor, no `panic.log`.

### Result (run 14:41:03 to 14:41:18 by the PC's clock, under my claim 14:41)

Records: `results/av1-xbox-2026-12-07/A0d/` (`run.txt` MD5 `4cae0370…`).

- **D1 pass:** MD5 `1c5f72a2b28b610233a2b1ec8f2c952e`.
- **D2 FAIL as written:** exit 0, not 132. My criterion was wrong about the
  program: AV-1 catches a signal in each line with its own handler and goes
  on (the same design as B0's probe), so it does not die of SIGILL. What it
  shows is what D2 was meant to show:
  - every vector instruction got SIGILL: `end lines=33421 traps=33191`,
    33,191 `#trap sig=4 code=1`;
  - 33,185 lines `TRAP ILL at=harness+0x30 word=7d45f8ce`: the harness's
    first `lvx` (31/103 in `instructions.tsv`), before the instruction
    under test; the self tests too (`selftest badaddr` says `TRAP ILL`, not
    `TRAP MEM`);
  - `pre lvx`, `stvx`, `lvx-stvx`, `mfvscr`, `mfvscr-stvx`, `lvx-mtvscr`:
    `TRAP ILL at=insn`; `pre lvx-stvx-copy` is not printed (1 "missing" in
    avcompare);
  - `pre mfspr-vrsave > ok`, `pre mtspr-vrsave > ok`: user VRSAVE works
    without AltiVec, as B0b measured;
  - `# commpage capabilities=0x00060812 kHasAltivec=0`, `altivec=-1`.
  - avcompare against the G5: exit 1, 2 lines equal (the two VRSAVE
    lines), 33,128 differences (1 missing, 33,127 traps).
- **D3 pass:** the same boot 14:37:36 before and after, one processor, no
  `panic.log`, SSH answered.

**The same corrected for A6** (`avemu`, run sheet step 4; written 14:43,
before that run): exit 0, and the same shape as A0d: `traps=33191`, every
trap `sig=4`, the two VRSAVE `pre` lines `ok`, the same boot after, no
`panic.log`. A6 fails if the program dies of a signal, if any line other
than the two VRSAVE lines runs without a trap, or if the boot changes.
Which of `platform`'s refusal counters these traps raise is not known to
me: a trap at the harness's `lvx` with MSR[VEC] off may never reach the
hook as a program exception.

## 2026-12-07: the census on `avemu` (sitting step 4), 14:50 to 14:58

This ran on the `avemu` boot of 14:47:02: a cache boot (64663 free pages),
XenonPlatform 0.0.5d9 with the key on (hook at 0x003639cc, `HookWord`
402,898,304), one processor. The owner's "Yes" at 14:45 to going on to
`avemu` is in the desk log. I claimed at 14:50. The bundles were
`~/osx360-altivec/chain-r` (14, root:wheel). Records are in
`census/results/chain-xbox-2026-12-07/`: user names and paths are
filtered out, and syslog is not committed.

The criteria were written before the run: CC1 to CC6 and T1 to T6 (above),
and `platform`'s stops between loads (`coordination/notes/lead.md`, 14:49).
After each load I read `tools/census-xav-check.sh`, which runs on
`Gnn.xav-after` (`ioreg -w0 -c XenonPE | grep XenonAltiVec`).

| Check | Result |
| --- | --- |
| pre (T5, P1 to P4, health) | **pass** 14:52:56 |
| G00 (T2, the chain on Tiger) | **pass**: chained to XenonPE's hook 402898304, CC4c pass |
| G01 to G12 | **pass**, each C1 to C5 and CC4c; 0 words trapped, 0 trap lines, 0 lost |
| `EmulatedKernel` per group | 0 through G07, **22** after G08 to G11, **132** after G12: as the table (CC3) |
| `Mismatch`, `RefusedNotPassed`, `RefusedVM`, `RefusedIntsOn`, `EmulatedUser` | 0 after every load, G13 included |
| `HookWord` | 402,898,304 after every load |
| merge against the G5 twin | 175 of 175 words; **22 emulated** (every B record equal to the G5's), **150 work**, **3 differ** (`vsl`, `vsr`, `vlogefp`, sets 1 to 3: the 3 allowed); 0 traps |
| G13, cost group, n 10,000 | C1 to C5 and CC4c pass, longest window 30.2 µs (limit 1,000) |
| G13, `EmulatedKernel` 10,132 (platform's stop) | **FAIL: 1,382** (132 + 1,250) |
| health after (T6) | **pass** 14:57 |

**What G13 shows.** `vaddshs` ran 10,000 times at 62.5 ns per word.
`vmsumshs` was emulated 1,250 times and caught 8,750 times, and
`RefusedNoVec` rose by exactly 8,750. The cost harness sets MSR[VEC] once
per window of 8 words. In each window XenonPE emulated the first word. The
7 words after it reached the hook with SRR1[VEC] off, XenonPE refused them
as NO_VEC, and the census caught them. So **the return from an emulated
kernel-mode trap leaves MSR[VEC] off.** I do not know whether XenonPE or
Tiger's exception exit clears it. G08 and G12 did not show it because there
each word is armed alone and VEC is set before each one. The
2,533 ns per word for `vmsumshs` mixes emulated and caught words, so it is
not the cost of emulation.

Nothing was loaded after G13. AVCensus is unloaded and `perfTrapHook` holds
XenonPE's hook again. I put A6 to the lead at 14:58.

**The crash log** (asked by the lead at 14:50):
`~/Library/Logs/CrashReporter/avtest.crash.log` has one entry, 1,922 bytes.
It comes from A0d's process (pid 454, 14:41:10.729): EXC_BAD_INSTRUCTION,
code 0x5188, at `av_pre_lvx`, the program's first vector instruction. There
is no entry for the other 33,190 traps of that run. The file is not
committed because it holds the host name.

### A6 on `avemu`, 15:14 (the owner's "Yes in your proposed order", 15:13, desk log)

I ran `tools/av1-xbox.sh A6` once, as the normal user, on the same boot
(14:47:02), under my claim of 14:50. It ran 15:14:14 to 15:14:50 by the
PC's clock. The criteria were written at 14:43, above. **Pass:**

- exit 0 and `end lines=33421 traps=33191`, with all 33,191 traps
  `sig=4`;
- the two VRSAVE `pre` lines are `ok`;
- `run.txt` is byte-identical to A0d's (MD5 `4cae0370…`);
- it is the same boot after the run, one processor, no `panic.log`.

The crash log `avtest.crash.log` grew from 1,922 to 3,846 bytes: A6 added
one entry. The CrashReporter folder had 10 files before and after. Records
are in `results/av1-xbox-2026-12-07/A6/`.

I released at 15:15. What is left: nothing loaded; `chain-r` and
`chain14-r` and the run outputs on the Xbox's disk.

## 2026-12-07: B2B, the 22 back to back (the lead, 17:26; host and G5 only)

### Why, from the source (read 17:27 to 17:31 by my own fetches, nothing saved)

- **Tiger's exit, `hw_exception.s` of xnu-792.25.20:**
  - `chkfac` turns VEC off on every exception return (`:1065`, `:1080`).
  - `vmxchkena`/`vmxena` turn it on again only if three things hold
    (`:1333` to `:1381`): the context is the live one, at the live level,
    and was last used on this processor.
  - This confirms the lead's note of 15:04. The census owns no context, so
    G13 got VEC off after every return.
- **Which exception the 22 raise with VEC off:**
  - Tiger without AltiVec turns a vector-unavailable exception into a
    program exception and does not send it through `Emulate`
    (`lowmem_vectors.s:3021-3029`, `PassUpVMX`).
  - A real program exception goes through `Emulate64`, which sets
    `savemisc3 = 1` when it passes the word on (`Emulate64.s:838-846`).
  - XenonPE refuses `NO_VEC` only after it has seen `misc3 == 1`
    (`xav_decide`, `xenon_av_hook.c:268-275`, `a60c6e1`).
  - So **G13's 8,750 `NO_VEC` were real program exceptions with
    MSR[VEC] off: one of the 22 with VEC off raises a program exception on
    the Xenon, not a vector-unavailable one.** This is measured in kernel
    mode only.
  - A6's 32,285 `RefusedNotPassed` fit this: AV-1's `lvx` with VEC off was
    turned into a program exception without passing through `Emulate64`.

### The program

- **Files:** `b2b/b2b.c`, plus `b2b/b2b_groups.s` and `b2b_groups.h`,
  which `tools/b2b-gen.py` generates from `instructions.tsv`.
- **Default mode:**
  - 14 groups: 11 of two and 3 of eight.
  - Each of the 22 is in one pair and in at least one eight; `e3` repeats
    `vmsumshs` and `vmhaddshs`.
  - Each group runs over 6 input sets: 276 words of the 22 per run.
  - A group is the k words between two labels, in assembly.
    - Before the first word: `lvx` of the inputs and VSCR := 0.
    - After the last word: `mfvscr`, then `stvx` of the results.
    - Each stub sets VRSAVE to all ones first.
- **`-cold`:**
  - The thread loads its inputs (`b2b_warm`) and hands over through a pipe
    to a second thread, which uses the vector unit (`b2b_steal`).
  - Then it runs a stub whose first word is the one under test.
  - There are 22 stubs plus `vaddubm` as the control.
  - On one processor the thread has lost the live context there, so by
    `chkfac` the word comes with VEC off.
- **Nothing between the words**, in three ways:
  - the groups are assembly, not compiled;
  - `b2b.c` compares the words between the labels with the expected words
    before it runs anything, and exits 4 otherwise;
  - `otool -tv` was checked.

### The G5 reference (17:30, again 17:32 after a comment-only change; load 0.05)

- **Build:** `e1c80c25` both times. Cpusubtype ALL, libSystem only, 0
  vector or float instructions in `b2b.o`.
- **Rebuilt at 17:35 with `-yield` added** (below): build **`ffcb0c80`**.
  The default and `-cold` outputs are unchanged (`a3b388f5`, `247bac8b`).
  `-yield`: 3 runs, identical (`fc4e8fa6`), 0.47 s each:
  `end yield=460 ran=460 sigs=0`. Every value equals the cold value of
  its word.
- **The disassembly:** between each pair of labels are exactly the
  group's k mnemonics, 14 groups of 14. The run-time check passes for the
  14 groups and the 23 cold stubs.
- **Default mode:** 3 runs, identical (`a3b388f5`): 84 result lines and
  `end groups=14 sets=6 words=276 sigs=0`.
- **`-cold`:** 3 runs, identical (`247bac8b`): `end cold=23 ran=23
  sigs=0`. The 22 cold values equal their burst values for set 5 (22 of
  22), so the hand-over keeps v1 to v3.
- **Files:** `b2b/reference/g5-run.txt`, `g5-cold.txt`, `g5-yield.txt`,
  `g5-build.txt`.

### Criteria for the run on `avtold` (written 17:33, before any start)

**The setting:**

- the `avtold` boot, one processor, nothing loaded by hand;
- `b2b` (MD5 `ffcb0c80`, staged by `tools/b2b-xbox.sh stage`) once in
  each mode, as the normal user, under my claim: `run`, then `cold`, then
  `yield` (`tools/b2b-xbox.sh MODE`);
- `platform` reads its counters right before and right after each run;
- the size of the crash logs is taken before and after.

**BB1, the values:**

- exit 0;
- every line that does not start with `#` equals `g5-run.txt`, 122
  lines: 37 `check ok` lines (14 groups and 23 cold stubs), 84 result
  lines with VSCR, and `end … words=276 sigs=0`.

**BB2, the counters over the default run:**

- `EmulatedUser` rises by exactly 276:
  - more is recorded if another process uses the 22 then;
  - less is a fail.
- `EmulatedKernel` +0.
- `RefusedNoVec`, `RefusedCaseB`, `RefusedNotMine`, `Mismatch` and
  `RefusedIntsOn` +0:
  - a rise with a `SIG` line in the output is this program's;
  - a rise without one is another process's and is recorded.

**BB3, the boot:** the same boot after, SSH answers, no `panic.log`, no
`b2b.crash.log`.

**If the prediction is wrong for a thread that owns its context:**

- **What shows it:** a line `NAME setS SIG 4 at=+4…+28 (word i, OP)` with
  i ≥ 1, and `RefusedNoVec` up by the number of such lines. The thread
  lost VEC after an emulated word.
- **What follows:**
  - the 22 would run in user code only one at a time; B does not work as
    designed;
  - next: read why `vmxchkena` does not re-enable it (`VMXowner`,
    `VMXlevel`, `VMXcpu` after the hook);
  - no B sitting until that is settled.
- **Other failures:**
  - A `SIG` at word 0: name the refusal from the counters (`CaseB` means
    the owner check, `NotMine` means the word).
  - A value that differs without a `SIG` is an error in the emulation of
    that word on that set. It goes to `platform`, with the inputs from
    `make_inputs()`.

**CB1, the cold control:** `cold vaddubm` runs and equals `g5-cold.txt`.
If it does not, Tiger cannot turn the unit on for a thread on the Xenon
at all, and B stops there.

**CB2, the 22 cold:** which outcome comes is not known for user mode.

- **(i) all 22 equal `g5-cold.txt`:**
  - `EmulatedUser` +22, `RefusedNoVec` +0;
  - the user path is sound after a lost context.
- **(ii) predicted by G13 and the reading above:**
  - `cold OP set5 SIG 4 at=+0` for each of the 22;
  - `RefusedNoVec` +22, and a `b2b.crash.log` entry.
  - Under B this would give SIGILL to any thread whose next vector
    instruction after losing the live context is one of the 22. Under B
    every process's commpage `bcopy` and `memset` use the unit, so
    threads lose it often.
  - **This is a stop for B as designed.**
  - What follows is `platform`'s decision: a user `NO_VEC` program trap
    on one of the 22 must end the way a vector-unavailable exception
    does. Tiger's `vec_switch` turns the unit on, the word runs again,
    traps with VEC on and is emulated. It must not end in SIGILL.
- **Mixed outcomes** are recorded per word; a `SIG` means (ii) for that
  word.

**YB, `-yield` (the lead, 17:31; written 17:36, before any start):**

- **The case:** each of the 22, plus `vaddubm`, as the first vector
  instruction after the thread slept 1 ms (`usleep(1000)`). Nothing runs
  between the load and the word: no vector instruction, and no other
  thread of this program. That is 20 rounds over the 23 stubs, 460 in all.
- **YB1:**
  - exit 0 and `end yield=460`;
  - every word that ran shows `differ=0` and the G5's value
    (`g5-yield.txt`).
- **YB2, the signal count, recorded and not a stop** unless `platform`
  says otherwise:
  - **What a signal means:** the thread had lost the live context while it
    slept, because another process used the unit. The word came with VEC
    off.
  - **The counters:** each signal raises `RefusedNoVec` by 1, and each
    run word of the 22 raises `EmulatedUser` by 1. `RefusedCaseB` does
    not rise: in `xav_decide` (`a60c6e1:274-277`) a user trap with VEC
    off is `NO_VEC`; `CASE_B` is VEC on without being the owner.
  - **The expectation, not measured:**
    - With the desktop idle, few or no signals.
    - Each signal is one place where B would kill a real program.
    - If any signal comes, every one of the 22 can bite.
- **The crash logs** (sizes before and after are taken):
  - at most one new `b2b.crash.log` entry per run that has a signal;
  - A0d showed one entry for a process with 33,191 traps.

**Time on `avtold`, my part:**

- AV-1 `B3`: 36 s, as A6 took. Then `b2b-xbox.sh stage` about 10 s, and
  `run`, `cold` and `yield`, about 25 s each with the script's state reads.
  The program itself takes under 1 s in each of `run` and `cold`, and
  0.5 s in `yield` on the G5. It would take at most about 5 s on the Xbox
  if a 1 ms sleep lasted a 10 ms tick there; that is not measured.
- About 3 minutes in all, plus `platform`'s reads between the runs.

**What B needs before the owner is asked again:** BB1 to BB3, CB1, CB2
(i) and YB1. YB2's count is recorded.

### What G13 should test

- As written, G13 asks for emulated words back to back in a kernel window
  that owns no vector context. By `chkfac`, every return there gives VEC
  off, so only the first word of a window can be emulated. No emulator can
  pass that criterion.
- G13 should time **one emulated word per window**, with VEC set before
  each word as G08 and G12 do. The criterion becomes `EmulatedKernel` +n
  for n windows, and the time is the cost of one emulation. The 2,533 ns
  measured today mix 1 emulated and 7 caught words.
- The burst criterion moves to user mode, where the thread owns its
  context: B2B, BB2. A kernel census that owned a context the way Tiger's
  own code would is not proposed. I have not read a kernel interface for
  it.

## 2026-12-07: step B on `avtold`, stopped at B1 before my runs (19:01)

- **The go:** the owner's words of 18:52 (desk log), taken by the lead as
  the go for step B (18:54). The hand signals with `platform` are in
  `coordination/notes/platform.md`, 18:54.
- **`platform` stopped B at its first read (B1), 19:01:02.** I neither
  claimed nor ran anything; AV-1 `B3` and `b2b` stage, run, cold and yield
  did not happen. The figures below are the lead's (`coordination/notes/altivec.md`,
  19:09), not my measurement:
  - Finder (13 reports), UserNotificationCenter and the Dock crashed with
    EXC_BAD_INSTRUCTION in CoreGraphics' vector routines, each with the
    vector unit off in `srr1`.
  - `RefusedNoVec` 244 at 19:07, `EmulatedUser` about 34 million,
    `Mismatch` 0.
- **What it means for this log:** CB2 (ii), predicted at 17:33, showed in
  the system's own programs before `b2b -cold` could run. A thread that
  has lost the live context gets SIGILL on its next word of the 22.
  `Mismatch` 0 over about 34 million user emulations fits G00 to G12.
- The stick was set back to the 21-entry menu, default `rfsen` (19:02,
  desk log). `b2b` was never copied to the Xbox.

## 2026-12-07: B2B on `avcold`, 19:50 to 19:52 (run sheet `session-baseline/2026-12-07-avcold-sitting/`, step 6)

- **The state:**
  - the `avcold` boot of 19:48:07 by eject: XenonPlatform 0.0.5d11 with
    `XenonAltiVecColdEmulate` on, one processor, a cache boot (the lead's
    look); nothing loaded by hand;
  - `b2b` `ffcb0c80`, staged 19:43 on the default boot.
- **The runs:** my claim 19:50, released 19:52:18; cold, run, yield in that
  order (the lead).
  - I read the `XenonAltiVec*` counters myself before and after each run
    (ioreg). Records: `results/b2b-xbox-2026-12-07-avcold/`; deltas in
    `reads/deltas.txt`.

| Run | Output against the G5 | Counters (delta) | Verdict |
| --- | --- | --- | --- |
| cold 19:51 | 61 of 61 lines equal; 23 of 23 ran, 0 SIG | `EmulatedUser` +1,914, `EmulatedCold` +0, `RefusedNoVec` +0 | CB1 and CB2 (i) pass on values; the cold path **not exercised** |
| run 19:51 | 122 of 122 equal; 276 words, 0 SIG | `EmulatedUser` +276 exactly | BB1, BB2, BB3 pass |
| yield 19:52 | 460 of 460 ran, 0 SIG, 0 differ | `EmulatedUser` +2,332, `EmulatedCold` +0 | YB1 pass; YB2: 0 signals |

- **Over all three:** every `ColdRefused*`, `Mismatch` and `RefusedIntsOn`
  +0; 0 new crash logs; the same boot after each run.
- **Absolute after yield:** `EmulatedUser` 1,912,773, `EmulatedCold` 59
  (the system's, from before my claim).
- **Why `EmulatedCold` stayed at +0: my test, not the hook.**
  - Build `ffcb0c80` called `sigsetjmp` between the hand-over (cold) or
    `usleep` (yield) and the word.
  - In the G5's libSystem (Leopard, `otool -p __setjmp`, read 19:52),
    `__setjmp` does `mfspr VRsave`, `andi. 0xfff`, and stores v20 to v31
    with `stvx` if any of them is marked. `b2b_warm` marks all 32. Tiger's
    own libSystem was not read.
  - That `stvx` comes with VEC off, takes Tiger's vector-unavailable path,
    and the context is back before the word. The word then traps with VEC
    on and is counted in `EmulatedUser`.
  - So tonight's cold and yield runs are a pass on values, but not a test
    of the cold path. The same build would have passed under `avtold`;
    CB2 (ii) could not have shown.
- **The fix, build `46ec018340b3a7f69f218f410a6adab8` (19:53):**
  - `sigsetjmp` now comes before `b2b_warm`.
  - Between the hand-over's `bl _read` (or `bl _usleep`) and the `bctrl`
    into the stub there are only the result check, the `armed` store and
    the load of `p->fn`: no call and no vector word (`otool -tV` of
    `b2b.o` on the G5).
  - The G5's three runs of each mode are byte-identical to the references
    (`a3b388f5`, `247bac8b`, `fc4e8fa6`). `b2b.o` has 0 vector or float
    words.
  - `tools/b2b-xbox.sh` now checks `46ec0183` and takes a TAG for a new
    output folder.
- **For the re-run on the `avcold` boot (not run):**
  - a re-stage of `46ec0183`, then `cold new` and `yield new`, about
    1 minute under my claim.
  - Pass: everything as above, plus **`EmulatedCold` at least +22 in
    cold** (none for `vaddubm`; more than 22 is another process's).
    `XenonAltiVecColdRefused*` must stay 0.
    - Fewer than 22 is recorded: the word then came with VEC on, and the
      reason is to be read.
  - yield: `EmulatedCold` rises by the words that came cold; recorded.

### The re-run with build `46ec0183`, 20:10 to 20:11 (the lead's word after the owner's minutes)

- **The setting:** the same `avcold` boot of 19:48:07, after the owner's
  15 minutes at the desktop (the lead: `EmulatedCold` +3,188 then, 0 crash
  reports). My claim 20:10, staged `46ec0183` (MD5 equal on the Xbox),
  released 20:11:29.

| Run | Against the G5 | Counters (delta) | Verdict |
| --- | --- | --- | --- |
| cold new 20:10 | 61 of 61 lines equal, 23 of 23 ran, 0 SIG | `EmulatedCold` +104, `EmulatedUser` +543,156 | PASS (at least +22) |
| yield new 20:11 | 460 of 460 ran, 0 SIG, 0 differ | `EmulatedCold` +184, `EmulatedUser` +501,944 | YB1 pass; YB2: 0 signals |

- **Both runs:** every `ColdRefused*`, `RefusedNoVec`, `Mismatch` and
  `RefusedIntsOn` +0; 0 new crash logs; the same boot after.
- **What the numbers cannot say:** the desktop was busy, about +500,000
  `EmulatedUser` per 20 s window against +276 at 19:51. So the +104 cannot
  be split into b2b's own 22 and the others'. The idle-desktop
  attribution that BB2 had is missing here.
- **What they do say:** every cold word of the 22 that b2b ran gave the
  G5's value, with 0 refusals and 0 signals, on a boot where cold
  emulation is busy.
- A clean count would need a quiet desktop, as at 19:51.

## 2026-12-08: G13 and the close of AV-5; the AV-6 hour (the lead, 05:35; host lane, no Xbox)

### G13: what it should test (open since 12-07 15:17)

**Proposal: G13 as written is withdrawn as a criterion. AV-5 closes on
G00 to G12, B2B on `avcold`, and one AV-1 run on `avcold` that has not
happened yet.**

- **G13 as written cannot pass with any emulator.**
  - It asks for 8 emulated words back to back in a kernel window with VEC
    set once.
  - Tiger's exception exit turns VEC off unless the context is the live
    owner's, at the live level, on this processor (`chkfac`,
    `hw_exception.s:1065, 1080, 1333-1381`, xnu-792.25.20). The census
    owns no context.
  - So only the first word of a window can be emulated: 1,382 of 10,132,
    with `RefusedNoVec` +8,750 exactly.
  - The fault lies in the test's premise, not in XenonPlatform.
- **What G13 was for, and where it is now shown:**
  - **Back-to-back words:** B2B `run` on `avcold` (12-07 19:51), 14 groups
    of 2 and 8, 276 words.
    - 122 of 122 lines equal to the G5.
    - `EmulatedUser` +276 exactly, on an idle desktop.
    - That is the burst criterion in user mode, where a thread owns its
      context.
  - **Words after a lost context:** `cold new` and `yield new` with build
    `46ec0183` (20:10 to 20:11).
    - 61 of 61 and 460 of 460 equal; 0 SIG; `EmulatedCold` +104 and +184.
    - Every `ColdRefused*`, `Mismatch` and `RefusedNoVec` +0.
  - **The cost of one emulation:** `platform`'s M1 (`avcost`, user mode,
    full path). In the hook alone it is 98.5 to 110.6 timebase ticks per
    word (`HookTicks` / `EmulatedUser`, 12-07, see the run sheet).
- **A corrected kernel test (G13'), only if `platform` wants the
  kernel-mode cost:**
  - n windows of one word each, VEC set before each word, as G08 and G12
    do.
  - Criteria: `EmulatedKernel` +n exactly, `RefusedNoVec` +0, longest
    window ≤ 1,000 µs; the time per word recorded.
  - It needs a census build and a `kextload` in a sitting.
  - I do not propose it. Whether Tiger's own kernel code ever runs one of
    the 22 is not known to me, and M1 measures the path that real
    programs take.
- **The gap for AV-5's own wording.** The grand plan says "AV-1's program
  gives the reference results on the console for every instruction".
  - AV-1 has never run on a profile that tells Tiger about AltiVec:
    - A0d (`avoff`) and A6 (`avemu`) end in SIGILL at the first `lvx` by
      design;
    - B3 (`avtold`) never ran, because B stopped at B1;
    - the `avcold` sheet had only b2b.
  - **To close AV-5:** AV-1 `B3` once on `avcold`, about 36 s, as the
    normal user, judged on AB1 to AB5 with two amendments for d11:
    - **AB2:** the self test's word 0 raises `RefusedNotMine` +
      `RefusedNoVec` by exactly 1, and every `ColdRefused*` by 0.
      - In `9084ffc`, `xenon_av_hook.c:327-329` emulates cold only words
        of primary opcode 4 that are among the 22.
      - `:511-514` counts `ColdRefused` only for those words.
    - **AB4:** `EmulatedUser` "at least +3,586" says nothing on a desktop
      that traps about 31,000 times a second. AB4 is judged on its 3,586
      lines equal to the reference.
  - AB5 is already met on `avcold`: b2b's header on 12-07 shows
    `altivec=1` and `commpage capabilities=0x00060813`.
  - **It needs the Xbox, so this is where I stop.** It fits into
    `platform`'s M1 or M3 sitting on `avcold`, before the desktop is used.
    `tools/av1-xbox.sh B3` runs as it is: `out/av1/B3/` has never been
    used.

### The AV-6 acceptance hour

The draft run sheet is `runsheets/AV6-ACCEPTANCE-HOUR.md`, written before
any run.

- **P1 to P4, open before the sitting:** the applications and their
  versions, the media files, internet access, and the counter list.
- **Steps:** T0 b2b (and AV-1 if AV-5 is still open), the owner's hour
  with a use plan, `platform`'s count every 5 minutes, and T61 b2b.
- **Criteria A1 to A6**, with numbers.
- **What depends on M1 to M3:**
  - M1 decides whether A5's speed parts can be judged. On 12-07 the desktop
    in use trapped about 31,400 words per second, so c µs per word costs
    31,400 × c µs of each second.
  - M3 decides whether A5 needs an `avoff` reference.
  - M2 decides whether the same hour also records the hot pages for AV-7.

## 2026-12-08: veccmp, Apple's vector libraries against the G5 (AV-6's third part; the lead, 05:40; host lane)

### Which of the 22 Apple's libraries hold (counted on the G5, 05:40)

- **Method:** `tools/g5-veclib22.sh`, run on the G5 in `~/osx360-build/altivec/veclib/`.
  - `otool -arch ppc -tV` of each library, counted per text symbol by
    `awk`.
  - Only the counts leave the G5 (`out/veclib/census22.txt`, not
    committed: it lists Apple's symbol names); no disassembly is kept.
- **These are Leopard's libraries (10.5.8)**, which is what the G5 runs.
  Tiger's copies on the Xbox are not read; that they hold the same words
  is expected, not known.

| Library | Symbols with vector words | With any of the 22 | Words of the 22 |
| --- | --- | --- | --- |
| vImage | 491 | 124 | 1,690 |
| libvMisc (vBasicOps, vBigNum) | 290 | 20 | 151 |
| libvDSP | 520 | 1 (`vDSP_vclipc`'s inner routine) | 34 (`vsumsws`) |
| libBLAS | 164 | 0 | 0 |

- **17 of the 22 occur:** `vmsumshm` 1,072, `vmhraddshs` 120, `vmuloub`
  102, `vmsumuhm` 92, `vmuleub` 82, `vmulosh` 78, `vmulesh` 64, `vsumsws`
  61, `vmladduhm` 55, `vmsumshs` 36, `vmulouh` 36, `vmsummbm` 24,
  `vmsumubm` 24, `vmuleuh` 15, `vmhaddshs` 12, `vmulesb` 1, `vmulosb` 1.
- **5 never occur:** `vmsumuhs`, `vsum2sws`, `vsum4sbs`, `vsum4shs`,
  `vsum4ubs`.

### The program (`veclib/veccmp.c`, build `ff41f7ed38e3f4c086970d2e9e42b9a9`)

- **Built like AV-1 and b2b:** `gcc-4.0`, the 10.4u SDK, target 10.4,
  `-arch ppc`, `-mcpu=750`, cpusubtype ALL, linked with
  `-framework Accelerate` (`tools/g5-veccmp.sh`).
  - `veccmp.o` holds 0 vector words. Every vector word runs inside Apple's
    libraries.
  - It links Accelerate and vecLib, compatibility version 1.0.0. That
    Tiger has both frameworks is expected, not read.
- **Fixed inputs:**
  - Numerical Recipes' LCG with a seed per case. Images are 61 × 29, so
    vector bodies and scalar edges both run; row 0 is all 0x00 and row 1
    all 0xFF.
  - Floats are 24-bit integers over 2^23 minus 1, which are exact.
  - Each case prints its inputs' FNV-1a, so both machines can be shown to
    have computed on the same bytes. Every output byte is printed in hex.
- **Two kinds of check inside the program, independent of the library's
  version:**
  - **The formulas in Conversion.h's comments** (10.4u SDK), for the five
    conversions: ARGB8888 to ARGB1555 and to RGB565, the two back, and
    RGB888 + alpha to premultiplied ARGB8888.
  - **The products in plain C** for `vU128FullMultiply`,
    `vU256FullMultiply` and `vU512HalfMultiply`. "Half" is read as the low
    half; the G5 confirms it, 32 of 32.

| Case | Entry point (SDK availability) | In Leopard: the internal routine and its words of the 22 |
| --- | --- | --- |
| conv_p8_3x3, conv_p8_5x5neg, conv_p8_3x3bg | `vImageConvolve_Planar8` (10.3) | `_vConvolve_Planar8` `vmsumshm` ×144; `_vConvPlanar8` `vmsumshs` ×36; `_conv4_8_*` `vmsumshm` |
| box_p8_5x5 | `vImageBoxConvolve_Planar8` (10.4) | none found: a control |
| tent_p8_5x5 | `vImageTentConvolve_Planar8` (10.4) | `_vTentConvolve` `vmulouh`, `vmsumuhm` |
| conv_argb_3x3, conv_argb_5x5neg | `vImageConvolve_ARGB8888` (10.3) | `_vConvolve_ARGB8888` `vmulesh`, `vmulosh`; `_conv4_8888_*` `vmsumshm` |
| matmul_argb | `vImageMatrixMultiply_ARGB8888` (10.4) | `_vMatrixMultiply_ARGB8888` `vmsumubm` ×24, `vmsummbm` ×24 |
| blend_argb | `vImageAlphaBlend_ARGB8888` (10.3) | `_vAlpha_Blend_ARGB_8888` `vmulouh`, `vmuleuh`, `vmuloub` |
| preblend_argb | `vImagePremultipliedAlphaBlend_ARGB8888` (10.3) | `_vAlpha_Blend_Premultiplied_ARGB_8888` `vmhaddshs`, `vmhraddshs` |
| premul_argb | `vImagePremultiplyData_ARGB8888` (10.3) | `_vPremultiplyData_ARGB8888` `vmhaddshs`, `vmhraddshs` |
| unpremul_argb | `vImageUnpremultiplyData_ARGB8888` (10.3) | `_vUnpremultiplyData_ARGB8888` `vmulouh`, `vmuleuh` |
| scale_argb, rotate_argb | `vImageScale_ARGB8888`, `vImageRotate_ARGB8888` (10.3) | expected through the shears (`_vHorizontal_Shear_ARGB_8888` `vmsumshm` ×64, `_vVertical_Shear_ARGB_8888` `vmulesh`, `vmulosh`); the call path is not read |
| argb8888_to_1555, argb8888_to_565 | `vImageConvert_ARGB8888toARGB1555`, `…toRGB565` (10.4) | `vmuleub`, `vmuloub` |
| argb1555_to_8888, rgb565_to_8888 | `vImageConvert_ARGB1555toARGB8888`, `…RGB565toARGB8888` (10.4) | `vmladduhm`, `vmhraddshs` |
| rgb888_to_argb_pre | `vImageConvert_RGB888toARGB8888` (10.4) | `_vConvert_RGB888toARGB8888` `vmhraddshs`, `vmuleub`, `vmuloub` |
| flatten_argb_to_rgb | `vImageFlatten_ARGB8888ToRGB888` (10.4) | `_vFlattenARGB8888ToRGB888` `vmhraddshs`, `vmuleub`, `vmuloub` |
| vU128FullMultiply, vU256FullMultiply, vU512HalfMultiply | vBigNum (10.0) | `vmsumuhm` ×12, ×24, ×12 |
| vDSP_vclipc (+ its counts) | `vDSP_vclipc` (10.4) | `vsumsws` ×34 |
| vDSP_dotpr, vDSP_conv, cblas_sgemm | vDSP, BLAS | none of the 22: float controls |

- **Coverage:** the cases reach routines that hold 15 of the 17 words
  that occur. `vmulesb` and `vmulosb` occur only in `vS8HalfMultiply`,
  which takes vector arguments and cannot be called from code built
  without AltiVec.
- **A routine that holds a word need not run it** on these inputs.
  Which words actually execute is not known; `platform`'s counters do not
  count per opcode.

### The G5 reference (05:44, load 0.12)

- 3 runs byte-identical (`a748e8a17849fe11478656e0b30a0a4e`), 28 cases,
  `errs=0`.
- Every check line equal: the five formulas 1,769 of 1,769 pixels each,
  the three products 32 of 32.
- Stored as `veclib/reference/g5-run.txt`; header
  `altivec=1 commpage capabilities=0x38020f13`.
- `tools/veccmp-compare.py` tested on a planted copy: one byte off in
  `conv_p8_3x3`, one check line at 31 of 32, and `vDSP_dotpr` one ulp
  off. It gave V2 FAIL and V3 FAIL with the right case and offset, and V4
  "within" for the ulp.

### Criteria for the Xbox runs (written 2026-12-08 05:47, before any start)

**The setting:**
- `tools/veccmp-xbox.sh stage`, then `run avcold` on an `avcold` boot,
  one processor, the desktop idle.
- For the triage, also `run avoff` on a boot that tells Tiger nothing
  (`avoff` or the default), so that the libraries take their scalar
  paths.
- Each run takes the counters, state and crash logs before and after
  itself. About 1 minute each, plus a 10 s stage.

**The criteria:**
- **V1:** exit 0, `end cases=28 errs=0`, and every case's `in=` equal to
  the G5's.
- **V2:** every check line equal, M of M. This is independent of the
  library version and the code path: **a V2 failure on `avcold` is a fail
  of AV-6's third part**.
- **V3:** the 25 exact cases byte-identical to the G5.
- **V4:** the float controls within n · 2^-24 · n: `vDSP_dotpr` 0.0596,
  `vDSP_conv` 1.53e-5, `cblas_sgemm` 3.73e-5.
- **V5:** recorded: `altivec=1`, and the capabilities word `0x00060813` on
  `avcold`.
- **V6, the counters over the `avcold` run:**
  - `Mismatch`, `RefusedIntsOn`, `RefusedNoVec`, every `ColdRefused*`:
    +0.
  - `EmulatedUser`: recorded. It is expected above 0, if Tiger's copies
    take vector paths that hold the 22; +0 would say they do not.
- **V7:** 0 new crash logs, the same boot after, SSH answers.

**How a V3 difference is read** (Leopard's library on the G5, Tiger's on
the Xbox):
- **`avcold` ≠ G5 but `avoff` = G5 on a case:** an emulation suspect. It
  goes to `platform` with the case, its inputs (the seed) and the first
  differing byte.
- **`avcold` = `avoff` ≠ G5:** Tiger's library differs from Leopard's; not
  the emulation.
- **All three differ:** read per byte. Whether Tiger's scalar and vector
  paths agree with each other is not known.

**AV-6's third part passes** on V1, V2, V4, V6, V7, and V3 with every
difference explained as "the library version, not the emulation" by the
`avoff` run.

## 2026-12-11: what of `altivec` goes into `main` (the lead, after 12:17; host lane, no console time)

The owner, 10:13 (desk log): "Yes please merge whatever makes sense into
main. I want to progress." The lead's rule (decisions 29 and 30): (1) the
work passed its own test with criteria written before, on record (kernel
code on the Xbox with a queue row; host tools and references by the G5 or
host test written for them); (2) the merged tree's folders byte-identical
to the tested commit's, and a clean G5 build gives the tested binary; (3)
the default boot does not change; (4) the lead checks the range. Survey
12:30 to 12:39 by the PC's clock, fetched at 12:30:37 (`main` `a52188e`;
`c5b75d0` since, the b23 merge).

**The branches form one line and one side branch.** `reference` `ac20d80`
→ `emulator` `c046a8e` → `census` `2db450b` → `census-chain` `e2ba763` →
`b0-vrsave` `c63b0f5` → `census-g14` `b48567f`; `av5-host` `4714e00` splits
from the census line at `65eeee3` (12-06 12:23). All touch only `altivec/`.

**Meets (1) and (3):**
- `altivec/census` `2db450b` (holds `reference` and `emulator` with their
  files unchanged): queue 16, 2026-12-07 09:17 to 09:24 on `rfsh1`, the
  build of `cb010c1` (AVCensus `9c1579a6…`), C1 to C5 for all 13 loads,
  HEALTH PASS, 150 work, 22 trap, 3 differ; after it (`1bc0518` to
  `2db450b`) only this log changed. With AV-1's G5 reference (R1 to R5,
  P1 to P5, SHA-1 `8f2e6b09…`) and AV-4 (50,331,648 cases, 0 mismatches).
- `altivec/av5-host` `4714e00`, host only: AV-5's host part T0 to T4
  (2026-12-06 12:36 to 12:37) and the reserved fields T1 to T6 (2026-12-07
  06:56 to 06:59).

**Does not:**
- `census-chain` `e2ba763` holds G13 (not in `census`): queue 32, step A,
  G00 to G12 passed on `avemu`, G13 failed as written (A3, A4). Its
  withdrawal waits for the owner. `b0-vrsave` and `census-g14` contain it,
  so they do not meet (1) as branches, though B0, B0b, G14, A6 and B2B on
  `avcold` passed. veccmp has not run on the Xbox.
- `platform`'s AltiVec branches (what I know): `av5-emulate` d9 (step A,
  failed at G13), `av6-cold` d11 (step B passed on `avcold`, 12-07 19:45
  to 20:13), `av7-speed` d12 (host test only, not composed). All three
  change XenonPlatform, which the default boots, and are 132 commits
  behind `main`, whose XenonPlatform has `gpu`'s changes since 12-11 10:23:
  a merge gives a XenonPlatform never built or run. That is `platform`'s
  to propose.

**The waiting `avcold` start** would decide AV-1 `B3` (AV-5's own
criterion), veccmp V1 to V7 (AV-6, third part) and `platform`'s M1 and M3
(does the emulation pay on the desktop). Against today's stick (the list
`osx360boot.2026-12-11-hw23-after-restore.md5`, 394 files): `kboot.conf`
`7cc608c9…` is the 21-entry file that `stick-avc.sh` names `KBOOT21`;
`RFSEN.ELF` `19ec648b…`, `XRSN.MKE` `92025222…`, `AVCOLD.ELF` `0967ee15…`,
`XAVC.MKE` `facf6b0a…` and `kboot.conf.before-avcold.bak` are as the
script names them. So its `default` and `restore` steps hold as written;
`stage` is not needed (its `check` would refuse: the names are taken).
My steps are current on `census-g14` `b48567f`: `b2b` `46ec0183` (staged
12-07), `av1-xbox.sh B3`, `veccmp-xbox.sh` (needs its `stage` first).

**The merge branches** (from the tested commit, `a52188e` merged in by a
merge commit, pushed; `altivec/` byte-identical to the tested commit; 0
files outside `altivec/` differ from `main`; no binary, no user name):
- `altivec/main-census` `994af77`. Rerun from it on the G5 (a folder of
  its own, `~/osx360-build/altivec/merge-census-tree` and `-ctree`; load
  0.21): AV-1 three runs SHA-1 `8f2e6b09…`, B1 to B4, R1 to R4, P2 to P4 pass, 0
  differences from the reference; AV-4 K1, K2, E3 to E8 pass, 50,331,648
  cases, 0 mismatches, SHA-1 `d3df880d…` both runs; the census from
  clean: AVCensus `9c1579a6d879e3c93650cb677fe901e5` in all 13 bundles,
  K3 the same 2 reserved slots, the twin's runs identical, and
  `census-decode.py compare` of the sitting's `merged.txt` (SHA-1
  `0b3d39e9…`) against the new twin gives `table.md` byte-identical to
  the record (150, 22, 3).
- `altivec/main-av5-host` `30dc59f`. Rerun from it on the G5
  (`~/osx360-build/altivec/merge-av5-tree`, 12:36 to 12:40, load 0.67 at the
  start): T0 (B1 to B4) and T1 to T4 pass (35 of 35 forms byte-identical,
  4,304 traps in each of two runs, the control without write-back differs in
  29 forms); the reserved fields: two `rsvprobe -record` runs SHA-1
  `e24b066f…` as stored, `rsvcheck words=88 taken=88 equal=88 bad=0` exit 0,
  with `-plant 5` `bad=1` exit 1, `rsvprobe` equal to the stored 06:47 table
  except `emu=takes` on all 78 and `emu_takes=78` (T4 as recorded); AV-4 K1,
  K2 (1,315 and 1,231 instructions), E3 to E8 pass, 50,331,648 cases, 0
  mismatches, `run1.txt` SHA-256 `86734c03…` as stored; AV-1 SHA-1
  `8f2e6b09…`, 0 differences. Two scratch files of the reserved-field run
  were written to `/tmp` on the G5 and removed.
- Both merge into `c5b75d0` without conflict; against each other only
  `altivec/LOG.md` and `altivec/README.md` conflict (text). The merge
  messages: the shared notes folder, `altivec-merges-2026-12-11.md`.

### The account name in a record, and the joined branches (the lead, after 13:30)

**My report of 12:40 said "no user name"; that was wrong.**
`census/results/xbox-link-check.txt`, lines 17 and 18 (an `ls -l` of the
link check's symbol files on the Xbox), held the owner's account name in
the owner and group columns. My scan had looked for the name in the
forms I knew and missed the account's short form. The lead found it; the
repository is public.
- **The fix**, one commit on each branch that changes those two columns
  to `<user>` and nothing else: `8134423` on `main-census` and `a8d2d8d` on
  `main-av5-host`. No checksum file covers that record.
- **`main` `85b96ee` merged into both** (`e2299ef` and `c4c2150`). Then
  `main-census` was merged into `main-av5-host` (`99d3e79`), so the lead
  can take them one after the other without a conflict:
  - `LOG.md`: the census's subsections stay in the AV-3 section, then the
    AV-5 host sections, then one Next step with both lists and a note;
    every line of both sides is kept.
  - `README.md`: the census's two table lines, then the AV-5 host four.
  - The other 84 files of `altivec/` are byte-identical to one of the two
    sides.
- **The check:** the lead's `git grep` (the account's short name, the
  family name, the first name and the home path; the pattern is not
  written here, because it holds them) over `altivec` on both branches
  gives 0 hits. So does a wider pattern that also matches any home path
  under `/home/` or `/Users/`. Both go into `main` `8fce470` (the lead's
  own clean-up) without a conflict.
- **From now on:** no user name or home path in a committed file. Before
  I call a range clean, the grep runs on the branch with the account's
  short form in it. My older branches stay as they are until the owner
  decides about the history. On `census-g14`, `tools/av1-xbox.sh`,
  `b0-xbox.sh` and `b2b-xbox.sh` hold a home path, and the link-check
  record still names the account.
- **Rerun from the joined tree** (`main-av5-host` `99d3e79`, which holds
  `main-census`): on the G5 in fresh folders of mine, 13:37 to 13:40 (load
  0.08 at the start), all PASS: AV-1 B1 to B4, R1 to R4, P2 to P4, three
  runs SHA-1 `8f2e6b09…`, 0 differences from the reference; AV-4 K1, K2, E3
  to E8, 50,331,648 cases, 0 mismatches, `run1.txt` SHA-256 `86734c03…` as
  stored; AV-5 T0 to T4 (35 of 35 forms, 4,304 traps in each of two runs,
  the control differs in 29); reserved fields: recordings `e24b066f…` twice
  as stored, `rsvcheck` 88 of 88 (exit 0), the plant found (`bad=1`, exit
  1), `rsvprobe` as recorded; the census from clean: AVCensus `9c1579a6…` in
  all 13 bundles, K3 the same 2 slots, and the table from the new twin and
  the sitting's record byte-identical to queue 16's (150, 22, 3). The inputs
  of `main-census` `e2299ef` are the same files (the census's side of the
  join; `common/` unchanged in `main`), so this rerun covers it too.

## Next step

- **The merges (2026-12-11, section above):** `altivec/main-census`
  `e2299ef` and `altivec/main-av5-host` `99d3e79` (which holds
  `main-census`) are pushed for the lead, without the account name and
  with `main` `85b96ee` merged in. Nothing more to do unless the lead
  asks.
- **veccmp is built and its G5 reference stored (section above).**
  - It needs a stage and one run on `avcold`, plus one on `avoff` for the
    triage, about 1 minute each.
  - `tools/veccmp-xbox.sh` is written and not run.
  - On the lead's word only; it could share the AV-1 `B3` slot on
    `avcold`.
- **Host-lane pieces of 2026-12-08 written (section above):**
  - G13 withdrawn as a criterion, with the reason;
  - AV-5's close: AV-1 `B3` once on `avcold`, 36 s, AB2 and AB4 amended;
  - the AV-6 hour's run sheet.
  - All of it waits for the lead's word; the AV-1 run needs a sitting on
    `avcold`.
- **Next host-lane work, if asked:**
  - the vector-library comparison for AV-6's third part (vDSP, vImage and
    BLAS, fixed inputs, G5 reference).
- **B2B on `avcold` passed (20:10 to 20:11, build `46ec0183`, section
  above).** The exact per-run `EmulatedCold` +22 is not shown, because the
  desktop was busy. If the lead wants it: `cold` once more on an idle
  `avcold` desktop, about 30 s.
- **Step B stopped at B1 on 2026-12-07 at 19:01, before my runs** (section
  above). The next B needs `platform`'s hook change for the cold case: a
  user `NO_VEC` trap on one of the 22 must end like a vector-unavailable
  exception (its plan of 17:38 in `coordination/notes/lead.md`).
  - At that sitting, `b2b -cold` (CB1, CB2 (i): `EmulatedUser` +22,
    `RefusedNoVec` +0) is the criterion for the change. After it come
    `yield` (YB1) and the default run (BB1 to BB3).
  - `b2b` build `ffcb0c80` and `tools/b2b-xbox.sh` are ready; the hand
    signals in `platform.md` (18:54) stand.
  - The criteria for cold and yield need a second look once the change
    exists. Today's criteria predict outcome (ii) for the hook as it is.
- **B2B is built and run on the G5 (17:30 to 17:35, build `ffcb0c80`).**
  Its criteria for `avtold` (BB1 to BB3, CB1, CB2, YB1, YB2) are written.
- **The A sitting is done for me (15:15).**
  - A0d: D2 failed as written; the run itself showed what D2 was meant to
    check.
  - Census on `avemu`: G00 to G12 pass. G13 stopped on `EmulatedKernel`:
    after an emulated kernel trap, MSR[VEC] is off.
  - A6: pass.
  - The user test that the lead's 15:04 note on `chkfac` asked for is B2B
    (above).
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
- **The census for step A is built and host-tested** (10:53, "The census
  for step A", CC1 to CC6 pass on the host): branch
  `altivec/census-chain`. Its bundles are in `out/census-chain/on/run/` on
  the PC (14 loads, key true, G13 n 10,000), not staged. A sitting with it
  is the lead's and the owner's to place, with platform's XenonPlatform
  0.0.5d8 and its key on; the run step reads XenonPE first (CC4c after each
  load). Nothing of it is on the Xbox.
- **B0 and B0b have run** (11:21 and 11:30): the Xenon's VRSAVE keeps a
  user value (B0b, 4,000 of 4,000, no trap); B0's zeros came from
  `sigsetjmp`'s system call between write and read (H3). VRSAVE is no
  reason to keep B out.
- **G14 has run** (11:57, on the running `rfsen` boot, by the lead's word of
  11:35): supervisor `mtspr`/`mfspr 256` work with VEC off and on, with no
  trap and the patterns read back. VRSAVE has nothing unmeasured left for B.
  The bundles stay in `~/osx360-altivec/chain14-r` (root:wheel), not loaded.
- **AV-1 under B:** criteria AB1 to AB5 ("AV-1 under B"), with the
  capabilities word `0x00060813` to expect. A tool that judges a
  `vlogefp` line element by element (NaN for NaN, estimates within twice
  the bound) is not written yet; for at most 96 lines, a check by hand
  works.
- **My parts in the A sitting** (run sheet steps 2 and 4), only after the
  owner's go as the lead passes it on, each under my claim:
  `tools/av1-xbox.sh A0d` on `avoff`. On `avemu`: `census-sitting.sh pre`,
  then `run G00` to `run G13`, each after `platform`'s count read of the one
  before, then `tools/av1-xbox.sh A6`, `health`, `merge`. `CENSUS_OUT` is
  the census-chain worktree's `out/census-chain/on`, and `CENSUS_RDIR` is
  `osx360-altivec/chain-r`.
