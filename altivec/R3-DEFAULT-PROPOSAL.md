# R3: AltiVec in Tiger's default? The facts, and the smallest honest test

`altivec`, 2026-12-14, on the lead's task of 15:41. This is a proposal only: nothing was built, and nothing ran on the Xbox.

**Marks:** [m] measured; [r] read (source, binary or record); [i] inferred. "The 22" are the forms that trap on the Xenon.

## 1. What exists today

**The emulator.** It is the trap hook in XenonPlatform, on `platform` branches only:

| Version | Branch | Commit |
|---|---|---|
| d11 | `platform/av6-cold` | `9084ffc` |
| d26 (+ thread offsets from `vec_switch`) | `platform/leo3-avhook` | `210416d` |
| d28 | `platform/leo5-pmtree-av` | `168611a` |

- `main` has no hook, only my host emulator (`9cdabb8`) [r].
- Two keys, both off by default:
  - `XenonAltiVecEmulate`: emulate on the live unit.
  - `XenonAltiVecColdEmulate`: emulate on the saved vector area when VEC is off.
- AltiVec is made visible by the firmware's processor table: features `0x90088090` → `0xD0088090`, caps `0x12` → `0x13`. That is 2 bytes, as in `AVCOLD.ELF` and `LEO2.ELF` [r, `firmware` 12-12].

**Every run had one processor:**

| Entry, boot | System, archive | Ran | Result |
|---|---|---|---|
| `avtold`, 12-07 18:57:57 | Tiger, `XAVE.MKE` (d9: live unit only) | ≈ 14 min | **Stop.** Two crashes with `EXC_BAD_INSTRUCTION`:<br>• UserNotificationCenter at 18:58:44<br>• Finder at 18:59:38<br>Both were in CoreGraphics' `vecCGS…` routines, with VEC off in SRR1: the cold gap. `RefusedNoVec`: 365 [m]. The stop read was at 19:00:18. |
| `avcold`, 12-07 19:48:07 | Tiger, `XAVC.MKE` (d11, both keys) | 23 min, 889 s of them the owner at the desktop | **C1–C3 PASS:**<br>• 32.2 M words emulated, 3,594 of them cold<br>• 0 refusals, 0 `Mismatch`, 0 crash reports<br>• my cold run 61 of 61, yield run 460 of 460, equal to the G5 [m]<br>The owner: "super slow but working". |
| `lap1`, 12-13 21:32:43 | Tiger, `XLAP.MKE` (d28) | ≈ 2 min | Hook installed, HEALTH PASS [m, desk log]. |
| `lap1`, 12-13 21:36:36 to 23:10:56 | Leopard 10.5.8, `XLAP.MKE` (offsets 0x240/0x1F0) | 94 min | **Desktop reached.**<br>• At 22:06–22:08: 162.3 M emulated, 23,291 cold, every refusal 0 [m].<br>• No illegal-instruction line in its `system.log` [r]. |

**The `avtold` crashes and their fix.** d9 refused a word of the 22 when the thread's vector context was not live, and that gave a SIGILL. d10/d11 emulate the word on the saved area instead [r]. `avcold` then had 0 refusals.

## 2. What "AltiVec in Tiger's default" would change

**The kernel and commpage** [m on `avcold`; r]:

- `hw.vectorunit` and `hw.optional.altivec` become 1.
- The commpage picks `bcopy_970`, `memset_g5` and `bigcopy_970`. These use native forms and VRSAVE, which works in user mode on the Xenon (B0).
- The kernel's own 1,005 vector words hold none of the 22.

**Which forms trap.** The census [m]: of 175 forms, 150 equal the G5, 22 trap, and 3 differ (`vsl`, `vsr`, `vlogefp`, only where the manual allows).

**Where the 22 are in Tiger's start** [r, 124 files]:

- 2,592 words of the 22, among 143,443 AltiVec words.
- By file: vImage 857, libRaw 485, CoreGraphics 465, QuartzCore 188, libJPEG 154, libvMisc 151, QuickTime 124, ColorSync 48, ATS 43, ATSServer 43, libvDSP 34.
- **Tiger's OpenGL has none.** Read in place today: libGL, libGLImage, libGLU, libGLProgrammability, GLEngine, GLRendererFloat, GLDriver and the four GLRaster bundles. Quake 3's own code was not read.

**How often they run:**

| Where | Emulated words | Time in the hook |
|---|---|---|
| Tiger's start (`avtold`) | about 39,000 /s | 9 % [m] |
| Tiger, the owner at the desktop (`avcold`) | 31,800 /s; cold words 3.6 /s | 7.5 % [m] |
| Leopard (`lap1`), averaged since its boot | at least 84,000 /s | at least 19.8 % [i] |

Which code traps most was never measured: d12's page census was never composed.

**The cost of one trap:**

- **Console, the hook alone:** 2.28 to 2.37 µs per word (`HookTicks` at 50 MHz); Leopard 2.35 µs [m].
- **Console, the whole trap:** not measured. `avcost` (M1) never ran. `platform`'s estimate of 3 to 12 µs per trap would be 17 to 46 % of one processor at the desktop rate [i].
- **G5** [m, `LOG.md` 12-06]:
  - native word: 0.5 ns;
  - `av_emu` alone: 17 to 450 ns;
  - a user SIGILL round trip: 37 to 41 µs;
  - a system call: 1.6 µs.

Whether CoreGraphics' vector paths, with these traps, beat the scalar paths the default runs today was never measured (M3). The owner's eye on `avcold` said "super slow".

## 3. Three processors

The source read is `xenon_av_hook.c` and `XenonPE_Patcher.cpp` at `168611a` [r].

**Per processor:**

- the counters `xav_count[cpu & 7]` (:49, :528), each written only by its own processor, with interrupts off;
- the live unit: interrupts stay off from the trap to the return, and the hook refuses otherwise (:536);
- the owner check against this processor's `VMX_owner` and `VMXcpu`;
- the per_proc and the stack.

**Shared, read only after the install:**

- the hook word (stored with `sync`, Patcher :464);
- `xav_cold_enabled` and the two thread offsets;
- `av_emu` (it has no static data).

**Shared and written:** the thread's saved vector area in the cold path (:503–506). It is written without Tiger's `VMXsync` lock. The header says "ONE PROCESSOR ONLY … with more it could" (`xenon_av_hook.h`:69–74).

**Never run:** the hook with more than one processor, with XenosGPU and XenosAccel in the archive, or on `au11`, `a3p` or `l3s` [r].

**Hypotheses:**

- **H1, migration (the likeliest).** The cold path refuses a word when the context's `VMXcpu` is another processor (:63).
  - A thread moved from processor A to B whose first vector word on B is one of the 22 gets a SIGILL, as Finder did on `avtold`.
  - This is impossible with one processor; its rate with three is unknown [i].
- **H2, a race.** Another processor reads or writes the same saved area under `VMXsync` while the hook writes it. That would give a wrong result, not a trap [i]. The Tiger paths that do this were not read.
- **H3, the hang.** The hook adds about 2.35 µs with interrupts off per trap, on every processor. Its effect on the TLB-lock hang (rule 12, seen only with a core's two threads) is unknown. `l3s` runs one thread per core.
- **H4.** The registry total of the 64-bit `ticks` can be read torn. This affects counts only.

## 4. The smallest honest test

**Before any start (host lane: `platform`, `firmware`, `altivec`):**

1. **`platform`: the multi-processor fix.** The cold path takes `VMXsync` as Tiger's `vec_save` does, and emulates a context that is live nowhere, also when `VMXcpu` is another processor. Host tests cover it.
2. **The parts:**
   - XenonPlatform = `main` + d11 + d26's offsets + the fix.
   - `XL3V.MKE` = `XL3S.MKE` with only XenonPlatform replaced, both keys on (rule 9).
   - `L3V.ELF` = `L3S.ELF` with the 2 table bytes; the lead reserves the names.
   - Tiger's no-load checks.
3. **`altivec`: G5 references** for cold, yield and `avtest`.

**Test entry `l3v`:** `l3s` with AltiVec visible and the emulator, on PIR 0, 2, 4 from the boot.

**Criteria, fixed before the run:**

| | Criterion |
|---|---|
| V1 | One "hook installed" line; offsets 0x200/0x1B0; `hw.vectorunit` 1; three processors; the boot kind named; HEALTH PASS. |
| V2 | **Correct against the G5:** three copies at once of cold (61 lines), yield (460 lines) and `avtest`. 0 lines differ outside `vsl`/`vsr`/`vlogefp`; 0 SIGILL. |
| V3 | **Counters over the whole run:** `Mismatch`, `RefusedIntsOn`, `RefusedNoVec` and every `ColdRefused*` stay 0, since each refusal is a SIGILL. `EmulatedUser` rises. |
| V4 | **Speed against `l3s`:** `platform`'s `av-speed.sh` on both, same boot kind, idle desktop. It covers M1 (`avcost`, three rounds within ±10 %), `cgbench` rounds 2–5, and TextEdit and Preview launches (3 each). **R3 goes on only if `l3v` is no more than 10 % slower in every one.** |
| V5 | **The owner's eye:** 10 min of Finder, TextEdit, Preview and the Dock against `l3s`. Quake 3's frame rate on both, if `gpu` has it by then. |
| V6 | **Soak, 420 min** (as `a3p`'s R1): `fork-storm.sh` plus three `cgbench` loops, so all three processors emulate. No hang, V3 held, 0 new crash reports, HEALTH PASS. A pass bounds the mean time to a hang above 140 min (95 %). |

**Stop rules:**

- No SSH for 5 min, or a panic: nothing more on the Xbox; the owner's photo; back to `l3s`.
- Any `EXC_BAD_INSTRUCTION` report or "Illegal instruction" line: stop, and record the word and the library.
- V3 broken, `platform`'s SC-1 temperature limits passed, or the owner's word: stop.

**The owner's part:**

- the owner's own words for three processors with the emulator (rule 12);
- the stick change in a sitting;
- two eject starts;
- 10 minutes at the desktop and a verdict;
- the night's soak.

**Draft queue row** (not in `queue.md`):

| # | Thread | What | Restarts | The owner's part | Before it | State |
|---|---|---|---|---|---|---|
| (the lead's) | `altivec` (V2), `platform` (V1, V3, V4, V6) | **DRAFT: R3's test.** `l3v` = `l3s` + AltiVec visible + the emulator (`main` + d11 + d26 + the multi-processor fix, both keys), three processors; V1–V6 in `altivec/R3-DEFAULT-PROPOSAL.md` | 2 (`l3v`, then `l3s`), +1 if V4 needs a fresh `l3s` boot | the owner's words for three processors with the emulator; two eject starts; 10 min and a verdict; the night | `platform`'s fix and tests; `L3V.ELF`; Tiger's checks; the G5 references | proposed |

## 5. What I do not know

- The whole cost of a trap on the console (M1).
- Whether the emulator is faster or slower than today's scalar paths (M3).
- Which code traps most (M2).
- Whether H1 to H3 happen, and which Tiger paths touch a saved vector area from another processor.
- Whether Quake 3's own code uses the 22.
- Whether the 3 differing forms are visible to a user.
- The interaction with the Xenos kexts and the level 2 GLD.
- Tiger with AltiVec visible but no emulator never ran. By `avtold`, it would crash at the first of the 22 [i].
