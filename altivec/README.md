# AltiVec reference test (track AV)

Task AV-1 of the grand plan: a test program that runs every AltiVec
instruction on fixed inputs, and its results on the Power Mac G5, stored as
the reference. The same program is meant to run on the Xbox 360 later (task
AV-3), where the processor's vector unit (VMX128) is not the same as AltiVec.

Owner of this folder: the `altivec` thread. Log: `LOG.md`.

| File | What it is |
| --- | --- |
| `instructions.tsv` | The instruction list: 159 instructions, 175 mnemonic forms, each with its source page and opcode numbers |
| `src/gen.c` | Build step: writes one stub per form and immediate from the list (459 stubs) |
| `src/harness.s` | Loads the inputs, runs one stub, stores what it left |
| `src/avtest.c` | The test program: inputs, signal handling, output |
| `Makefile`, `tools/check-build.sh` | Build on the G5 and the build checks |
| `reference/g5.txt` | The reference: the output of `avtest` on the G5, with `.sha256`, `.sha1`, `.md5` |
| `tools/avcompare.py` | Compares an output with the reference, line by line |
| `tools/avcheck.py` | Checks that an output of the G5 is complete (criteria R1 to R4 of the log) |
| `tools/avmodel.py` | Checks 76 forms against a second description, written after the manual's pseudocode |
| `tools/prove.py` | Plants errors and checks that the comparison reports them |
| `tools/g5-run.sh` | All of it in one command: build, run three times, fetch, check |
| `tools/pdftext.py`, `tools/extract_list.py` | How the list was read from the manual |
| `VMX128-SOURCES.md` | The source study: what is published about VMX128 against AltiVec, each line marked as read, computed or guess |
| `tools/vmx128_overlap.py` | For the study: checks the list against the published VMX128 encodings |
| `emu/av_emu.c`, `emu/av_emu.h` | Task AV-4: the emulator for the instructions the console may lack, plain C for the kernel |
| `emu/emutest.c`, `emu/harness.s`, `emu/Makefile` | Its test on the G5 against the real instructions, and the kernel checks |
| `emu/results/` | The outputs of the G5 run of 2026-12-06 (`run1.txt` with its SHA-256) |
| `tools/g5-emu.sh`, `tools/emucheck.py` | The emulator test in one command, and the check against the criteria of the log |
| `census/DESIGN.md` | Task AV-3 prepared: how a kext can ask the console which instructions exist without taking the kernel down, and every way it still could |
| `census/` (kext `AVCensus`, `twin.c`, `words.awk`, `harness.s`, `census_core.c`) | The census kext, loaded by hand only in a sitting, and its twin for the G5 |
| `census/results/` | The G5 build checks and the twin's output, the reference for the census (with its MD5) |
| `tools/g5-census.sh`, `tools/census-decode.py` | The census build on the G5 in one command (13 bundles, one load each, and the twin over the same ranges), and the decoder, merge and comparison of the kext's `ioreg` output |
| `tools/census-sitting.sh` | The census on the Xbox from the PC: `stage` (copy, no-load link check), `pre` (P1 to P3), `run G` (one load, its record kept on the PC, desk notes), `merge` |
| `avtest -trap NAME`, `-trap-emu`, `-trap-nowrite`, `-list-emu` | Task AV-5, host part: chosen forms forced to trap, emulated by AV-4's emulator in the SIGILL handler |
| `tools/g5-trap.sh`, `tools/trapcheck.py`, `emu/results/g5-trap.txt` | That test on the G5 in one command, its check (criteria T1 to T4 of the log) and the passing run |
| `emu/emubench.c`, `emu/benchsub.s`, `tools/g5-bench.sh`, `emu/results/g5-bench.txt` | The speed of one instruction on the G5: real, emulated, and a trap round trip |
| `emu/KERNEL-DESIGN.md` | Task AV-5: the design of the emulator in Tiger's kernel, and what the census must answer first |
| `tools/vecscan.py`, `tools/vecscan-summary.py`, `tools/vecclosure.py`, `tools/stubnames.py`, `results/leopard-vecscan-2026-12-12/` | The AltiVec words in the programs, libraries, kernel and kexts of a start, counted in place on the G5 (Leopard 10.5.8 and Tiger 10.4.11), with the capability evidence per function, the words per mnemonic, and per program the trapping words in everything it loads; the tables |

## The instruction list

Source: chapter 6, "AltiVec Instructions", of the "AltiVec Technology
Programming Environments Manual", as it is bound into `PPCISA.pdf` of Apple's
"PowerPC Help" (Shark 4.7.0, CHUD tools) on the G5:

    /Library/Application Support/Shark/Helpers/PowerPC Help.app/Contents/Resources/PPCISA.pdf

Each line of `instructions.tsv` is one instruction page of that chapter. The
mnemonic, the form, the operands, the two opcode numbers and the page numbers
are read from the page by `tools/extract_list.py`; nothing in those columns is
written from memory. The last column repeats the page's encoding figure. The
titles are as printed, with the manual's own printing errors (`vmaxub` is
titled "Vector Maximum Signed Byte").

Two columns are this project's choice and not the manual's: `imm`, the values
of the immediate that are tested (all that the manual allows), and `test`, the
kind of test.

Every instruction word is checked twice at build time (`make check`): against
the word the G5's assembler produces for the mnemonic, and against the name
the G5's disassembler gives the word. The list, the assembler and the
disassembler agree on all 459 stubs.

To write the list again:

    g5$    python tools/pdftext.py ".../PPCISA.pdf" ppcisa.txt
    linux$ tools/extract_list.py ppcisa.txt > instructions.tsv

## How a run works

`gen` writes each form as a stub of two words: the instruction, then `blr`.
The registers of the instruction under test are fixed:

    vD = v3   vA = v4   vB = v5   vC = v6   vS = v4   rA = r6   rB = r7

For each run `av_run` (`harness.s`) loads v3 to v6, VSCR, CR, r6 and r7 from
memory, calls the stub, and stores CR, VSCR and v3 to v6 back. Nothing else
runs in between, so no library code can touch a vector register on the way.
`avtest` then prints one line.

Each line starts from the same state: v3 = `d0 d1 .. df`, an operand the form
does not use holds `a0..`, `b0..` or `c0..`, VSCR is 0 or NJ, CR is all zeros
on one run and all ones on the next. After the run the program checks that
only the result changed, and says so on the line if something else did
(`a!=`, `cr=`, `vscr=` and so on; the reference has none).

**A signal ends one run, not the program.** `SIGILL`, `SIGBUS`, `SIGSEGV`,
`SIGFPE`, `SIGTRAP`, `SIGEMT`, `SIGSYS` and a 60-second alarm are caught, the
line says `TRAP` with the place (`at=insn` is the instruction under test,
`at=harness+0x..` is one of the harness's own instructions), and the next run
starts. Two self-tests at the start of every output prove it: a stub with the
all-zero word (`TRAP ILL`) and a load from page zero (`TRAP MEM`).

The harness itself needs `lvx`, `stvx`, `mfvscr`, `mtvscr` and access to
VRSAVE. The `pre` lines at the start run each of them alone and say which the
processor refuses.

### Inputs

All inputs are fixed and are printed at the top of every output (`in v000
...`, 288 vectors).

| Kind of test | Inputs | Lines in the reference |
| --- | --- | --- |
| `int` (127 forms) | 162 pairs: every pair of two values out of 16 edge values, for bytes, half words and words (zero, one, largest and smallest signed and unsigned and their neighbours, values that saturate, the limits of the next smaller size, alternating bits); patterns; every shift count; 32 pseudo-random pairs. Forms with an immediate: every value of it on 8 vectors | 19,746 |
| `fp` (18 forms) | 288 pairs or triples: every pair of two values out of 32 (zeros, denormals, smallest and largest normals, 1, values next to 1, values around 2^31 and 2^24, infinities, quiet and signalling NaNs); 32 pseudo-random. In both modes, `nj=0` and `nj=1` | 8,466 |
| `fpest` (4 forms) | 48 vectors, both modes | 388 |
| `fx2fp`, `fp2fx` (4 forms) | Every scale 0 to 31 on 12 or 16 vectors, both modes | 3,712 |
| `bitshift` (`vsl`, `vsr`) | Every shift count with three shapes of vB, on 4 values | 194 |
| loads, stores, `lvsl`, `lvsr` | Every low four bits of the address, formed in three ways (rA + rB, rA + rB with a wrapping sum, rA field 0) | 576 |
| `dst` and friends | Every stream number; only "no trap" can be seen | 21 |
| `mfvscr`, `mtvscr` | The four states of NJ and SAT; writes with reserved bits set | 16 |

Every form that computes a vector from vectors or an immediate also has one
line that starts with SAT set (`sat0=1`), because SAT is sticky. The pseudo-random values come from xorshift32 (shifts 13, 17, 5)
with seed `0x0A17EC01`.

### Output

    # ...                          comment, not compared
    format 1
    stubs n=459 crc=... changed=0  the stubs as they are in memory
    inputs n=288 crc=...
    in v000 <32 hex digits>        an input vector
    <key> > <result>               a run that must match exactly
    <key> ~ <result>               a run of an estimate instruction
    end lines=N traps=N            N = the file's lines that are not comments

A key is the mnemonic, then `i=` (the immediate), `nj=` (the mode, only on
floating-point forms), `sat0=1`, and `a=`, `b=`, `c=` (the inputs in vA, vB,
vC, by name). A result is `d=` (v3 after the run), `sat=` (VSCR[SAT] after
the run) and on record forms `cr6=` (CR field 6); for stores `mem=` (48 bytes
around the address); or `TRAP ...`.

Three things are not compared exactly, each for a reason the manual gives:

- **Estimates** (`vrefp`, `vrsqrtefp`, `vexptefp`, `vlogefp`): the manual
  says the value "may vary between implementations". Their lines have `~`.
  `avcompare.py` accepts a difference of up to twice the manual's error bound
  and counts it as "estimate differs".
- **Element loads** (`lvebx`, `lvehx`, `lvewx`): the manual defines only the
  loaded element. The line shows the other bytes as `..`; a `#raw` comment
  under it holds what the G5 left there (the whole quadword).
- **`vsl` and `vsr`** with different shift counts in the bytes of vB: the
  manual leaves the result undefined. 32 such runs of each are in the output
  as `#undef` comments (64 lines).

### Options

    avtest [-s] [-only NAME]... [-skip NAME]... [-list]

`-s` flushes and syncs the output before each instruction starts, so that the
last line of the file names the instruction if the machine stops. `-skip`
leaves an instruction out, `-only` runs a few. `-list` prints every stub and
its word. `-swap NAME OTHER` is a self-test: it runs NAME's tests with OTHER's
stub (`tools/prove.py` uses it).

## Build, run, compare

On the Linux computer, one command does everything on the G5 (in
`~/osx360-build/altivec/` only) and checks the result:

    altivec/tools/g5-run.sh

By hand, on the G5:

    make clean all          # gcc-4.0, MacOSX10.4u.sdk, -force_cpusubtype_ALL
    build/avtest > run.txt

Compare, on the Linux computer:

    tools/avcompare.py reference/g5.txt run.txt             # exit status 0: no difference
    tools/avcompare.py --table reference/g5.txt run.txt     # one verdict per instruction
    tools/avcompare.py --subset reference/g5.txt part.txt   # for a run with -only or -skip

The table's verdicts are the ones task AV-3 asks for: works, estimate differs,
wrong result, traps, not run.

## The reference

`reference/g5.txt`: 33,811 lines, 33,422 of them not comments, 33,119 results
of the 175 forms. Machine: Power Mac G5 `PowerMac11,2`, "PowerPC G5 (1.0)",
`hw.cpusubtype` 100, Mac OS X 10.5.8, on 2026-12-05. Checksums are beside it:

    sha256sum -c g5.txt.sha256      # on Linux
    openssl sha1 g5.txt             # on the Macs, compare with g5.txt.sha1

A run takes 0.3 seconds on the G5.

## The console (for task AV-3)

Read in the driver source, not tried: this thread does not use the Xbox.

- **What the kernel refuses.** `XenonPlatform` replaces the kernel's
  `grade_binary` and refuses a Mach-O CPU subtype of 7400, 7450 or 970
  (`XenonPE_Patcher.cpp`, commit `3be406d`). `avtest` has subtype ALL (0):
  `make check` fails otherwise. Not read: what the kernel's own grader accepts
  on a processor reported as a G3.
- **The dcbz patcher** rewrites every word `w` with `(w & 0xFF0007FF) ==
  0x7C0007EC` in executable pages. `gen` refuses a stub of that shape, the
  inputs are in the data segment, and the `stubs` and `inputs` lines of the
  output would show a change.
- **Built for Mac OS X 10.4** (`MacOSX10.4u.sdk`, deployment target 10.4, only
  `libSystem`), but run only on 10.5.8. It has never run on 10.4.11.
- **VRSAVE.** Mac OS X keeps a vector register across a context switch only
  if its VRSAVE bit is set. Without it the register comes back as
  `0x7FFFDEAD` (seen on the G5, log). The harness sets VRSAVE to all ones for
  each run. Whether the console's kernel does the same is a question for task
  AV-2.
- **Signals.** A bad address is `SIGBUS` or `SIGSEGV` depending on the system
  version; the output says `MEM` for both.
- **A panic leaves nothing behind**, so run it there as
  `./avtest -s > file` and read the file's last line after a stop.

## What the test does not cover

- Other registers than v3 to v6, r6 and r7, and a destination that is also a
  source.
- Encodings the manual does not list: reserved fields that are not zero,
  immediates outside the tested range.
- What `dst`, `dstt`, `dstst`, `dststt`, `dss` and `dssall` do to the cache.
  Only a trap would be seen.
- Little-endian mode, and a 64-bit process.
- Speed.
