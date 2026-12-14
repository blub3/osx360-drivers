# AV-5: the vector emulator in Tiger's kernel (design)

Task 4 of `docs/threads/altivec.md`, item 2, written 2026-12-06 12:44 to
12:48 by the `altivec` thread, and completed from 12:50 to 13:05 with the
reading the lead allowed again at 12:25. **A design: nothing of it is built,
nothing ran in a kernel.** It is for the `platform` thread, which owns
`XenonPlatform`; this thread does not change it.

Marks used below:
- **read**: read in a source named with file and line. Tiger's kernel source
  is xnu-792.24.17 (`apple-oss-distributions/xnu` on GitHub; paths under
  `osfmk/ppc/` unless another folder is named). Read twice on 2026-12-06:
  from 10:00 to 10:45 on the web, nothing saved; and from 12:50 to 13:03
  (web reading allowed again, the lead at 12:25), in copies saved under
  `osx360/CLAUDE.md`, section 8 (public source only, in a folder of their
  own, never run; their addresses are in `coordination/notes/lead.md`,
  entry of 13:04).
- **binary**: read with `nm` or `otool -tv` in the G5 copy of the Xbox's
  kernel, `~/osx360-build/kernel/mach_kernel.tiger`, MD5
  `def99c6ef0231ea3c2a627dd26201371` (checked 12:44, and from 12:58 to 13:03).
- **measured**: on the G5 in user mode (`LOG.md`, "AV-5, host part").
- **not known**: none of the above. Each such point says what would settle
  it.

The SDK in the build tree (`MacPPCKernelSDK/Headers`, and the 10.4u SDK's
`Kernel.framework`) has `ppc/proc_reg.h` and `ppc/machine_routines.h` but
**no** `savearea.h`, `exception.h` (`per_proc_info`) or `thread.h`
(`facility_context`) (listed 12:43). So every offset into those structures
comes from the source, and each one used below was found in a kernel routine
that uses it (section 3, table). The kext must define them itself.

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

**Read**:

1. The program exception (0x700) goes to `Emulate` (`lowmem_vectors.s:2123`),
   on a 64-bit processor on to `Emulate64` (`Emulate.s:64-67`).
2. `Emulate64` joins the alignment handler (`Emulate64.s:71-73`, to
   `a64AlignAssistJoin` at `:199`). There it sets `save_misc3` to 0 (`:206`),
   passes the exception along at once if the thread runs a virtual machine
   (`:208-210`), and otherwise fetches the faulting word through the user's
   translation (`:238`) and **stores it into `save_misc2`** (`:247`, "Save
   the instruction image in case we notify"). It returns to
   `a64HandleProgramInt` (`:335`, `:78-90`), which emulates only `dcba` and
   `mcrxr`. Every other illegal word goes to `a64NotEmulated` (`:107`; on
   the Xbox the firmware has replaced its three-word diag check with no-ops,
   and `XenonPE_Patcher.cpp:345-380` can put a counter there) and on to
   `a64PassAlong` (`:841-846`), which sets `save_misc3` to 1 and leaves
   `save_srr0` alone: only `a64Exit` (`:850-854`), the path of an emulated
   word, adds 4 to it. **Binary**: the fetch is at 0xb1588 and the store
   into `save_misc2` (savearea + 0x58) at 0xb159c.
3. `thandler` (`hw_exception.s:93-206`) copies the user's VRSAVE from
   `save_vrsave` into the processor's `liveVRS` if MSR[VEC] was on at the
   trap (`:137-143`), and calls `trap(trapno, ssp, dsisr, dar)` (`:206`).
   Interrupts stay off.
4. `trap()` calls `perfTrapHook(trapno, ssp, dsisr, dar)` **first**; if it
   returns `KERN_SUCCESS`, `trap()` returns `ssp` and nothing else runs
   (`trap.c:58`, `:138-139`). Interrupts are still off then, for a user trap
   too: `trap()` says so (`:151-155`) and turns them on for a user trap only
   at `:402-403`, after the hook. **Binary**: `_perfTrapHook` is the data
   word at 0x003639cc; the load in `_trap` is at 0xa7d18
   (`0x3C400036 0x818239CC`), `bctrl` at 0xa7d40.
5. Without the hook, a user illegal instruction becomes
   `EXC_BAD_INSTRUCTION` with subcode `save_srr0` (`trap.c:509-523`).

**The proposal**: the emulator is a C function on `perfTrapHook`. It acts
only when all of these hold, and returns `KERN_FAILURE` otherwise, so the
kernel goes on as today:
- `trapno` is `T_PROGRAM`;
- the low word of `save_srr1` (savearea + 0x188 + 4) has MSR[PR] set, mask
  0x00004000 (user mode), and the program-interrupt reason "illegal
  instruction", `SRR1_PRG_ILL_INS`, mask 0x00080000 (`proc_reg.h:48`,
  `:180`: bit 12; `MASK()` makes 1 << (31 - bit), as the 0x02000000 of
  MSR[VEC], bit 6, `:62`, shows in the binary at 0xaa4c0);
- `save_misc3` (savearea + 0x5C) is 1;
- the word in `save_misc2` (savearea + 0x58) has primary opcode 4 or 31 and
  `av_emu` takes it.

Then it emulates (section 3), adds 4 to `save_srr0` (savearea + 0x180, a
64-bit field: the low word at + 0x184) and returns `KERN_SUCCESS`.

So the hook needs **no `copyin`**: the kernel has already read the word.
One exception: for a thread that runs a virtual machine (Classic's monitor),
`Emulate64` passes along before the fetch (`:208-210`), and `save_misc2`
holds an older word. The hook must then refuse: it acts only if
`runningVM`, mask 0x08000000 (`thread.h:127`, `:146`), is clear in this
processor's `spcFlags`, per_proc + 0x14 (`exception.h:286`; `Emulate64.s:203`,
`:208`; **binary**: `lwz r21,0x14(r31)` at 0xb1550 in `_Emulate64`).
Whether Tiger on the Xbox has Classic at all was not checked.

Why the hook and not `_Emulate64`: the hook is C with the savearea pointer,
after the kernel has made a normal C environment (kernel stack, savearea);
`Emulate64` runs earlier in assembler with translation off (`Emulate64.s:224`:
"EE and IR are always off"). The hook has one owner at a time: CHUD (Shark)
sets and clears it too (`chud/chud_osfmk_callback.c:225`, `:235`). The
emulator must refuse to install itself if the word is not 0, and must chain
to nothing.

**Not known** (what settles it):
- Whether the Xenon raises a program exception with `SRR1_PRG_ILL_INS` for a
  missing vector word at all, or vector unavailable, 0x1600, 0x1700, another
  vector, or nothing (a wrong result). **The census, phase A.**
- Whether the Xenon's SRR0 points at the word. The kernel does not move it
  on the way to the hook (above), so this is only a question about the
  processor. The census checks it in supervisor mode (its hook acts only
  when SRR0 equals the probed address).

**For test programs on the Xbox** (AV-7): force a trap with primary opcode
1, as `src/avtest.c` does, not 0. With the firmware's no-ops in
`a64NotEmulated`, an illegal word with primary opcode 0 and the extended
opcode of an X-form load or store is emulated as that load or store
(`Emulate64.s:60-66`, the diagnostic mode, and `:107-113`), and on the 970
opcode 0 with extended opcode 256 is `attn`.

## 3. Where the thread's vector registers are at the trap

**Read**: lazy switching. Each processor has one owner of its vector unit,
`VMX_owner` in its `per_proc_info`; it points to a thread's facility context.
`chkfac` on the way out of the kernel sets MSR[VEC] in SRR1 only for the
owner (`hw_exception.s:1065`, `:1243-1380`). A thread that is not the owner
gets vector unavailable on its first vector instruction, and `vec_switch`
(`cswtch.s:1278`) saves the old owner's registers and loads the new one's.
A context is saved according to VRSAVE (comment before `cswtch.s:1089`):
only registers whose VRSAVE bit is set go into the savearea
(`savearea_vec`, `savearea.h:245-287`: `save_vrvalid`, `save_vr0` to
`save_vr31`); on loading, a register not valid in the savearea gets the
fill value 0x7FFFDEAD (`cswtch.s:1465-1549`; **measured** in AV-1: a
register not marked in VRSAVE comes back as 0x7FFFDEAD after a switch).
With VRSAVE 0, `vec_save` does not save at all but throws the live context
away (`cswtch.s:1213`, "VRSave is zero, go blow away the context").

With more than one processor, every context switch saves the outgoing
thread's live vector context (`pcb.c:142-155`: `vec_save` if this
processor's `VMX_owner` belongs to the old thread). Its `VMX_owner` entry
is not cleared by that.

**Measured** on the G5 (user mode, `LOG.md`): the saved state follows the
VRSAVE of the moment it was saved. In each benchmark run the first trap
found a context without all registers although VRSAVE was all ones at the
trap, because the state had been saved earlier under another VRSAVE.

So at the trap there are two cases:

| Case | Where the 32 registers are | How to tell (as `vec_save` tells, `cswtch.s:1102-1135`) |
| --- | --- | --- |
| A. The trapping thread owns the unit on this processor | live in the unit; the savearea, if any, is stale | this processor's `VMX_owner` == the thread's `curctx`, and `curctx->VMXcpu` == this processor's `cpu_number` |
| B. It does not | in the user `savearea_vec` (`find_user_vec`), valid where `save_vrvalid` has the bit; none if the thread never saved any | otherwise |

Case B can happen only if the Xenon raises "illegal" for the missing word
without checking MSR[VEC] first (an unknown opcode cannot be known to be a
vector instruction). If the Xenon checks VEC first, a non-owner gets vector
unavailable, `vec_switch` makes it the owner, the word runs again and traps
in case A. **Not known**: which, for each missing form. The census runs in
supervisor mode with VEC set, so it does not answer this; a user-mode test
with VEC off would (section 7).

### Offsets and routines, read and found in the binary

| What | Offset | Read | Binary (where it is used) |
| --- | --- | --- | --- |
| thread → its `per_proc_info` (`ACT_PER_PROC`) | + 0x200 | `thread.h:107` | `lwz r6,0x200(r6)` at 0xa9f88 (`vec_save`), 0xaa4ec (`toss_live_vec`) |
| thread → `curctx` | + 0x1B0 | `thread.h:95` | `lwz r3,0x1b0(r29)` at 0xa7158 (`find_user_vec_curr`), 0xa7100 (`find_user_vec`) |
| per_proc `cpu_number` (16 bits) | + 0x0 | `exception.h:278` | `lhz r11,0x0(r6)` at 0xa9f98 |
| per_proc `liveVRSave` (`liveVRS`) | + 0x30 | `exception.h:300` | `stw r9,0x30(r25)` at 0xabb20 (`thandler`, after `lwz r9,0x1bc(r4)` at 0xabb08) |
| per_proc `spcFlags` | + 0x14 | `exception.h:286` | `lwz r21,0x14(r31)` at 0xb1550 (`_Emulate64`) |
| per_proc `VMX_owner` | + 0x34 | `exception.h:301` | `lwz r12,0x34(r6)` at 0xa9f8c, `lwz r6,0x34(r8)` at 0xaa4f0 |
| `facility_context.VMXsave` | + 0x10 | `thread.h:67` | `lwz r29,0x10(r2)` at 0xa7104 |
| `facility_context.VMXcpu` | + 0x18 | `thread.h:69` | `lwz r9,0x18(r12)` at 0xa9fa0, `lwz r11,0x18(r3)` at 0xaa514 |
| `PerProcTable` entry size, `ppe_vaddr` | 0x10, + 0xC | `cswtch.s:1726`, `:1730` | `mulli r11,r11,0x10`, `lwz r11,0xc(r11)` at 0xaa51c, 0xaa52c |
| savearea `save_srr0`, `save_srr1` | + 0x180, + 0x188 | `savearea.h` | census, `census/DESIGN.md` section 2 |
| savearea `save_misc2`, `save_misc3` | + 0x58, + 0x5C | `savearea.h:73-74` | store at 0xb159c (`_Emulate64`) |
| savearea `save_vrsave`, `save_vscr` | + 0x1BC, + 0x1C0 | `savearea.h:152`, `:154` | section 4 |
| `savearea_vec` `save_vrvalid`, `save_vr0` | + 0x7C, + 0x80 | `savearea.h:250`, `:253` | `lwz r10,0x7c(r14)` at 0xaa398 (`vec_switch`); `save_vr0` from the layout, not found in code |

Routines, all exported (**binary**): `_vec_save` 0xa9f60, `_toss_live_vec`
0xaa4c0, `_find_user_vec` 0xa70e4, `_find_user_vec_curr` 0xa7144,
`_vec_switch` 0xaa120, `_ml_set_interrupts_enabled` 0xaf280, `_cpu_number`
0xafe80, `_current_thread` 0xaff00, `_PerProcTable` 0x365000, `_real_ncpus`
0x3622e4. Each of them may be called with interrupts off: `vec_save` and
`toss_live_vec` turn EE off themselves and put the caller's MSR back
(`cswtch.s:1090-1100`, `:1692-1702`, `:1743`); `find_user_vec` and
`find_user_vec_curr` do the same through `ml_set_interrupts_enabled`
(`status.c:1177`, `:1184`; **binary**: `bl 0xaf280` at 0xa70fc and
0xa7128).

### Two ways to reach the registers

**Way 1, through the savearea (as the kernel's own `thread_setstatus`
does)**. **Read**: `status.c:358-410` (read: `vec_save(curctx)`, then
`find_user_vec`) and `status.c:913-953` (write: `toss_live_vec(curctx)`
first, `:915`; then the registers and `save_vrvalid` into the user
`savearea_vec`, allocated with `save_alloc` if missing, `:920`; VSCR into
the general savearea, `:947`). For the emulator:
1. `find_user_vec_curr()`: it is `vec_save(curctx)`, which saves the live
   registers by `liveVRS` (the user's VRSAVE, section 2, step 3), then
   `find_user_vec` (`status.c:1193-1210`; **binary** 0xa7144: `bl 0xa9f60`,
   then the walk of the chain);
2. copy the valid registers into `av_vstate`, the fill value for the others;
3. `av_emu`;
4. vD into the savearea and its `save_vrvalid` bit set;
5. `toss_live_vec(curctx)`: it invalidates `VMX_owner` on the processor
   named by `curctx->VMXcpu`, atomically (`lwarx`/`stwcx.`,
   `cswtch.s:1724-1742`). Without it `chkfac` would give the still
   registered owner MSR[VEC] on the way out, and the unit's old vD would be
   used. With it, the next vector instruction raises vector unavailable and
   `vec_switch` loads the registers from the savearea. (With MSR[VEC] off in
   the hook, `toss_live_vec` skips its VRSAVE and VSCR reset, `:1697`,
   `:1703`, `:1721-1722`; the exit path restores both from the savearea anyway.)

Exact only for registers marked in VRSAVE: a register the program uses but
did not mark is not saved by step 1, and the emulator reads the fill value
where the real instruction would read the live value; with VRSAVE 0 the
live context is thrown away (above). It costs a second exception per trap
(vector unavailable) and up to 32 stores and 32 loads. If the thread has no
user `savearea_vec` yet, step 4 needs one: `vec_save` gets one with
`save_get` with interrupts off (`cswtch.s:1215`); whether `save_alloc`
(the call `status.c:920` uses) may run with interrupts off was not read.

**Way 2, in the unit (case A only)**: with interrupts off (they are, section
2), check case A with the offsets above, set MSR[VEC] (`mfmsr`, `mtmsr`,
`isync`, as the census harness does), store vA, vB, vC with `stvx` into a
16-byte aligned buffer on the kernel stack, `av_emu` on a state that holds
only those, load vD with `lvx`, clear MSR[VEC]. One exception per trap, no
savearea traffic, exact for every register whatever VRSAVE says. It needs a
table of 32 `stvx` and 32 `lvx` stubs (the register number is in the word).
`av_emu` reads only vA, vB, vC and VSCR and writes only vD and VSCR
(`av_emu.c:326-368`), so the hook copies those three registers into an
`av_vstate` at their own numbers and loads back only vD. The unit keeps the
new vD: the thread is still the owner, and `chkfac` turns MSR[VEC] on again
on the way out.

**Proposal: way 2 for case A; case B refused at first** (`KERN_FAILURE`, so
the thread gets its `SIGILL` as today), and way 1 for case B once the test
of section 7, item 7 shows that case B happens. Way 2 needs from the census
that `lvx`, `stvx` and setting MSR[VEC] work in supervisor mode (the census
phase B needs exactly those).

## 4. VRSAVE and VSCR

**Read**: on every exception with `featAltivec`, `xcpCommon` saves VSCR
into `save_vscr` (savearea, `savearea.h:154`; VSCR is word 3,
`status.c:379`) and VRSAVE into `save_vrsave` (`savearea.h:152`), then sets
VSCR to NJ=1, SAT=0 and VRSAVE to 0 for the kernel
(`lowmem_vectors.s:2045-2064`; it uses v0 and v1 and puts them back,
`:2050-2062`). The exit loads both back (`:3262-3275` 32-bit,
`:3444-3465` 64-bit). **Binary**: in the exception entry, `la r28,0x1c0(r13)`
at 0x2F08 (the address for the VSCR store) and `stw r19,0x1bc(r13)` at
0x2F44 (VRSAVE). So `save_vscr` is savearea + 0x1C0, its word 3 + 0x1CC;
`save_vrsave` is + 0x1BC.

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
VSCR and VRSAVE save and restore), `Emulate64` (which fetches the word
itself, section 2), `thandler`, `trap()`, the hook's checks, `av_emu`, and
in way 2 up to three `stvx` and one `lvx`. On the G5 a system call round
trip (1.6 µs) is the nearest measured thing; a guess for the hook path is a
few µs, that is thousands of times the real instruction. On the Xenon
(in-order, 3.2 GHz) every part of it is not known. **AV-7 must measure it on
the Xbox**, with a counter in the hook and a test that runs one form in a
loop.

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
- **Lazy switching across processors** (**read**, section 3): `VMX_owner` is
  per processor. A thread's registers are live only in the unit of the
  processor it runs on (case A, checked with `VMXcpu`); with more than one
  processor every context switch has saved them (`pcb.c:142-155`), so in
  case B they are in the savearea, and another processor may still name the
  context as its owner, which `toss_live_vec` clears atomically. With
  interrupts off the thread cannot move during the hook. So both ways hold
  on six processors as far as the kernel is concerned.
- **The Xenon's unit**: three cores, two hardware threads each. Whether each
  hardware thread has its own vector registers and VSCR, as the kernel's
  per-processor ownership assumes, is **not known**: none of the sources in
  `VMX128-SOURCES.md` says it (searched 13:00). The census, run on more than
  one processor, or a test of AV-2 on `smp6c`, would show it.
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
2. **Whether the Xenon's SRR0 points at the word** (the census hook checks
   it; the kernel keeps it, section 2).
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
8. **Per hardware thread vector registers** (section 6).

**What the reading of 12:50 to 13:03 answered, and what it could not**
(the lead asked at 12:54). Answered by reading, so no longer a question
for the census: the kernel's side of item 2 (nothing moves `save_srr0`
between the exception and the hook, and the word itself is in `save_misc2`);
how the hook reaches the registers, VSCR and VRSAVE (every offset, both
ways, section 3 and 4); the interrupt state at the hook; what lazy switching
does on several processors (the kernel's side of item 8); and the
user-mode signal finding (section 8). Only the console can answer items 1,
3, 4, 5 and 6 (the census, phases A and B), the processor's side of item 2
(the census hook), item 7 (a user-mode sitting after AV-2) and item 8 (a
run on more than one processor). Reading cannot settle any of these: they
are about what the Xenon does, and no source read says it.

## 8. The signal finding, explained (user mode on the G5)

**Measured** (`LOG.md`, Run 1): on Leopard, `sigreturn` ignored the vector
registers a handler wrote into the signal context; writing the live
registers in the handler worked. **Read**, xnu-792.24.17
`bsd/dev/ppc/unix_signal.c`: with `SA_SIGINFO` and the 64-bit register set
(`is_64signalregset()`), `sendsig` uses the dual context, style `UC_DUAL`
(50, `:205-211`); if the thread has a vector context it adds 5 for the
32-bit copy and 5 again for the 64-bit copy (`:280-299`), so the handler
gets style 60, which has no name. Tiger's trampoline (Libc-391.2.10
`sys/sigtramp.c:186-206`) handles 50 and 55 only and passes 60 on
unchanged; `sigreturn`'s switch has no case for 60 and takes `default`
(`:708`), the 32-bit context without vectors (`:688-718`), so no vector
state is set. xnu-1228.15.4 (Leopard 10.5.8, the G5) has the same code
(`sendsig` `:344`, `:353`; `sigreturn` `:793-821`, `default` at `:813`),
and Leopard's `__finish_sigtramp` treats only 50 and 55 specially (read in
the binary, `LOG.md`, Run 1): that is what was measured.

Tiger on the Xbox is affected the same way, by source (not measured):
every task on a 64-bit processor gets `tf64BitData` (`osfmk/kern/task.c:405`),
and `is_64signalregset` returns that bit (**binary** 0x4142c: the task at
thread + 0x25C, `taskFeatures` at + 0x1A0, `rlwinm r3,r3,2,31,31`). So a
user-mode emulator on Tiger must write the live registers in the handler,
as `src/avtest.c` does; the kernel hook of this design has no such problem.

## 9. What was read, and what is left

Read (section 2 to 8): `osfmk/ppc/` `exception.h`, `thread.h`,
`savearea.h`, `cswtch.s`, `trap.c`, `hw_exception.s`, `Emulate64.s`,
`status.c`, `pcb.c`, `proc_reg.h`, `lowmem_vectors.s`, `thread.h`, and
`bsd/dev/ppc/unix_signal.c`, `osfmk/kern/task.c` at xnu-792.24.17;
`unix_signal.c` at xnu-1228.15.4; the trampolines of Libc-391.2.10 and
Libc-498.1.7. `movc.s` (`copyin`) is no longer needed.

Nothing is left to read. Everything in sections 2 to 7 still marked not
known needs the census or a later sitting on the Xbox.
