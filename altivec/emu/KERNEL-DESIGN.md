# AV-5: the vector emulator in Tiger's kernel (design)

Task 4 of `docs/threads/altivec.md`, item 2, written 2026-12-06 12:44 to
12:48 by the `altivec` thread. **A design: nothing of it is built, nothing
ran in a kernel.** It is for the `platform` thread, which owns
`XenonPlatform`; this thread does not change it.

Marks used below:
- **read**: read in a source named with file and line. Tiger's kernel source
  is xnu-792.24.17, read on 2026-12-06 between 10:00 and 10:45 on GitHub
  (`apple-oss-distributions/xnu`; paths under `osfmk/ppc/`), under the
  owner's yes of 09:49; nothing saved. The line numbers are those in
  `coordination/notes/platform.md` (entry of 10:08) and `census/DESIGN.md`.
- **binary**: read with `nm` or `otool` in the G5 copy of the Xbox's kernel,
  `~/osx360-build/kernel/mach_kernel.tiger`, MD5
  `def99c6ef0231ea3c2a627dd26201371` (checked 12:44).
- **measured**: on the G5 in user mode (`LOG.md`, "AV-5, host part").
- **not known**: none of the above. Each such point says what would settle
  it.

The SDK in the build tree (`MacPPCKernelSDK/Headers`, and the 10.4u SDK's
`Kernel.framework`) has `ppc/proc_reg.h` and `ppc/machine_routines.h` but
**no** `savearea.h`, `exception.h` (`per_proc_info`) or `thread.h`
(`facility_context`) (listed 12:43). So every offset into those structures
below comes from the source and must be checked in the binary before use,
as the census does for `save_srr0` (`census/DESIGN.md`, section 2).

## 1. When the emulator is needed

Today `featAltivec` is off on the Xbox, so every vector instruction in user
mode raises vector unavailable, which `PassUpVMX` turns into `T_PROGRAM`
with the illegal-instruction code and a `SIGILL` (**read**,
`lowmem_vectors.s:3021-3030`). No vector code runs at all, and an emulator
for 32 forms would not change that.

The emulator is for the state after AV-2: `featAltivec` on, the instructions
the Xenon has run in the unit, and only the missing ones trap. AV-2 is
possible only if the census finds that `mfvscr`, `mtvscr`, `vpkpx` and
`dssall` work in supervisor mode (`census/DESIGN.md`, section 3). Everything
below assumes that.

## 2. Where the trap arrives

**Read** (all in `osfmk/ppc/`):

1. The program exception (0x700) goes to `Emulate` (`lowmem_vectors.s:2123`),
   on a 64-bit processor on to `Emulate64` (`Emulate.s:64-67`).
2. `Emulate64` (`a64HandleProgramInt`) emulates only `dcba` and `mcrxr`;
   every other illegal word goes through `a64PassAlong` as `T_PROGRAM`
   (`Emulate64.s:78-107`, `:841`). On the Xbox the firmware has replaced the
   three-word diag check at `_Emulate64` + 0x5C with no-ops, and
   `XenonPE_Patcher.cpp:345-380` can put a counter there.
3. `thandler` (`hw_exception.s:93-206`) calls `trap(trapno, ssp, dsisr, dar)`.
4. `trap()` calls `perfTrapHook(trapno, ssp, dsisr, dar)` **first**; if it
   returns `KERN_SUCCESS`, `trap()` returns `ssp` and nothing else runs
   (`trap.c:58`, `:138-139`). **Binary**: `_perfTrapHook` is the data word
   at 0x003639cc; the load in `_trap` is at 0xa7d18
   (`0x3C400036 0x818239CC`), `bctrl` at 0xa7d40.
5. Without the hook, a user illegal instruction becomes
   `EXC_BAD_INSTRUCTION` with subcode `save_srr0` (`trap.c:509-523`).

**The proposal**: the emulator is a C function on `perfTrapHook`. It acts
only when all of these hold, and returns `KERN_FAILURE` otherwise, so the
kernel goes on as today:
- `trapno` is `T_PROGRAM`;
- `save_srr1` (savearea + 0x188, low word + 4) has MSR[PR] set (user mode)
  and the program-interrupt reason "illegal instruction" (`SRR1_PRG_ILL_INS`,
  the bit `trap.c:509-523` tests; its value is in the source, not copied
  here: check it there);
- the word at `save_srr0` has primary opcode 4 or 31 and `av_emu` takes it.

Then it emulates (section 3), sets `save_srr0` += 4 and returns
`KERN_SUCCESS`.

Why the hook and not `_Emulate64`: the hook is C with the savearea pointer,
after the kernel has made a normal C environment (kernel stack, savearea);
`Emulate64` runs earlier in assembler, where the register and translation
state was not read. The hook has one owner at a time: CHUD (Shark) sets and
clears it too (`chud/chud_osfmk_callback.c:225`, `:235`). The emulator must
refuse to install itself if the word is not 0, and must chain to nothing.

**Not known** (what settles it):
- Whether the Xenon raises a program exception with `SRR1_PRG_ILL_INS` for a
  missing vector word at all, or vector unavailable, 0x1600, 0x1700, another
  vector, or nothing (a wrong result). **The census, phase A.**
- Whether `save_srr0` still points at the word when the hook runs. Very
  likely (`trap.c` uses it as the subcode), but the path between
  `a64PassAlong` and `trap()` was not read. The census checks it in
  supervisor mode (its hook acts only when SRR0 equals the probed address).
- How the hook reads the user's word. `copyin` (**binary**: `_copyin` at
  0xab540) with interrupts as `thandler` leaves them: for a supervisor trap
  they are off (`hw_exception.s:93-206`, read for the census); for a user
  trap, whether `trap()` or `thandler` enables them before the hook was not
  re-read. Whether `copyin` may run with interrupts off was not read. Read
  `trap.c:100-200`, `hw_exception.s:93-206` again, and `movc.s` (`copyin`).
  `Emulate64` itself loads the instruction to check for `dcba`; whether it
  leaves the word anywhere in the savearea was not read.

## 3. Where the thread's vector registers are at the trap

**Read**: lazy switching. Each processor has one owner of its vector unit,
`VMXowner` in its `per_proc_info`; it points to a thread's facility context.
`chkfac` on the way out of the kernel sets MSR[VEC] in SRR1 only for the
owner (`hw_exception.s:1065`, `:1243-1380`). A thread that is not the owner
gets vector unavailable on its first vector instruction, and `vec_switch`
(`cswtch.s`, around `:1250-1560`) saves the old owner's registers and loads
the new one's. A context is saved according to VRSAVE (comment before
`cswtch.s:1089`): only registers whose VRSAVE bit is set go into the
savearea (`savearea_vec`, `savearea.h:245-287`: `save_vrvalid`, `save_vr0`
to `save_vr31`); on loading, a register not valid in the savearea gets the
fill value 0x7FFFDEAD (`cswtch.s:1505-1549`; **measured** in AV-1: a
register not marked in VRSAVE comes back as 0x7FFFDEAD after a switch).

**Measured** on the G5 (user mode, `LOG.md`): the saved state follows the
VRSAVE of the moment it was saved. In each benchmark run the first trap
found a context without all registers although VRSAVE was all ones at the
trap, because the state had been saved earlier under another VRSAVE.

So at the trap there are two cases:

| Case | Where the 32 registers are | How to tell |
| --- | --- | --- |
| A. The trapping thread owns the unit on this processor | live in the unit; the savearea, if any, is stale | `VMXowner` of this processor == the thread's context (the `curctx` of `thread->machine`) |
| B. It does not (it has not used the unit since it last lost it) | in `find_user_vec(thread)`, valid where `save_vrvalid` has the bit | otherwise |

Case B can happen only if the Xenon raises "illegal" for the missing word
without checking MSR[VEC] first (an unknown opcode cannot be known to be a
vector instruction). If the Xenon checks VEC first, a non-owner gets vector
unavailable, `vec_switch` makes it the owner, the word runs again and traps
in case A. **Not known**: which, for each missing form. The census runs in
supervisor mode with VEC set, so it does not answer this; a user-mode test
with VEC off would (section 7).

**Binary**: Tiger exports `_vec_save` (0xa9f60), `_toss_live_vec` (0xaa4c0),
`_find_user_vec` (0xa70e4), `_find_user_vec_curr` (0xa7144), `_vec_switch`
(0xaa120), `_cpu_number` (0xafe80), `_current_thread` (0xaff00),
`_PerProcTable` (0x365000), `_real_ncpus` (0x3622e4).

### Two ways to reach the registers

**Way 1, through the savearea (as the kernel's own `thread_setstatus`
does)**. **Read**: `status.c:358-410` (read: `vec_save(curctx)`, then
`find_user_vec`) and `status.c:913-953` (write: `toss_live_vec(curctx)`
first, then the registers and `save_vrvalid` into the user `savearea_vec`,
allocated if missing, VSCR into the general savearea). For the emulator:
1. `vec_save(curctx)`: the live registers into the savearea, by VRSAVE;
2. `find_user_vec(thread)`; copy the valid registers into `av_vstate`, the
   fill value for the others;
3. `av_emu`;
4. vD into the savearea and its `save_vrvalid` bit set;
5. `toss_live_vec(curctx)`: the unit no longer holds this thread's
   registers, so the next vector instruction raises vector unavailable and
   `vec_switch` loads them from the savearea.

Exact only for registers marked in VRSAVE: a register the program uses but
did not mark is not saved by step 1, and the emulator reads the fill value
where the real instruction would read the live value. (After a context
switch the program would lose that register anyway, but the emulated result
would be wrong even without one.) It costs a second exception per trap
(vector unavailable) and up to 32 stores and 32 loads.
Whether `vec_save`, `toss_live_vec` and `find_user_vec` may be called with
interrupts off, from the trap path, was **not read**; `status.c` calls them
in thread context.

**Way 2, in the unit (case A only)**: with interrupts off, check that this
processor's `VMXowner` is the thread's context, set MSR[VEC] (`mfmsr`,
`mtmsr`, `isync`, as the census harness does), store vA, vB, vC with `stvx`
into a 16-byte aligned buffer on the kernel stack, `av_emu` on a state that
holds only those, load vD with `lvx`, clear MSR[VEC]. One exception per trap,
no savearea traffic, exact for every register whatever VRSAVE says. It needs
a table of 32 `stvx` and 32 `lvx` stubs (the register number is in the
word). `av_emu` reads only vA, vB, vC and VSCR and writes only vD and VSCR
(`av_emu.c:326-368`), so the hook copies those three registers into an
`av_vstate` at their own numbers and loads back only vD. In case B, fall back to way 1, or (simpler, at first)
refuse: `KERN_FAILURE`, so the thread gets its `SIGILL` as today.

**Proposal: way 2, with case B refused at first.** It needs from the census
that `lvx`, `stvx` and setting MSR[VEC] work in supervisor mode (the census
phase B needs exactly those).

The offsets of `VMXowner` in `per_proc_info` and of `curctx` in the thread
are in `exception.h` and `thread.h`, which were not read for this. **Not
known**; read them, then check them in the binary in a routine that uses
them (`chkfac`, `vec_switch`), as the census does for `save_srr0`.

## 4. VRSAVE and VSCR

**Read**: on every exception with `featAltivec`, `xcpCommon` saves VSCR
into `save_vscr` (savearea, `savearea.h:152-154`; VSCR is word 3,
`status.c:379`) and VRSAVE into `save_vrsave`, then sets VSCR to NJ=1, SAT=0
and VRSAVE to 0 for the kernel (`lowmem_vectors.s:2045-2064`; it uses v0
and v1 and puts them back, `:2050-2062`). The exit loads both back
(`:3262-3275` 32-bit, `:3444-3465` 64-bit). The offsets of `save_vscr`
and `save_vrsave` are in `savearea.h:152-154`; they are not repeated here
because they were not checked in the binary: check them in the exception
entry code (`xcpCommon`) before use.

So the emulator:
- reads VSCR as `ssp->save_vscr[3]` (NJ and SAT), never with `mfvscr` (in
  the kernel VSCR is the kernel's NJ=1);
- writes VSCR back into `ssp->save_vscr[3]`: SAT is sticky (`av_emu` ORs
  it), `mtvscr` replaces NJ and SAT; the exit path's `mtvscr` puts it into
  the unit;
- emulates `mfvscr` from `ssp->save_vscr[3]` into vD;
- leaves VRSAVE alone: no instruction of the set writes it, and the kernel
  restores it on exit from `save_vrsave`. Way 2 works while VRSAVE is the
  kernel's 0; with interrupts off nothing saves the unit in between.

## 5. Cost per trap

**Measured on the G5** (user mode, 2.0 GHz; `LOG.md`): the real instruction
0.5 ns (1 cycle) for the 27 compute forms, 5 to 5.5 ns for the stream and
VSCR forms; `av_emu` 17 to 450 ns (34 to 900 cycles; good to about a
quarter, it depends on where the object is placed); a trap round trip
through a user signal handler 37 to 41 µs, of which the emulation is about
2 µs; one `getppid` system call 1.6 µs.

**Not measured, and not known**: the kernel path. It has no signal frame
and no sigreturn, only the exception entry and exit (with `featAltivec`, a
VSCR and VRSAVE save and restore), `Emulate64`'s dispatch, `thandler`,
`trap()`, the hook's checks, `copyin` of one word, `av_emu`, and in way 2 up
to three `stvx` and one `lvx`. On the G5 a system call round trip (1.6 µs)
is the nearest measured thing; a guess for the hook path is a few µs, that
is thousands of times the real instruction. On the Xenon (in-order, 3.2 GHz)
every part of it is not known. **AV-7 must measure it on the Xbox**, with a
counter in the hook and a test that runs one form in a loop.

What follows for programs: a form that a program runs in an inner loop
(`vmsum*`, `vmul*` in codecs and graphics) will be thousands of times
slower; a form that runs rarely (`mtvscr`, `mfvscr`, `dss` at the end of a
routine) will not be noticed. Which forms Tiger's own frameworks run, and
how often, is AV-7's question.

## 6. Six processors

- **The hook word is global**; all six hardware threads call the same
  function. `av_emu.o` has no writable data (`nm -m`, `size`: only
  `__text`, `__cstring`, `__const`, checked 12:45), and its largest stack
  frame is 192 bytes, so it may run on all of them at once. The hook's own
  buffers must be on the kernel stack (not static, as in the user-mode
  harness), and any counter per processor or atomic.
- **Lazy switching across processors**: `VMXowner` is per processor; a
  thread's context can still be live in the unit of the processor it last
  used the unit on. Way 2 only acts when this processor is the owner, with
  interrupts off, so the thread cannot move during the hook. Way 1 calls
  `vec_save`, whose handling of a context live on another processor
  (`VMXsync`, `VMXcpu` in the facility context) was **not read**.
- **The Xenon's unit**: three cores, two hardware threads each. Whether each
  hardware thread has its own vector registers and VSCR, as the kernel's
  per-processor ownership assumes, is **not known** here (the
  `VMX128-SOURCES.md` documents would say; not re-read).
- **The rule of this project**: six processors are proven only on the
  `smp6c` profile and panicked twice under `gpudev` (CLAUDE.md, section 12).
  The emulator must first be tested with one processor, then on `smp6c`
  with a test that traps on every processor at once.
- **CHUD**: if Shark is started, it takes the hook word over. The emulator
  must find its word changed and stop, not crash (check the word on every
  install and remove; log it).

## 7. What the census must answer before this is built

1. **Which exception** each of the 32 forms raises on the Xenon (or none),
   and the SRR1 bits with it: phase A.
2. **Whether SRR0 points at the word** (the census hook checks it).
3. **The four supervisor instructions** `mfvscr`, `mtvscr`, `vpkpx`,
   `dssall`: without them AV-2 cannot set `featAltivec`, and without
   `featAltivec` there is nothing to emulate into (section 1).
4. **`lvx`, `stvx` and MSR[VEC] in supervisor mode**: way 2 needs them
   (phase B needs them too).
5. **Forms that run without a trap but give a different result** (phase B
   against the G5 twin): a trap-based emulator cannot catch them at all.
6. **Forms outside the emulator's 32 that trap**: the emulator would need
   them added (it refuses them today, so they stay `SIGILL`, which is safe).

Not answered by the census, needed later:
7. **User mode with VEC off** (case B in section 3): does a missing form
   raise "illegal" before "vector unavailable"? A small user program in a
   later sitting, after AV-2, would answer it.
8. The offsets of `VMXowner` and `curctx`, and the interrupt state at the
   hook for a user trap: reading (section 8).

## 8. Pages to read (web reading is paused; the lead asks)

All public source, read only, nothing saved:
- `github.com/apple-oss-distributions/xnu`, tag `xnu-792.24.17`:
  `osfmk/ppc/exception.h` (`per_proc_info`, offset of `VMXowner`),
  `osfmk/ppc/thread.h` (`facility_context`: `VMXsave`, `VMXlevel`, `VMXcpu`,
  `VMXsync`; `curctx`), `osfmk/ppc/cswtch.s` (`vec_save`, `toss_live_vec`,
  `vec_switch` whole, about lines 1080 to 1730), `osfmk/ppc/trap.c`
  (lines 100 to 200: interrupts for a user trap), `osfmk/ppc/hw_exception.s`
  (lines 93 to 206 again, the user path), `osfmk/ppc/movc.s` (`copyin`),
  `osfmk/ppc/Emulate64.s` (where the instruction word is loaded).
- The same repository, `bsd/dev/ppc/unix_signal.c` at `xnu-792.24.17` and
  at `xnu-1228.15.4` (`sendsig`, `sigreturn`): to explain the user-mode
  finding (sigreturn does not load the vector state on the G5) and to know
  whether Tiger behaves the same.
- `github.com/apple-oss-distributions/Libc`, the PowerPC `_sigtramp` of
  Libc-391 (Tiger) and Libc-498 (Leopard).
