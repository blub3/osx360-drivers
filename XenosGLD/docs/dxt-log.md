# gpu-dxt: compressed textures (DXT1, DXT3, DXT5) on the GPU path

The log of the helper session `gpu-dxt` (branch `gpu/dxt`, from
`gpu/xenos-driver` at 8b1a4f0). Host and G5 only; nothing on the Xbox.
The brief: `coordination/notes/lead.md`, "gpu: briefs for parallel sessions",
Brief 1. The way: decode each compressed level on the CPU into the 32-bit
texel words the GPU path already uploads.

## Next step

(19:01) Stopped on the lead's word (the usage). The code's tip is ae792fb; nothing of this session runs on the G5.

1. **Owed: `make-gld.sh` on the G5 from clean at the tip** (the brief's 39 PASS). Three tries, none finished: r1
   (23f6adc) and r4 (c715529) stopped by me after 23 PASS lines each, r5 (ae792fb, started 18:58:47) stopped at 19:01
   on the lead's word with 12 PASS lines and no FAIL line (`~/osx360-build/dxt/r5-build.log`). The command:
   `sh <name>-src/XenosGLD/make-gld.sh ~/osx360-build/dxt/<name>-src ~/osx360-build/dxt/<name>-out`.
2. test-raster three ways on the host with ae792fb's sources, read at the stop: raster-plain: NOT FINISHED; raster-streams: NOT FINISHED; raster-split: NOT FINISHED;
3. **Owed: the note to `gpu`** about the comparison with the G5 and the proposal for a compressed case in
   test-raster (written, not yet appended to `coordination/notes/gpu.md`): the ends changed in ae792fb; the codes
   between the ends round to the nearest (the NVIDIA renderer's; Apple's CPU decoder rounds down: `gpu`'s to
   overrule); for test-raster, what test-texture's `frame()` does with `gFrameDxt` (6d0203c) carried into
   `makeTexture()` and run as extra phases after the old ones.
4. `gpu`'s answers to the four points of 18:36 in `coordination/notes/gpu.md` ("gpu-dxt, 2026-12-27"), above all what
   GLEngine writes into a compressed level's container words; then a sitting of `gpu`'s for the DXT1 quad.

## Entries

### 2026-12-27, 18:47 to 19:01: the rounding against the G5's own renderers; the ends changed

**The order** (the lead, after the first report): the decoder's values against a real Mac, and a change only if the
G5 shows one clear rule.

**The program.** `~/osx360-build/dxt/round/dxt-g5.c` on the G5 (not in the repository; built there with
`gcc -std=c99 -O2 -Wall -framework OpenGL`, no warning). SSH gave GL contexts without any prompt, three of them, all
off screen: an off-screen buffer and a pixel buffer on the "Apple Software Renderer" (2.1 APPLE), and a pixel buffer on
the "NVIDIA Quadro FX 4500 OpenGL Engine" (2.0 NVIDIA-1.5.48). Each lists both extensions, has 8 bits a channel with
alpha, and took all 348 textures without a GL error. A texture is 64 x 64 (256 blocks): uploaded with
glCompressedTexImage2D, read back with glGetTexImage, drawn 1:1 (nearest, GL_REPLACE, no dither) and read with
glReadPixels. Blocks for each of the four formats: the hand-made ones, 512 of random bytes, every pair of 5-bit values
(in red and blue) and every pair of 6-bit values (green) with the codes 0 1 2 3, and for DXT5 every pair of alpha0 and
alpha1 with the codes 0 to 7: 88,084 blocks, 1,409,344 texels (90,176 for each of DXT1 RGB, DXT1 RGBA and DXT3,
1,138,816 for DXT5). Run 18:50:18 to 18:50:22. The dumps, the two comparison tools (`dxt-compare.c` links the
branch's decoder, `dxt-models.c` holds a whole model of each renderer) and their outputs are in
`~/osx360-build/dxt/round/` and `round/tools/` there.

**What the G5 does.** The two dumps of the Apple Software Renderer are byte for byte the same. glGetTexImage gives
Apple's values on the NVIDIA context too: it is Apple's CPU decoder, whatever draws.

| | Apple's CPU decoder (glGetTexImage; the Apple Software Renderer's drawing) | The NVIDIA renderer's drawing |
| --- | --- | --- |
| A block's two end colours (codes 0, 1) | each field with its top bits repeated below (5-bit 3 is 24) | the same |
| Codes between the ends | the fraction of the 8-bit ends, rounded down | the fraction of the 8-bit ends, to the nearest |
| DXT1 RGB with color0 <= color1 | four colours all the same (not the extension's) | (c0 + c1) / 2 and black (the extension's) |
| DXT1 RGBA, the transparent code | alpha 0; drawn 0 0 0; glGetTexImage does not write the texel's RGB | alpha 0, drawn 0 0 0 |
| DXT3 and DXT5 with color0 <= color1 | four colours (the extension's) | three colours and black (not the extension's) |
| DXT3 alpha | nibble * 16, and 255 for 15 (not the extension's) | nibble * 17 (the extension's) |
| DXT5 alpha steps | to the nearest | to the nearest |
| A whole model of it against its texels | 0 wrong of 1,409,344 | 0 wrong of 1,409,344 |

The ends: 1,229,054 of 1,229,054 texels with code 0 or 1 are the repeated-bit value, in each of the four readings.
Rules that fit neither renderer: the exact fraction of the fields rounded once (this branch's until b67efba), GL's
rounded fields as ends, and a formula recalled from a public texture tool for older NVIDIA chips (up to 6 off).

**So: one clear rule for the ends, none for the codes between them, and the tables are each renderer's own.** The
branch's decoder before the change against the drawn pixels:

| Drawn by | DXT1 RGB | DXT1 RGBA | DXT3 | DXT5 | Largest difference |
| --- | --- | --- | --- | --- | --- |
| Apple Software Renderer, texels differing of 90,176 (DXT5: of 1,138,816) | 38,469 | 19,641 | 28,060 | 24,630 | 1 in a colour component where both take the same table; 14 in DXT3's alpha; up to 255 where Apple takes four colours in DXT1 RGB |
| NVIDIA Quadro FX 4500 | 15,482 | 15,559 | 34,884 | 34,781 | 1 in DXT1; up to 255 where it takes three colours in DXT3 and DXT5 |
| of them in the 512 random blocks (8,192 texels): Apple | 4,761 | 3,533 | 7,692 | 4,318 | |
| the same: NVIDIA | 2,806 | 2,883 | 4,420 | 4,293 | |

DXT5's alpha, every pair: 0 of 1,048,576 texels differ, on both.

**The change** (ae792fb), only where the G5 shows one rule: the ends are the fields with repeated bits (they were
GL's rounded fields: 5-bit 3 gave 25). The codes between the ends had to follow, since they are fractions of the
ends: they are now fractions of the 8-bit ends, and they keep this branch's rounding to the nearest, which is the
NVIDIA renderer's; Apple's CPU decoder rounds down there. That direction is a choice the G5 does not settle. Not
changed: which table a block takes (the extension's, where each renderer departs from it in a different place),
DXT3's alpha (nibble * 17), DXT5's alpha (already both renderers'). `texture-ref.h` follows in floating point;
test-texture has three more hand-made blocks whose ends differ from GL's rounded fields (14 now).

After the change, against the drawn pixels:

| Drawn by | DXT1 RGB | DXT1 RGBA | DXT3 | DXT5 | Largest difference |
| --- | --- | --- | --- | --- | --- |
| Apple Software Renderer | 30,613 | 14,125 | 21,026 | 16,263 | 1 in a colour component where both take the same table (the codes between the ends only); 14 in DXT3's alpha; up to 255 in DXT1 RGB's other table |
| NVIDIA Quadro FX 4500 | 0 | 0 | 22,524 | 22,578 | none in DXT1 (0 of 180,352 texels); up to 255 where it takes three colours in DXT3 and DXT5, nothing else |
| of them in the random blocks: Apple | 3,377 | 2,261 | 7,490 | 2,783 | |
| the same: NVIDIA | 0 | 0 | 2,028 | 2,058 | |

**Tests of the change.** Host: test-texture PASS, 916,394 checks, 0 failures, also under the sanitizers; six broken
variants of the new rule (GL's rounded field as a 5-bit or as a 6-bit end, either fraction rounded down, either
alpha step rounded down) each FAIL it (60 to 281 failures). G5: test-texture at ae792fb PASS, 916,394 checks, 0
failures, the output the host's byte for byte.

**What this does not show.** The G5 runs Mac OS X 10.5; Tiger's renderer on the Xbox crashes on a compressed quad, so
its decoder is not known to be Leopard's. One NVIDIA chip is one chip. What the Xenos chip itself does with these
formats (the later native step) is not touched here.

**The G5's `make-gld.sh` meanwhile.** Started 18:47:48 at c715529 (r4, the load 1.35) and stopped by me at 18:54
after 23 lines with PASS and none with FAIL, in test-raster, because the decoder was about to change. Started again
at 18:58:47 at ae792fb (r5).

### 2026-12-27, 18:36 to 18:43: frames through the model, the type word, the G5

**Frames with a compressed texture** (6d0203c). test-texture's `frame()` takes a compressed texture when `gFrameDxt`
names a code: every level random blocks, the code in the level's format word, the row word 0, the internal word the
code's base (RGB8 or RGBA8). The container is read, checked, the chosen level (two with trilinear) converted, drawn by
the GPU model and compared pixel by pixel with GL's rule on the reference decoder's texels, as the old frames. 300
seeds for each of the four formats, run after the old parts (their output lines are unchanged). 962 of 1,200 frames
drawn (the others refused for the border colour, as old frames are), 324,183 pixels compared, 116 frames with two
levels. With the compressed code as the internal word such a frame cannot be built: `xenos_fragment_key` refuses it
(`xenos_fragment.c`'s `glBase`, not this session's file; point 2 of the note to `gpu`).

**The type word** (b67efba). `xenos_texture_check` still compared the type words of a chain's levels for compressed
levels, though the decoder never uses them and what GLEngine writes there is not known: a difference would have
refused the texture (and a refused compressed texture goes to Apple's rasterizer, which crashes). Not asked any more;
test-texture's chains carry random row and type words. In the same commit the block path takes a texel's word
within its tile from a table made once, as `xenos_texture_convert_blocks` does (speed only; not measured).

**Results at the tip's sources.**

| Test | Where | Result |
| --- | --- | --- |
| test-texture | host (gcc, Linux) | PASS, 916,388 checks, 0 failures; also under the address and undefined-behaviour sanitizers, no report |
| test-texture | G5 (`make-gld.sh`'s flags, ppc) | PASS, 916,388 checks, 0 failures; the output byte for byte the host's; `xenos_texture.c` compiles there with -Wall -Wextra without a warning |
| the old type comparison put back; a wrong table index | host | each FAILS test-texture (16 and 1,326 failures) |
| test-raster three ways with b67efba's `xenos_texture.c` and the final `texture-ref.h` | host | PASS each, 0 failures: plain 423,534 checks, XR_STREAMS=1 423,554, XR_STREAMS=1 XR_SPLIT=600 423,329; each output equal to the base's (8b1a4f0), ended 18:44 |

**The G5's `make-gld.sh`: started, stopped by me, not finished.** Started 18:36:05 from clean on the tree of 23f6adc
(`~/osx360-build/dxt/r1-src`, log `r1-build.log`), the load 0.04 before. At 18:41 it had 23 PASS lines and no FAIL
line and stood in its first test-raster run, and a second test-raster, not mine, was running on the G5 (load 2.3,
two processors). I stopped my three processes at 18:42 (by their process ids, their command lines checked) rather
than slow another thread's test, and because the run could not end before this session does and its tree was no
longer the tip. At 18:45 the G5's load was 1.69 with another thread's test-raster and test-fragment running, so
I did not start it again. So "make-gld 39 PASS on the G5" is not shown: 23 of its PASS lines were reached on an older tree,
test-raster and everything after it did not run there. It is step 1 above.

### 2026-12-27, 18:23 to 18:37: the decoder, the reference, the cases (host and G5; nothing on the Xbox)

**Read.** `xenos_texture.c` and `.h` whole; `xenos_gld_state.h`'s `XGS_T_*`; `xenos_raster.c`'s `convertLevel` and its two
uses of `xenos_texture_base`; `xenos_fragment.c`'s `glBase`; the check program's frame 4 (`tools/gpu/agl-accel-check.c`);
the recording the brief names. The extension's text, "S3TC Compressed Texture Image Formats" and table 3.16.1, at
`https://registry.khronos.org/OpenGL/extensions/EXT/EXT_texture_compression_s3tc.txt` (read at 18:29, nothing saved):
the block layouts, the code tables, the alpha rules of the four formats, the image size ceil(w/4) * ceil(h/4) *
blocksize, "texels outside the image are irrelevant and undefined", and that it names no rounding rule.

**What the recording does not hold.** The brief expected the container words of a compressed level in the recording
of the check program's run of 2026-12-27 15:35. They are not there: the GLD's log of that run has the pixel format,
context and drawable calls only, and the program died at frame 4's quad inside Apple's rasterizer. So the code stands
on a guess, marked in `xenos_texture.h`: a level is compressed when its format word (`XGS_T_FORMAT`) is 0x83f0 to
0x83f3; its picture is then the application's blocks in rows of ceil(width / 4); its row and type words are not
asked. If GLEngine instead expands the blocks itself, the level arrives in an ordinary format and the old path takes
it. Asked of `gpu` (point 1 of the note).

**The change** (23f6adc).
- `xenos_texture.c`: `xenos_texture_dxt_block` (one block as 16 texel words), `xenos_texture_compressed`,
  `xenos_texture_compressed_bytes`; `xenos_texture_convert` and `xenos_texture_convert_blocks` branch to the decoder for
  a compressed level and are otherwise untouched; `xenos_texture_check` does not ask a compressed level's row;
  `xenos_texture_base` answers RGB for DXT1 RGB and RGBA for the other three.
- The values: each component is the extension's exact fraction (fields unpacked as UNSIGNED_SHORT_5_6_5, so / 31 and
  / 63) rounded once to the nearest of 255 steps, a half up. This is a choice: the extension names no rounding, and a
  decoder that widens to 8 bits first can differ by 1.
- `texture-ref.h`: the reference decoder, written from the extension's text in floating point (the implementation is
  in integers). `test-texture.c`, `partDxt`: 11 blocks whose 16 words were worked out by hand (both orders of
  color0 and color1, DXT1's black and transparent code 3, equal colours, DXT3's 16 alphas with color0 <= color1,
  DXT5 with alpha0 above and below alpha1), each put to the implementation and to the reference; 376 random levels
  (918,976 texels) of the four formats at 14 sizes from 1x1 over 5x7, 13x3, 33x7 and 100x33 to 256x128, and with
  every base at 13x7; 20 mipmap chains down to 1x1 (64x64, 256x32, 20x12, 1x1, 4x512 for each format) through
  `xenos_texture_check`; a level of another format, a missing level and a level above 2048 refused.

**Results.**

| Test | Where | Result |
| --- | --- | --- |
| test-texture | host (gcc, Linux) | PASS, 913,025 checks, 0 failures (909,401 before; its old output lines unchanged, one new line) |
| test-texture | G5 (`make-gld.sh`'s flags, ppc), load 0.04 before | PASS, 913,025 checks, 0 failures; the output byte for byte the host's |
| test-texture under the address and undefined-behaviour sanitizers | host | PASS, no report |
| nine deliberately broken decoders (weights swapped, DXT3 and DXT5 on the three-colour table, no transparent code, alpha codes 6 and 7 swapped, alpha bits shifted, alpha * 16, the colour bytes swapped, texels written outside the image, alpha0 >= alpha1) | host | each FAILS test-texture (50 to 448 failures) |
| test-raster plain | host | PASS, 423,534 checks, 0 failures; output equal to the base's |
| test-raster with XR_STREAMS=1 | host | PASS, 423,554 checks, 0 failures; output equal to the base's |
| test-raster with XR_STREAMS=1 XR_SPLIT=600 | host | PASS, 423,329 checks, 0 failures; output equal to the base's |

The base is the branch's start, 8b1a4f0, built the same way. The three test-raster runs used `xenos_texture.c` as
committed and `texture-ref.h` before the reference decoder was appended to it (functions test-raster does not use);
the G5's `make-gld.sh` run builds test-raster from the committed tree.

**Not done, and what this does not show.** Nothing ran on the hardware. No drawing with a compressed texture went
through the GPU model: only the conversion is tested. The raster still refuses a texture whose internal format is a
compressed code, in `xenos_fragment.c`'s `glBase` (point 2 of the note; not this session's file). The GLD does not
offer the two extensions (point 3). Apple's own decoder on the G5 was not compared with the rounding chosen here.
