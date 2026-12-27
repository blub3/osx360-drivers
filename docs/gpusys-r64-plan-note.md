# gpusys: a note for the plan after row 215 on r64 (2026-12-27)

The lead asked for this on 12-27 at about 09:56, as a note and not code. It is written from row 215's numbers (the r64
boot of 09:33:33, XenosGPU 0.0.6d10 with `XenosGPURing64K`; docs/gpusys-log.md) and from the source. A line marked
*reading* comes from the code and has not been measured.

## 1. Starved presents under back-to-back full batches

**Measured (row 215, S2).** One client, `gs1-submit --sizes`, sent 1,000 NOP batches at each size, each waiting for
its fence and then submitting the next at once. The desktop's present ran alongside.

| words a batch | 1 | 4,096 | 7,680 | 7,816 | 10,000 | 15,360 |
| --- | --- | --- | --- | --- | --- | --- |
| desktop frames a second | 66.3 | 64.6 | 19.5 | 18.8 | 49.4 | **0.1** |
| longest time without a desktop frame | 17 ms | 31 ms | 227 ms | 164 ms | 35 ms | **6.9 s** |

At 15,360 words two "stall after" lines came. They are not a hang: the ring had drained at the dump (rptr = wptr),
and nothing was reset. Why 10,000 words did better than 7,680 is not known. A per-tick record of the present timer's
busy and idle answers would show it.

**Why (reading).** XenosGPU draws the desktop from its present timer (`XenosGPU.cpp`, the timer's busy branch). A tick that
finds the ring busy draws nothing: it counts a busy tick and re-arms the timer. After 10 busy ticks in a row (150 ms)
it writes the "stall after" line. A client that submits again as soon as its fence is done keeps the ring busy at
nearly every tick, so the desktop's present gets no turn. Nothing in the kernel gives the present a share. The
larger the batch, the longer the ring is busy after each submit (0.38 to 0.39 us a word just for the copy, so about
5.9 ms at 15,360 words). 0.0.6d8's limit of 7,680 already shows it (19.5 a second).

**What it means for the product.**

- **The full-screen client (the game) is not affected.** While it is attached, the desktop's present is stopped by
  design and the game's own Present is the picture. Row 223 bears this out: the mirror ran at 13.6 frames a second,
  0 of 5,069 frames went over a submission, the longest stretch without a GPU frame was 0.77 s, and 0 stall lines
  came since 09:38. There, 15,360 words help and cost nothing.
- **A client that draws while the desktop is shown can freeze the desktop.** That covers a GL program in a window, a
  test tool, and later level 2's GLD inside WindowServer. Sending large batches back to back, it can freeze the
  desktop for seconds at 15,360 words and drop it to under 20 frames a second at 7,680. Whether a real windowed client
  sends that way is not known: row 223's game drew with parts of 5,347 words on average and presented between frames.
  The synthetic run is the worst case.
- **Row 215's P7 ("no stall line")** fails by its letter only because of this synthetic step. The play itself wrote
  none.

**Options (no code yet), and a recommendation.**

1. **Present priority in the submit path.** When the present timer has missed K ticks in a row (for example 2, that
   is 30 ms), a submit waits until a present has gone, or answers busy as the drain wait does. The cost is the
   client's throughput while the desktop is shown. A row with criteria before: the desktop at 30 frames a second or
   more under `gs1-submit --sizes 7680,15360 1000`, the client's batches a second recorded, and row 176's steps
   unchanged.
2. **The desktop's present queued behind the current batch** instead of waiting for a drained ring. This is the
   larger change, because the present's display-state words and the fence order change.
3. **The large limit only for the full-screen client:** `XenosGPUSubmitWords` 15,360 for the attached full-screen
   client, and 7,680 (or 4,096) for every other client. This is small and matches today's use, but it does not help
   the desktop under 7,680-word batches.

My recommendation: if 0.0.6d10's 64 KiB ring is ever proposed as a default, do 3 first, because it keeps every
windowed client where 0.0.6d8 has it. Do 1 as its own row before any windowed client (level 2, a GL window) is meant
to send large parts. 2 only if 1 costs too much.

## 2. What XR32 and the way back still need from a sitting

**The way back** (from the test entry r64 to the default `l3t`). The stick's default has been `l3t` again since the
lead's step of 09:34 (kboot.conf `87ed5ab2…`), so the way back is a restart and nothing more on the stick:

- `next-boot.sh`, the logger stopped (watch-14), the owner at the console, and the owner's go;
- `sudo shutdown -h now`, then the eject start;
- after the start: `desk.sh state` (the default `l3t`, three processors, the time base 49,875,000 Hz), HEALTH PASS,
  and the checksums of all pre-existing files on the stick unchanged (row 215's P7, last part).

That is one restart, about 5 minutes, and nothing of mine runs on it.

**XR32** (P8: the same 0.0.6d10 build without the key, a6305be8). It shows that the build behaves as 0.0.6d9 when
the key is off, which is what the default would run if 0.0.6d10 were merged with the key off (CLAUDE.md 2.5). What a
sitting needs:

- the lead stages an entry for `XR32.MKE` as it did r64: an ELF made from `L3T.ELF` with the archive name, by the
  boot safety protocol, with `l3t` as the way back;
- a restart onto it (the owner at the console, the owner's go), then under my claim, about 8 minutes, the picture
  changing as named in the claim:
  - `r64-steps.sh freeze` into a new folder;
  - `R64_KIND=xr32 r64-steps.sh start`: no "ring:" start line, `XenosGPUSubmitWords` 7,680, CP_RB_CNTL's size field
    12, CP_RB_BASE = the heap base 0x08200000, the memory manager at 0x08210000;
  - `sizes` up to 7,680 and `over` (7,681 refused);
  - `fs boot` … `fs end` (row 176's steps, as on ft6), then `probe`;
- then the way back as above: a second restart.

To save one restart, the way back from r64 can be the start onto XR32, and XR32's way back the start onto `l3t`. That
is two restarts in one sitting for both.

**Before XR32 (host only):** `fs-props --platform` finds no platform expert by `IOServiceMatching("IOPlatformExpert")`
on Tiger. Either read the heap base from the memory manager's start line, as on r64, or fix the tool: one small
change, a G5 build and a dry run. probe-run.sh's "two clocks" criterion needs a completed wait of 100 ms or more,
because the kernel's elapsed time comes back 0 on a timed-out wait.

## 3. The refused 98-word batch (the lead's question)

The line is "XenosGPU: refused a batch of 98 words: reason 9 at word 52 (detail 0x08212000)". It has come the same
since 12-01 on every boot in the records, and it is a deliberate refusal by the GPU regression suite, not a fault:

- **Reason 9 is `kXenosCheckVertexFetch`:** a vertex fetch constant written in the batch whose buffer lies outside the
  caller's allocations. The check finds it at the draw packet, which is word 52.
- **The batch is libxenos' isolation test** (`xenos_driver_tests.c`, part 2). A second client B submits the "clear"
  test with its addresses pointing into client A's memory, and the test expects the refusal (reason 7, 9 or 10).
- **Built on the host and checked with XenosGPU's check against B's memory only**, it gives "98 words, reason 9 at
  word 52", and the detail is A's allocation + 0x2000: 0x08212000 with A at 0x08210000 (the 32 KiB ring's layout) and
  0x08222000 with A at 0x08220000 (r64's).
- **It runs in every `xenos-test run all`**, which `tools/host/xbox-health.sh` runs at every health check. So the
  line comes once per health run, whoever runs it.
- **On r64 before gpu's staging:** four health runs (the lead's at 09:35, mine at 09:38, 09:41 and 09:42), which
  matches the 4 lines gpu counted.
- **During the play (09:45 to 09:53)** nothing of mine ran. The three lines then must come from runs of xenos-test
  in that window, a health run or xenos-test itself, by whoever ran it. Which runs they were is not known from here.
- **What a look would add:** the r64 lines' detail (expected 0x08222000) and their times against the health runs.
  That is one read of system.log under a claim, if wanted.
