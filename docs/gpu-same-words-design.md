# queue same's compare: the design (decision 124 (2), r55a)

Written 2026-12-29 by `gpu`, host only. Branch `gpu/same-words` from `main` 90a9960f. The design was written before any run on the Xbox; the results are at the end.

## What is slow

Row 277's profile was a live map on dc1, main's AppG, sampled 10 s at 10 ms (gpu-work/demo-1229-0928). In it, `memcmp`
took 144 of the game thread's 860 samples (16.7 %). All of it is called from `xenos_raster_queue_draw`, in `sameAsLast`
(xenos_raster_queue.c). Under `queue same` (r51a), each drawing's inputs are compared with the last drawing queued in full
on the same queue. An equal drawing is queued without its state, and the player draws it with its own copy.

## What is compared, and how often it is equal

Per drawing, by the sizes of the G5's 32-bit build (`sizeof` and `offsetof` compiled with gcc-4.2 `-arch ppc` against
r54z's tree):

| Block | Bytes | When |
| --- | --- | --- |
| `XenosGLDState` | 144 | every drawing |
| `XenosGLDRaster` up to `clearDepth`, then `clearDepth` | 148 + 8 | every drawing |
| unit 0's and unit 1's bias with their four colour words | 2 x 20 | textured drawings |
| GLEngine's container of unit 0 and of unit 1 | 2 x 512 | each unit that has one |

So a drawing with two textured units compares 1,364 bytes, and one with one unit 832. The texture ids and the
containers' presence are compared as words first.

How often they are equal: the GLD's "app raster thread" lines (`same` against `calls`, per 300 frames) give 93.3 to
93.7 % in row 282's demo (demo-1229-0949) and 95.1 to 95.5 % in row 277's live map. So nearly every compare runs to its
last byte. An early exit saves nothing in the common case. Only the bytes compared and the cost of a byte count.

The calls a frame by the same lines: about 2,780 drawings a frame in the demo and about 3,170 on the live map. That is
roughly 2.5 to 4 MB compared a frame.

## Why memcmp costs this much here (inference)

libSystem's `memcmp`, as read on the G5 (Leopard's, `otool -tV`; Tiger's has not been read), compares one word a turn:
`lwz`, `addi`, `lwz`, `addi`, `xor.`, `bdnzt`. The `xor.` waits for its second load, and the branch waits for the
`xor.`. The G5 executes out of order and overlaps the turns. The Xbox's core is in order, so each turn waits out its
loads.

## The ways the lead named, and what holds

1. **A change counter per state block: not sound here.** GLEngine writes its state and its texture containers itself.
   The GLD sees the drawing calls, the dispatch updates and some texture calls (gldModifyTexture, gldCreateTexture,
   ...), but not glEnable, glBlendFunc or glTexParameter. A counter bumped by our hooks would miss those changes, and a
   missed change draws a wrong picture.
2. **A hash kept at the write: not sound here, for the same reason.** There is no write we see. A hash taken at our read
   must read every byte anyway. A matching hash must still be confirmed by a compare, because hashes collide. So with
   94 % equal drawings it saves nothing.
3. **Comparing only what the hooks touched:** as 1.
4. **Chosen (r55a): the same bytes, compared by a loop that does not wait on each word.** `xenos_same_words`
   (XenosGLD/src/xenos_same_words.h, header only) compares eight words a turn. Their sixteen loads do not depend on
   each other; the eight differences are folded by xor and or into one word and tested once. Any rest goes word by
   word. A block that is not whole aligned words goes to `memcmp`. All four blocks are whole words, and all copies are
   in structs or GLEngine's 4-byte words. The bytes compared are memcmp's, so the answer is equal exactly when memcmp
   says 0. Nothing else changes: the ring, the player, the answers, the pictures.

Two later steps, not in r55a:

- **Compare only the container words the player reads.** xenos_texture_read reads 0x44 to 0x8b and twelve levels of
  0x18 bytes from 0xd4, so up to 0x1f3. That is 432 of 512 bytes, about 12 % fewer bytes a drawing. Sound only after an
  audit that nothing else reads the copied containers. The recorder's `recTexels` reads them too.
- **The read before the compare:** `xenos_gld_read_raster` and `xenos_gld_read_state` took 8.6 % of the game thread.
  When GLEngine's own words are unchanged, they rebuild the same structs. Skipping them is the same compare question,
  one step earlier, on GLEngine's bytes. A larger change.

## Host tests (this computer and the G5; not hardware)

- `test-same-words` (XenosGLD/test/test-same-words.c, in make-gld.sh). Every length 0 to 2,048 bytes and every
  alignment 0 to 3 of both blocks (the memcmp fallback's long odd lengths only aligned), each checked against memcmp:
  equal blocks, and one byte changed by 0x01, 0x80 and 0xff at every place. On this computer (gcc, -O0, -O2, -Os) and
  on the G5 (gcc-4.2 -arch ppc -O2): **PASS, 30,015,652 checks**.
- Timing of 1,364 equal bytes in the drawing's block order, 2,000,000 drawings, on the G5 (-O2, one processor free,
  r54zm building on the other): memcmp 0.699 us, xenos_same_words 0.536 us a drawing (1.30 times). The G5 runs out of
  order and hides most of memcmp's waits, so this is a floor for the Xbox, not its ratio. On this computer glibc's
  vector memcmp is faster than both; it says nothing about the Xbox.
- GCC 4.2's code for the turn (otool on the test, G5): the sixteen `lwz` ahead of their `xor`, the `or`s interleaved,
  one `or.` and `bne` per eight words, 35 instructions per 32 bytes.
- To come in the side build after r54zm (one build at a time on the G5): make-gld's test-gld-app with
  `TEST_QUEUE_SAME=1` and raster-replay with `queue same`. Every answer and the build's hashes must be as without
  `queue same`, as today.

## Predicted share (inference)

memcmp's turn on the Xbox: about 8 cycles a word, the `xor.` waiting for its load (a model, not measured). The new turn:
about 2.5 cycles a word (35 instructions per 8 words, one load a cycle). That is about 3 times fewer; the G5 gives at
least 1.3. So memcmp's 16.7 % of the game thread on the live map should become 5.5 to 13 %, the game thread 4 to 11 %
shorter. Row 277 had the two raster threads about 30 % waiting and the game thread 2 % waiting, so the game thread
bounds the frame. The rate should then rise by about the same share, on the live map and, with similar drawings a
frame, in the demo. A demo round can show a rate of 0.95 to 1.05 times by noise alone, so the first hardware row's
judged criterion should be the pictures and the answers. The share should be read in a profiled map like row 277.

## The hardware row (not written until the lead has read this)

A demo round on the boot that stands then: A main's AppG, S the r55a AppG, the same conf as row 282's A.

- The pictures 20, 50 and 80 byte for byte: the same answers give the same pictures.
- The "app raster thread" lines' `same` share, reported and not judged. It does not repeat exactly even with the same
  code: row 282's B1 and B2 differ by up to 1,521 in `same` and 5,875 in calls per 300 frames, because the calls are
  counted per raster thread and the split between them depends on timing. Shares: 94.1 against 94.4 % in the first
  300 frames.
- The rate reported, with a pass only for "at least 0.95 of A".

Then, on the owner's words, a profiled live map as row 277, to read memcmp's new share.

## Results on the Xbox (added 2026-12-30)

Tested on Xbox 360 Slim running Mac OS X 10.4.11 (a test entry with the full-screen path on, three processors):

- Row 299, Quake 3's demo, `queue same`: the pictures equal to `main`'s plug-in's; 30.8 and 30.4 frames a second against
  30.0. The gain is near the demo's spread.
- Row 304, a live map by script, together with the 1,024-entry texture table (r55q) and two settings of the session
  (`enter 1`, the game's `r_primitives 2`): 29.32 frames a second against 27.36 with `main`'s plug-in (row 303). The row
  measures the sum and names no single cause.
