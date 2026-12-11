# AV-3 prepared: a census that cannot take the kernel down (design)

Task 3 of `docs/threads/altivec.md`, written 2026-12-06 10:25 to 10:45 by the
`altivec` thread. **Design only: no code yet, nothing built, nothing run on
the Xbox.** Sources:
- Tiger's kernel source, xnu-792.24.17, read on GitHub
  (`apple-oss-distributions/xnu`; paths below are under `osfmk/ppc/`).
- The Xbox's own kernel binary: the G5 copy `~/osx360-build/kernel/mach_kernel.tiger`,
  MD5 `def99c6ef0231ea3c2a627dd26201371`, the same as in
  `osx360-drivers/docs/gpu-panic-and-interrupts.md`. Read with `nm` and
  `otool` (another thread's folder, read only).
- `XenonPlatform` source, read only.

## 1. Answer: a safe way exists on every path that was read

There are risks left, and they come from how the Xenon behaves, which is not
known (section 4). The test is kernel code that provokes traps. The sitting
must expect a panic.

## 2. The mechanism (read)

| Step | Read where |
| --- | --- |
| A program exception goes to `Emulate`, and then to `Emulate64` on a 64-bit processor | `lowmem_vectors.s:2123`; `Emulate.s:64-67` |
| `Emulate64` handles only `dcba` and `mcrxr`; every other illegal word goes through `a64PassAlong` as `T_PROGRAM` (`XenonPE_Patcher.cpp:343-380` only counts it) | `Emulate64.s:78-107`, `:841` |
| **Vector unavailable with `featAltivec` off is turned into `T_PROGRAM` with the illegal-instruction code. `vec_switch` does not run** | `lowmem_vectors.s:3021-3030` (`PassUpVMX`) |
| `thandler` takes a supervisor trap on the current kernel stack (not the interrupt stack) and calls `trap()` with interrupts still off | `hw_exception.s:93-206` |
| `trap()` calls `perfTrapHook(trapno, ssp, dsisr, dar)` first. If the hook returns `KERN_SUCCESS`, trap() returns `ssp` and nothing else runs | `trap.c:138-139`. Binary: `_trap` at 0xa7d18 is `lis r2,0x36; lwz r12,0x39cc(r2)`, then `bctrl` at 0xa7d40 and `beq` to the return |
| `_perfTrapHook` is a data word at 0x003639cc | `nm mach_kernel.tiger` |
| Savearea: `save_srr0` at 0x180, `save_srr1` at 0x188, `save_exception` at 0x1B8 (64-bit fields, so the low word is +4) | `savearea.h`, struct `savearea`; the binary reads 0x188/0x18C at 0xa7d4c |
| After `trap()` returns, `thandler` turns off VEC, FP and EE; for a return to supervisor state `thread_return` goes straight to `chkfac`, with no AST check and no thread switch (read 11:59) | `hw_exception.s:207-235` |
| On the way out, `chkfac` sets MSR[VEC] in the returning SRR1 only for the owner of the vector unit (`VMXowner`). After a trap the probe comes back with VEC off. No vector instruction runs there | `hw_exception.s:1065`, `:1243-1380` |
| With `featAltivec` off, the exception entry and exit skip all vector code (`bf featAltivec,noavec`) | `lowmem_vectors.s:2047`, `:3457` |

**The probe**, one word at a time:
1. Interrupts off (`ml_set_interrupts_enabled`, already imported by
   `XenonSMPProbe`). One processor.
2. Check that `_perfTrapHook` is 0. Check that the two words at 0xa7d18 are
   `0x3C400036 0x818239CC`. If either check fails, refuse to run. The
   addresses come from the plist and are made by the build script from
   `nm` of the same kernel binary. So the kext needs **no new symbol
   import** (CLAUDE.md, section 12).
3. Set the hook to the census handler. The handler acts only when all of
   these hold: SRR0 low word == the address of the probed word, SRR1 shows
   supervisor mode, and `save_exception` == trapno (a layout check). It then
   records trapno and SRR1, sets SRR0 += 4, and returns `KERN_SUCCESS`. For
   anything else it returns `KERN_FAILURE`, so the kernel handles it as
   today.
4. The assembler harness saves r1, r2, r13-r31, CR and LR at a fixed
   address. It sets MSR[VEC] with `mfmsr`/`mtmsr`/`isync` and reads it back.
   If VEC is not set, it records "VEC off" and skips the word. It points
   the GPRs named by bits 11-15 and 16-20 at a scratch page, so that a word
   the Xenon decodes as a load or store hits only that page. It runs the
   word, sets VEC again, and restores all saved registers from the fixed
   address.
5. Hook back to 0, VEC off, interrupts back on.

**Order.**
- **Phase A, traps only:** the probe runs no vector instruction except the
  probed word. First `mfvscr`, `mtvscr`, `vpkpx`, `dssall`, then `lvx`,
  `stvx`, `vxor`, then the rest of the 175 forms of `instructions.tsv`, by
  kind. **One load per group** (added 13:16, the lead's check of 12:59): the
  plist gives the range (`AVCensusFirst`, `AVCensusCount`, `AVCensusPhaseB`),
  eleven groups for phase A and phase B in a load of its own, so that a stop
  names its group (`LOG.md`, "The census in groups").
- **Phase B, results:** only if `lvx`, `stvx`, `mtvscr` and `mfvscr` ran.
  Only words that ran in A. Fixed inputs and NJ=1. Records vD, VSCR, CR and
  32 bytes of scratch.
- **The G5 twin:** the same harness built as a user program (without
  `mtmsr`) gives the reference records for B.
- **Output:** records as an `OSData` property of the `AVCensus` service, read
  with `ioreg` (a look). A host script decodes both sources into the same
  lines.

## 3. What each outcome means for AV-2

- **None of the four supervisor instructions traps, and their results match
  the G5:** `featAltivec` can be tried in a sitting. That is AV-2's work.
- **One of them traps:** the kernel must not set `featAltivec` as it is. The
  `platform` thread decides between patching those sites and dropping AV-2.
- **VEC cannot be set:** there is no VMX in supervisor use at all. The track
  stops there.

## 4. Every way the test could take the kernel down

1. The Xenon raises an exception other than program or vector unavailable
   for a missing word, for example 0x1600 or 0x1700, or one the table does
   not have. 0x1600 goes to `AltivecAssist`, which itself runs `mfvscr`,
   `mtvscr`, `stvxl`, `lvxl` and `vslw` (`AltiAssist.s:64-80`). 0x1700 goes
   to `PassUpRupt`. **Not known.** Phase A runs on registers nobody set, so
   a denormal input with NJ=0 cannot be ruled out there.
2. The Xenon decodes a word as some other instruction. If it writes memory
   outside the scratch page, or a register the harness does not restore (an
   SPR), state is corrupted. **Not known.** The register setup in step 4
   covers loads and stores addressed with (rA|0)+rB.
3. A machine check: not expected, not excluded.
4. A trap at any address other than the probed word: in the harness, the
   hook, or a probe that comes back with VEC off. That is a normal kernel
   trap and a panic. The design keeps vector instructions out of the
   harness in phase A, and sets VEC again after every probe.
5. Another processor or CHUD using the hook: the run requires one processor,
   and step 2 refuses if the hook is not 0.
6. A different kernel: step 2 refuses if the words at 0xa7d18 differ.

## 5. State

- Design: `b430082` (10:45).
- The kext, the G5 twin, the decoder and the G5 build from clean:
  `1a5c2f9` (11:58). Results and pass criteria: `LOG.md`, section
  "AV-3 prepared".
- Tiger's no-load link check on the Xbox: allowed by the lead at 11:33
  (`coordination/notes/altivec.md`); passed at 12:22 for the one-load build
  (`LOG.md`).
- One load per group (13:16): built and checked on the G5 at 13:11 (`LOG.md`,
  "The census in groups"); Tiger's link check passed at 13:31 for all 13
  bundles.
- The census itself: only in a sitting with the owner at the console.
