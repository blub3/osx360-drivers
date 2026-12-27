# copybench: memory copy and fill on this processor (AV-8, CP-7)

The lead's order of 2026-12-27 (about 03:30): a fast memory copy and clear as user-space code that `gpu` and `gpusys`
can take into their own files. Tiger itself is not changed. Background: `gpusys` measured one 1920x1080 picture copy
(8.3 MB) at a median of 35.17 ms in row 176, about 236 MB/s.

Sources are marked **read** (in a file or a source), **measured** (this program), **records** (another row's
record) and **inferred**.

## What already existed

- **Rows 142 and 143** (`altivec/q3-bench`, 2026-12-14 and 12-15) measured scalar speed: one Xenon core does 0.51 of
  one G5 core's work, and three Xenon cores do 0.78 of two G5 cores. Their memory tests were a read sum, a store loop
  and a pointer chase over 16 MiB, not copies **[records]**.
- **The census (AV-3, 2026-12-07):** of the 175 AltiVec forms only the 22 multiply-sum forms trap on the Xenon. `lvx`,
  `lvxl`, `stvx`, `stvxl`, `lvsl` and `vperm` work **[records]**. But the default, and `ft6` tonight, give a user
  program no vector unit: `hw.vectorunit` is 0. The AltiVec profiles (`avemu`, `avtold`, `avcold`) were test
  entries. So the vector candidates are timed on the G5 only **[records, measured: `I vector_candidates no`]**.
- **The dcbz patcher** (`XenonPE_Patcher.cpp`, `wrapPmapEnter`) **[read]**:
  - It scans every executable user page when it is mapped, and rewrites every word with
    `(w & 0xFF0007FF) == 0x7C0007EC` into an illegal instruction: `dcbz`, and `dcbzl` too. The kernel then emulates
    it.
  - So a `dcbz` in a user program never runs as the processor's own 128-byte clear; it traps.
  - The real 128-byte clear reaches a user program only through the system's `bzero` (below). The commpage is not a
    user page that the patcher scans **[inferred: Tiger's `bzero` gives correct results here (measured), which an
    emulated 32-byte clear inside `bzero_128`'s 128-byte loop would not]**.
- **Tiger's own routines on this processor** **[read]**:
  - The kernel reports the processor with the capability bits k64Bit and kCache128, without kHasAltivec
    (`docs/threads/firmware.md`: `ptCPUCap` 0x12).
  - With those bits, xnu-792.24.17's commpage (`osfmk/ppc/commpage/commpage.c`, the descriptors' musthave and
    canthave masks) takes these routines:

    | Routine | Commpage routine | Inner loop |
    | --- | --- | --- |
    | `memcpy`, `memmove`, `bcopy` | `bcopy_64` ("for a hypothetic 64-bit processor without Altivec") | `ld`/`std`, 64 bytes a loop; `dcbt` on the source and `dcbtst` on the destination at the start only; no block clear; the destination aligned to 8 by a byte loop, then `ld` from a source at any alignment |
    | `bzero` | `bzero_128` | `dcbz128` (128 bytes) from 128 bytes up |
    | `memset_pattern` | `memset_64` | — |

  - The G5 under Leopard has kHasAltivec, so its `memcpy` is `bcopy_970` (`lvx`/`vperm`/`stvx`, and `bigcopy_970`
    from 128 KiB) **[read]**.

## The candidates

One binary, built on the G5 (gcc-4.2 `-arch ppc -mcpu=G3 -O2 -fno-builtin`, the 10.4u SDK; the kernels in
`copykern.s`, assembled with `-force_cpusubtype_ALL`, so that the program stays "all PowerPC").

**Copies.** The C side copies a head until the destination is aligned, whole 128-byte blocks with a kernel, and a tail
byte by byte.

| Name | What |
| --- | --- |
| `sys-memcpy` | the library's `memcpy` (on the Xbox: the commpage's `bcopy_64`) |
| `w32` | `lwz`/`stw`, 8 registers, 128 bytes a loop; the source at any alignment |
| `d64` | `ld`/`std`, 8 registers, 128 bytes a loop; the source at any alignment (as `bcopy_64`) |
| `d64s` | for a source that is not 8-aligned: aligned `ld` only, merged with `sld`/`srd`/`or`, then `std` (for an 8-aligned source it is `d64`) |
| `vx` | `lvx`/`stvx`, 8 vectors a loop; `lvsl`/`vperm` for a source that is not 16-aligned (only with a vector unit) |
| `…t` | the same with `dcbt` on the source and `dcbtst` on the destination 1,024 bytes ahead, once a 128-byte block |
| `…z` | the same, but every 4 KiB of the destination is first cleared by the system's `bzero` (the real 128-byte clear), so that its lines are not read from memory before they are overwritten. `d64zt` adds the touches |

**Fills.**

| Name | What |
| --- | --- |
| `sys-bzero`, `sys-memset` | the library's routines |
| `s32`, `s64` | `stw`, `std` |
| `s64t` | `std` with `dcbtst` 1,024 bytes ahead |
| `zs64` | the system's `bzero` on 4 KiB, then `std` of the pattern over it |
| `vs`, `vst` | `stvx`, plain and with `dcbtst` (only with a vector unit) |

**Sizes:** 4 KiB to 16 MiB. Up to 256 KiB the buffers stay in the caches between repetitions (both machines have a
1 MiB L2 **[measured: `hw.l2cachesize` on the G5]**); 4 MiB and 16 MiB go to memory.

**Alignments:**
- copies: `A` (both 128-aligned), `W4` (the source 4 bytes past an 8-byte boundary, as rows of 32-bit pixels can be),
  `B3` (the source 3 bytes past);
- fills: `A` and `B3` (the destination 3 bytes past).

**Timing:** best of 3 trials, each 16 MiB worth of calls (`-b 16`) but cut to about 0.15 s by one warm call's time,
by `mach_absolute_time`. MB = 10^6 bytes; a copy's MB/s counts the bytes copied once.

**The checks, before any timing (`C` lines).** The output must equal a byte loop byte for byte; no byte outside the
destination may change (4 KiB of guard bytes, 0xC3, on each side); the source must not change (CRC-32 of the whole
source buffer before and after). Cases:
- every size from 0 to 300 at 16 source and 6 destination offsets;
- 18 odd medium sizes up to 4,194,307 at 9 offset pairs;
- every size and alignment of the table once.

`-T` breaks three copies on purpose: one block too many, a wrong shift and no tail. The checker found 9,745, 13,924
and 15,859 failures in them, and 0 in the same two candidates unbroken **[measured, G5]**.

Reads may touch bytes outside the source, but only inside the aligned doubleword (`d64s`) or quadword (`vx`) that
holds a source byte; they never cross a page boundary that the source does not. Writes stay inside the destination
(the guards).
