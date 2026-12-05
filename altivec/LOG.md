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

## Next step

Build and check on the G5, run, store the reference, run the proof. Then the
source study of the brief.
