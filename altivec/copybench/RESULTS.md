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
  - The real 128-byte clear reaches a user program only through the system's `bzero` (below). That one is not
    trapped: it clears 14.7 GB/s at 4 KiB on the Xbox **[measured, row 211]**, which a trap every 128 bytes would not
    allow **[inferred]**.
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
| `…r` | the same with `dcbt` on the source only (`w32r`, `d64r`: the kernels of the deliverable) |
| `fastcopy` | the deliverable (below) |
| `…z` | the same, but every 4 KiB of the destination is first cleared by the system's `bzero` (the real 128-byte clear), so that its lines are not read from memory before they are overwritten. `d64zt` adds the touches |

**Fills.**

| Name | What |
| --- | --- |
| `sys-bzero`, `sys-memset` | the library's routines |
| `s32`, `s64` | `stw`, `std` |
| `s64t` | `std` with `dcbtst` 1,024 bytes ahead |
| `zs64` | the system's `bzero` on 4 KiB, then `std` of the pattern over it |
| `vs`, `vst` | `stvx`, plain and with `dcbtst` (only with a vector unit) |
| `fastfill`, `fastfill_nc` | the deliverable (below) |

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

## The deliverable: `fastcopy.c`, `fastcopy.h`, `fastcopy-ppc.s`

Three files, no other dependency. Assemble `fastcopy-ppc.s` with `-force_cpusubtype_ALL` (it uses 64-bit `ld`/`std`
in a 32-bit process, as Tiger's own commpage does here). The choices come from the tables below.

| Function | Meaning | How |
| --- | --- | --- |
| `fastcopy(d, s, n)` | `memcpy` (no overlap); any destination, cached or write-combined | below 512 bytes `memcpy`; then the destination aligned to 8; `lwz`/`stw` when the source is 4 past an 8-byte boundary, `ld`/`std` otherwise; from 16 KiB up `dcbt` on the source 1,024 bytes ahead once a 128-byte line. The destination is never touched or cleared |
| `fastfill(d, c, n)` | `memset`; a cached destination only | 0: the system's `bzero` (`dcbz128`); another value below 512 KiB: `memset`; from 512 KiB: `bzero` on 4 KiB, then `std` of the pattern over it |
| `fastfill_nc(d, c, n)` | `memset`; any destination | `std` only, never `dcbz` (a `dcbz` on memory that is not cached raises an alignment exception) |

**The test:** `copybench` itself. Its checks run every function against a byte loop with guard bytes:
- sizes 0 to 300 and 300 to 1,400 at 96 alignments each;
- 18 odd medium sizes up to 4,194,307;
- every timed case.

On the Xbox (row 211) that was 134,754 cases for `fastcopy` and 67,566 for each fill, with 0 failures. On the G5 (05:32)
the same full run gave the same counts with 0 failures, the vector candidates included.

## Results on the Xbox (rows 207, 210, 211; the last is the final binary)

The state: `ft6`, the boot of 00:22:45 (XenosGPU 0.0.6d8 with its test keys, three processors PIR 0, 2, 4), not the
base state. User program, one thread, nothing loaded. `hw.cpufrequency` 3,200,000,000; `hw.l1dcachesize` 32 KiB;
`hw.l2cachesize` 1 MiB; `hw.cachelinesize` 128; commpage capabilities `0x00030812` (k64Bit, kCache128,
kFastThreadLocalStorage, 3 processors); time base 49,875,000 Hz.

**The summary (row 211, MB/s; in brackets against Tiger's routine at the same size and alignment):**

| Size | Alignment | `memcpy` | `fastcopy` |
| --- | --- | ---: | ---: |
| 4 KiB | A | 7,421 | 7,704 (1.04) |
| 4 KiB | W4 | 1,541 | 4,088 (2.65) |
| 64 KiB | A | 2,304 | 8,142 (3.53) |
| 64 KiB | W4 | 1,153 | 4,495 (3.90) |
| 1 MiB | A | 530 | 1,729 (3.26) |
| 16 MiB | A | 503 | 1,624 (3.23) |
| 16 MiB | W4 | 416 | 1,431 (3.44) |
| 16 MiB | B3 | 296 | 1,082 (3.66) |

| Size | Value | `memset` / `bzero` | `fastfill` |
| --- | --- | ---: | ---: |
| 16 MiB | 0 | 7,485 (`bzero`) | 7,427 (0.99) |
| 1 MiB | 0x5A | 3,113 | 5,141 (1.65) |
| 16 MiB | 0x5A | 1,822 | 3,886 (2.13) |

**What the tables show:**
1. **Tiger's `memcpy` reads memory without help.** `bcopy_64` and the plain `d64` give the same numbers at every
   size (about 500 MB/s from memory). A `dcbt` on the source 1,024 bytes ahead, once a line, gives 3.2 times
   that. A `dcbtst` on the destination as well costs (`d64t` 1,397 against `d64r` 1,623 at 16 MiB; 5,605 against
   8,108 at 64 KiB).
2. **The touch distance:** 1,024 and 2,048 bytes are best (1,612 and 1,602 MB/s for `d64r` at 16 MiB). At 4,096
   bytes it falls to 868, and at 128 bytes to 874.
3. **A misaligned source:**
   - Four bytes off: 32-bit loads (every one aligned) beat misaligned 64-bit loads, 4,495 against 1,578 at 64 KiB.
   - Any other offset: misaligned `ld` as `bcopy_64` does, about 1,080 MB/s from memory, 1,266 in the caches.
   - Shifting aligned doublewords together (`d64s`: `sld`/`srd`/`or`) is the slowest: 313 to 635 MB/s (rows 207
     and 210).
4. **Clearing the destination first** with the system's `bzero` (`…z`) gains at most 6 % (`d64zt` 1,479 against
   `d64t` 1,397 at 16 MiB) and loses to the source-only touch. It is not in `fastcopy`.
5. **Fills:** `bzero` (`dcbz128`) is already fast: 7.5 GB/s to memory. For another value, `memset` stores into lines
   it first reads; `bzero` on 4 KiB, then the stores, doubles it from memory (2.13 at 16 MiB).
6. **In the L1 (4 and 16 KiB)** aligned copies are equal, at 7.4 to 8.7 GB/s.
7. **The spread between runs:**
   - 16 MiB within 1 % for `memcpy` (498, 502, 503 in rows 207, 210, 211), and within 0.6 % for `d64r` (1,613,
     1,623).
   - 256 KiB varies by up to 2 times for the candidates without touches (`memcpy` 1,429, 1,137, 2,306): copies of
     that size live in the L2, which the other two processors share.
   - Treat 256 KiB as a range, not a number.

**For the 1920 x 1080 picture of row 176 (8,294,400 bytes) from memory to memory [inferred from the 16 MiB column]:**
`memcpy` about 16.5 ms, `fastcopy` about 5.1 ms. Row 176's 35.17 ms went to picture memory, which these tables do not
cover (below).

## Results on the G5 (05:32 on 12-27, the final binary `76f4b094`)

The state: `PowerMac11,2`, 2.0 GHz, two processors, Leopard (Darwin 9.8.0), `hw.vectorunit` 1, commpage
capabilities `0x38020f13`. Load before the run 0.00 and nothing above 5 %; the run took 26.6 s. Same binary, same
arguments (`-b 16 -D 330`) and same checks as row 211: `C all checks - 0`, `source_crc32` `84b4d5bd`. The full table
is at the end.

| Size | Alignment | `memcpy` (`bcopy_970`) | `fastcopy` | best vector candidate |
| --- | --- | ---: | ---: | ---: |
| 64 KiB | A | 10,998 | 7,145 (0.65) | `vx` 10,991 |
| 64 KiB | W4 | 11,491 | 3,870 (0.34) | `vx` 11,506 |
| 16 MiB | A | 1,764 | 1,292 (0.73) | `vxz` 1,531 |
| 16 MiB | B3 | 1,751 | 1,291 (0.74) | `vxz` 1,463 |

| Size | Value | `memset` / `bzero` | `fastfill` |
| --- | --- | ---: | ---: |
| 16 MiB | 0 | 3,197 (`bzero`) | 3,164 (0.99) |
| 1 MiB | 0x5A | 10,043 | 6,283 (0.63) |
| 16 MiB | 0x5A | 2,625 | 2,413 (0.92) |

**What it shows:**
1. **On the G5 the system's own routines are the best of all candidates.** Its `memcpy` is `bcopy_970` with
   AltiVec, and no candidate here beats it, the vector ones included. `fastcopy` and `fastfill` are for the Xenon
   only; on a processor with a vector unit, keep the system's.
2. **The touch distance does not matter on the G5.** From 128 to 4,096 bytes, `d64r` stays between 1,257 and
   1,308 MB/s at 16 MiB. On the Xenon the same sweep goes from 868 to 1,612. That the G5's own hardware prefetch
   does the work is **[inferred]**; it is not measured here.
3. **Between the machines:**
   - At 16 MiB, `fastcopy` on the Xbox (1,624 MB/s) reaches 92 % of the G5's `memcpy` (1,764). Tiger's `memcpy`
     on the Xbox reaches 29 % (503).
   - In the caches the G5's vector copy stays ahead: 10,998 against 8,142 at 64 KiB.

## Where a copy to picture memory may differ (for `gpu` and `gpusys` to measure)

- The destination there is write-combined or not cached **[records: the lead's order]**. Then no line of it is
  in the cache, so:
  - `dcbtst` and `dcbz` do nothing useful or are wrong there: `dcbz` on memory that is not cached raises an
    alignment exception **[read: `bzero_128.s` has a comment on the kernel's handling of that exception; the
    architecture's rule itself is from memory, not read tonight]**.
  - `fastcopy` touches only the source and never clears the destination, so it is safe there.
  - `fastfill` is not safe there; `fastfill_nc` is.
- What limits that copy is not known here:
  - If it is the reads from the source (cached memory, as in these tables), `fastcopy` should gain about as much as
    here.
  - If it is the writes into picture memory (the write-combining path, the bus to the GPU's memory), it may gain
    little. Row 176's 236 MB/s is below `memcpy`'s 503 memory to memory, which points that way, but this does not
    show it **[inferred]**.
- The measurement that decides it is `gpu`'s and `gpusys`': the row 176 copy with `memcpy` and with `fastcopy`, the
  same source and destination, the median of many frames.

## The full tables (Xbox, row 211; the G5's follow)


**Copy** (MB/s)

| Candidate | Alignment | 4 KiB | 16 KiB | 64 KiB | 256 KiB | 1 MiB | 4 MiB | 16 MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| sys-memcpy | A | 7421 | 8735 | 2304 | 2306 | 530 | 503 | 503 |
| sys-memcpy | W4 | 1541 | 1580 | 1153 | 1148 | 434 | 416 | 416 |
| sys-memcpy | B3 | 1250 | 1299 | 976 | 972 | 306 | 296 | 296 |
| w32 | A | 4036 | 4367 | 2067 | 2043 | 487 | 465 | 465 |
| w32 | W4 | 4068 | 4367 | 3065 | 3038 | 573 | 539 | 539 |
| w32 | B3 | 1241 | 1267 | 985 | 982 | 329 | 316 | 316 |
| w32t | A | 3227 | 2988 | 3006 | 3006 | 1578 | 1383 | 1388 |
| w32t | W4 | 3097 | 3078 | 3026 | 3011 | 1585 | 1357 | 1375 |
| w32t | B3 | 1237 | 1234 | 1266 | 1270 | 1186 | 1061 | 1062 |
| w32z | A | 3404 | 3508 | 1855 | 1827 | 504 | 479 | 478 |
| w32z | W4 | 3410 | 3509 | 2592 | 2571 | 586 | 552 | 552 |
| w32z | B3 | 1184 | 1203 | 945 | 940 | 402 | 387 | 386 |
| d64 | A | 7521 | 8692 | 2486 | 2483 | 532 | 505 | 505 |
| d64 | W4 | 1529 | 1578 | 1140 | 1129 | 432 | 413 | 414 |
| d64 | B3 | 1249 | 1269 | 976 | 973 | 314 | 305 | 305 |
| d64t | A | 6310 | 5795 | 5605 | 5632 | 1603 | 1424 | 1397 |
| d64t | W4 | 1535 | 1536 | 1573 | 1566 | 1358 | 1201 | 1200 |
| d64t | B3 | 1241 | 1244 | 1315 | 1316 | 1197 | 1070 | 1068 |
| d64z | A | 5366 | 5617 | 2193 | 2154 | 528 | 500 | 500 |
| d64z | W4 | 1447 | 1466 | 1080 | 1069 | 436 | 417 | 417 |
| d64z | B3 | 1194 | 1204 | 935 | 926 | 336 | 325 | 325 |
| d64zt | A | 4527 | 4596 | 4334 | 4341 | 1701 | 1485 | 1486 |
| d64zt | W4 | 1454 | 1466 | 1456 | 1454 | 1280 | 1128 | 1129 |
| d64zt | B3 | 1192 | 1201 | 1237 | 1236 | 1100 | 992 | 992 |
| d64s | W4 | 627 | 634 | 627 | 624 | 325 | 314 | 313 |
| d64s | B3 | 627 | 634 | 626 | 624 | 325 | 314 | 314 |
| d64st | W4 | 614 | 619 | 623 | 622 | 610 | 573 | 573 |
| d64st | B3 | 614 | 619 | 623 | 622 | 610 | 573 | 574 |
| d64sz | W4 | 613 | 617 | 608 | 604 | 352 | 339 | 339 |
| d64sz | B3 | 613 | 617 | 608 | 604 | 352 | 340 | 340 |
| w32r | A | 4206 | 4501 | 4441 | 4403 | 1513 | 1432 | 1406 |
| w32r | W4 | 4185 | 4492 | 4485 | 4419 | 1508 | 1404 | 1406 |
| w32r | B3 | 1212 | 1242 | 1240 | 1240 | 1122 | 1037 | 1037 |
| d64r | A | 7510 | 8606 | 8108 | 8027 | 1717 | 1598 | 1623 |
| d64r | W4 | 1535 | 1579 | 1578 | 1575 | 1370 | 1233 | 1224 |
| d64r | B3 | 1237 | 1266 | 1266 | 1266 | 1196 | 1082 | 1083 |
| fastcopy | A | 7704 | 8658 | 8142 | 8030 | 1729 | 1626 | 1624 |
| fastcopy | W4 | 4088 | 4490 | 4495 | 4408 | 1509 | 1405 | 1431 |
| fastcopy | B3 | 1253 | 1266 | 1266 | 1266 | 1201 | 1082 | 1082 |

**Fill with 0** (MB/s)

| Candidate | Alignment | 4 KiB | 16 KiB | 64 KiB | 256 KiB | 1 MiB | 4 MiB | 16 MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| sys-bzero | A | 14744 | 16286 | 16725 | 16717 | 12864 | 9757 | 7485 |
| sys-bzero | B3 | 13648 | 15823 | 16536 | 16680 | 12876 | 9479 | 7519 |
| sys-memset | A | 14687 | 16319 | 16736 | 16688 | 12914 | 9542 | 7478 |
| sys-memset | B3 | 13624 | 15814 | 16482 | 16648 | 12881 | 9678 | 7391 |
| s32 | A | 3822 | 4144 | 4247 | 4270 | 2258 | 1551 | 1496 |
| s32 | B3 | 2797 | 3773 | 4128 | 4227 | 2298 | 1548 | 1488 |
| s64 | A | 6926 | 8140 | 8483 | 8558 | 3105 | 1862 | 1812 |
| s64 | B3 | 4067 | 6737 | 8064 | 8449 | 3096 | 1842 | 1794 |
| s64t | A | 6934 | 8195 | 7833 | 7930 | 4343 | 3030 | 2734 |
| s64t | B3 | 4037 | 6731 | 7452 | 7831 | 4313 | 2975 | 2699 |
| fastfill | A | 14337 | 16126 | 16647 | 16701 | 12854 | 9757 | 7427 |
| fastfill | B3 | 13440 | 15895 | 16561 | 16673 | 12861 | 9728 | 7405 |
| fastfill_nc | A | 7611 | 8359 | 8541 | 8585 | 3108 | 1863 | 1808 |
| fastfill_nc | B3 | 4716 | 7150 | 8198 | 8481 | 3078 | 1855 | 1789 |

**Fill with 0x5A** (MB/s)

| Candidate | Alignment | 4 KiB | 16 KiB | 64 KiB | 256 KiB | 1 MiB | 4 MiB | 16 MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| sys-memset | A | 6694 | 8189 | 8597 | 8686 | 3113 | 1878 | 1822 |
| sys-memset | B3 | 6993 | 8210 | 8605 | 8680 | 3128 | 1880 | 1830 |
| s64 | A | 6668 | 8042 | 8465 | 8561 | 3093 | 1862 | 1809 |
| s64 | B3 | 3974 | 6666 | 8028 | 8446 | 3028 | 1850 | 1799 |
| zs64 | A | 4849 | 5380 | 5554 | 5584 | 5076 | 4758 | 3859 |
| zs64 | B3 | 3265 | 4749 | 5366 | 5545 | 5171 | 4794 | 3733 |
| fastfill | A | 6624 | 8112 | 8573 | 8677 | 5141 | 4768 | 3886 |
| fastfill | B3 | 6752 | 8180 | 8585 | 8672 | 5182 | 4809 | 3775 |
| fastfill_nc | A | 7615 | 8354 | 8546 | 8581 | 3102 | 1864 | 1808 |
| fastfill_nc | B3 | 4717 | 7146 | 8192 | 8488 | 3066 | 1842 | 1796 |

**Touch distance** (aligned, 16 MiB; MB/s)

| Candidate | 128 | 256 | 512 | 1024 | 2048 | 4096 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| copy d64t | 597 | 862 | 1339 | 1397 | 1432 | 536 |
| copy d64r | 874 | 1217 | 1534 | 1612 | 1602 | 868 |
| fill0 s64t | 1379 | 1737 | 2141 | 2731 | 2799 | 958 |

## The full tables (G5, 05:32)


**Copy** (MB/s)

| Candidate | Alignment | 4 KiB | 16 KiB | 64 KiB | 256 KiB | 1 MiB | 4 MiB | 16 MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| sys-memcpy | A | 13561 | 14050 | 10998 | 7764 | 1900 | 1754 | 1764 |
| sys-memcpy | W4 | 13562 | 13928 | 11491 | 7293 | 1917 | 1769 | 1756 |
| sys-memcpy | B3 | 13561 | 13874 | 11510 | 7670 | 1915 | 1769 | 1751 |
| w32 | A | 3688 | 3745 | 3803 | 3712 | 1278 | 1151 | 1170 |
| w32 | W4 | 3676 | 3742 | 3852 | 3861 | 1298 | 1177 | 1195 |
| w32 | B3 | 1670 | 1680 | 1681 | 1665 | 1240 | 1120 | 1140 |
| w32t | A | 3687 | 3692 | 3674 | 3687 | 1317 | 1231 | 1252 |
| w32t | W4 | 3642 | 3752 | 3642 | 3677 | 1316 | 1237 | 1243 |
| w32t | B3 | 2408 | 2450 | 2454 | 2457 | 1329 | 1259 | 1260 |
| w32z | A | 3484 | 3501 | 3458 | 3469 | 1628 | 1458 | 1414 |
| w32z | W4 | 3478 | 3465 | 3431 | 3444 | 1620 | 1447 | 1415 |
| w32z | B3 | 1607 | 1612 | 1614 | 1615 | 1146 | 1058 | 1034 |
| d64 | A | 7312 | 7539 | 7240 | 7247 | 1342 | 1220 | 1228 |
| d64 | W4 | 1867 | 1872 | 1880 | 1866 | 1323 | 1245 | 1242 |
| d64 | B3 | 1862 | 1877 | 1874 | 1854 | 1326 | 1246 | 1239 |
| d64t | A | 7313 | 6974 | 6540 | 6551 | 1326 | 1260 | 1270 |
| d64t | W4 | 2742 | 2807 | 2817 | 2795 | 1348 | 1292 | 1307 |
| d64t | B3 | 2766 | 2810 | 2834 | 2840 | 1376 | 1268 | 1295 |
| d64z | A | 6136 | 6238 | 5742 | 5732 | 1681 | 1512 | 1470 |
| d64z | W4 | 1774 | 1806 | 1804 | 1809 | 1244 | 1139 | 1109 |
| d64z | B3 | 1795 | 1800 | 1803 | 1804 | 1238 | 1146 | 1109 |
| d64zt | A | 5507 | 5241 | 5246 | 5261 | 1567 | 1376 | 1352 |
| d64zt | W4 | 2591 | 2588 | 2604 | 2614 | 1388 | 1337 | 1320 |
| d64zt | B3 | 2595 | 2593 | 2602 | 2607 | 1399 | 1333 | 1307 |
| d64s | W4 | 5736 | 5948 | 5975 | 5970 | 1322 | 1212 | 1203 |
| d64s | B3 | 5698 | 5911 | 6056 | 5766 | 1325 | 1208 | 1205 |
| d64st | W4 | 5646 | 5702 | 5639 | 5700 | 1359 | 1282 | 1306 |
| d64st | B3 | 5487 | 5720 | 5586 | 5649 | 1369 | 1288 | 1307 |
| d64sz | W4 | 5073 | 5101 | 5030 | 5059 | 1610 | 1419 | 1399 |
| d64sz | B3 | 5083 | 5126 | 5072 | 5091 | 1610 | 1435 | 1399 |
| vx | A | 13057 | 13918 | 10991 | 10978 | 1400 | 1303 | 1312 |
| vx | W4 | 13126 | 13900 | 11506 | 11488 | 1425 | 1334 | 1332 |
| vx | B3 | 13019 | 13901 | 11503 | 11551 | 1447 | 1325 | 1347 |
| vxt | A | 13048 | 11769 | 9387 | 9568 | 1553 | 1448 | 1441 |
| vxt | W4 | 12838 | 11784 | 9490 | 9454 | 1474 | 1371 | 1384 |
| vxt | B3 | 12838 | 11763 | 9497 | 9424 | 1488 | 1388 | 1381 |
| vxz | A | 9708 | 9950 | 7838 | 7835 | 1743 | 1561 | 1531 |
| vxz | W4 | 9688 | 9917 | 8154 | 8100 | 1702 | 1505 | 1469 |
| vxz | B3 | 9681 | 9941 | 8159 | 8136 | 1702 | 1501 | 1463 |
| w32r | A | 3685 | 3723 | 3876 | 3882 | 1333 | 1268 | 1264 |
| w32r | W4 | 3676 | 3730 | 3871 | 3804 | 1328 | 1241 | 1277 |
| w32r | B3 | 2411 | 2511 | 2485 | 2526 | 1313 | 1246 | 1264 |
| d64r | A | 7292 | 7542 | 7124 | 7172 | 1363 | 1276 | 1291 |
| d64r | W4 | 2769 | 2810 | 2816 | 2838 | 1358 | 1291 | 1291 |
| d64r | B3 | 2749 | 2802 | 2810 | 2844 | 1358 | 1289 | 1283 |
| fastcopy | A | 7285 | 7542 | 7145 | 7192 | 1341 | 1291 | 1292 |
| fastcopy | W4 | 3820 | 3874 | 3870 | 3891 | 1325 | 1258 | 1257 |
| fastcopy | B3 | 1880 | 2825 | 2811 | 2840 | 1343 | 1277 | 1291 |

**Fill with 0** (MB/s)

| Candidate | Alignment | 4 KiB | 16 KiB | 64 KiB | 256 KiB | 1 MiB | 4 MiB | 16 MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| sys-bzero | A | 30116 | 31507 | 31874 | 31965 | 31616 | 3253 | 3197 |
| sys-bzero | B3 | 28054 | 30910 | 31722 | 31926 | 31419 | 3210 | 3235 |
| sys-memset | A | 30113 | 31507 | 31874 | 31968 | 31598 | 3210 | 3244 |
| sys-memset | B3 | 28044 | 30912 | 31718 | 31930 | 31410 | 3243 | 3241 |
| s32 | A | 3766 | 3863 | 3891 | 3890 | 3789 | 1433 | 1458 |
| s32 | B3 | 3007 | 3569 | 3739 | 3785 | 3668 | 1476 | 1448 |
| s64 | A | 7155 | 7500 | 7583 | 7603 | 6999 | 1552 | 1550 |
| s64 | B3 | 4928 | 6672 | 7356 | 7499 | 7215 | 1448 | 1391 |
| s64t | A | 7168 | 7404 | 7087 | 7161 | 6793 | 2573 | 2496 |
| s64t | B3 | 4890 | 6688 | 7003 | 7194 | 5959 | 2621 | 2421 |
| vs | A | 12655 | 13794 | 14111 | 14192 | 12981 | 1530 | 1500 |
| vs | B3 | 6929 | 11258 | 13342 | 13990 | 12798 | 1505 | 1511 |
| vst | A | 12884 | 13861 | 11480 | 11485 | 10344 | 2683 | 2579 |
| vst | B3 | 7006 | 11308 | 10939 | 11403 | 10582 | 2635 | 2534 |
| fastfill | A | 28440 | 31026 | 31751 | 31936 | 31620 | 3255 | 3164 |
| fastfill | B3 | 26259 | 30445 | 31475 | 31894 | 31357 | 3328 | 3197 |
| fastfill_nc | A | 7340 | 7549 | 7576 | 7606 | 7137 | 1563 | 1560 |
| fastfill_nc | B3 | 5595 | 6986 | 7444 | 7568 | 7159 | 1489 | 1389 |

**Fill with 0x5A** (MB/s)

| Candidate | Alignment | 4 KiB | 16 KiB | 64 KiB | 256 KiB | 1 MiB | 4 MiB | 16 MiB |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| sys-memset | A | 9471 | 10088 | 10204 | 10229 | 10043 | 2680 | 2625 |
| sys-memset | B3 | 9797 | 10075 | 10166 | 10228 | 9737 | 2656 | 2664 |
| s64 | A | 6950 | 7455 | 7387 | 7601 | 7238 | 1541 | 1553 |
| s64 | B3 | 4841 | 6662 | 7344 | 7542 | 7036 | 1457 | 1390 |
| zs64 | A | 5931 | 6191 | 6287 | 6200 | 6268 | 2568 | 2392 |
| zs64 | B3 | 4315 | 5632 | 6121 | 6267 | 6268 | 2549 | 2520 |
| fastfill | A | 9798 | 10125 | 10209 | 10229 | 6283 | 2540 | 2413 |
| fastfill | B3 | 9465 | 9990 | 10178 | 10229 | 6283 | 2633 | 2526 |
| fastfill_nc | A | 7339 | 7549 | 7407 | 7605 | 7384 | 1531 | 1514 |
| fastfill_nc | B3 | 5602 | 6986 | 7444 | 7568 | 6901 | 1476 | 1391 |

**Touch distance** (aligned, 16 MiB; MB/s)

| Candidate | 128 | 256 | 512 | 1024 | 2048 | 4096 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| copy d64t | 1251 | 1268 | 1272 | 1282 | 1267 | 1280 |
| copy d64r | 1257 | 1284 | 1274 | 1290 | 1308 | 1271 |
| fill0 s64t | 2437 | 2492 | 2506 | 2499 | 2467 | 2490 |
