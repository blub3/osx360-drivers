# gpu-dxt: compressed textures (DXT1, DXT3, DXT5) on the GPU path

The log of the helper session `gpu-dxt` (branch `gpu/dxt`, from
`gpu/xenos-driver` at 8b1a4f0). Host and G5 only; nothing on the Xbox.
The brief: `coordination/notes/lead.md`, "gpu: briefs for parallel sessions",
Brief 1. The way: decode each compressed level on the CPU into the 32-bit
texel words the GPU path already uploads.

## Next step

(18:43) The decoder, its reference, its cases and frames with a compressed texture through the GPU model are in and
pushed (the code's tip b67efba, then this log; state of 18:45). test-texture passes on the host and on the G5 at the tip. **Not done: the whole
`make-gld.sh` on the G5** (the brief's "39 PASS"): see the entry of 18:36 to 18:42 below. Next, in this order:

1. `make-gld.sh` on the G5 from clean at the branch's tip, when no other thread's test runs there (two processors):
   `git archive` of the tip into `~/osx360-build/dxt/<name>-src`, then
   `sh <name>-src/XenosGLD/make-gld.sh ~/osx360-build/dxt/<name>-src ~/osx360-build/dxt/<name>-out > <name>-build.log 2>&1`.
   Expected: 39 PASS lines and no FAIL line, as `gpu`'s r50m build; test-texture 916,388 checks; test-raster's three
   counts as on the host (423,534, 423,554, 423,329).
2. `gpu`'s answers to the four points in `coordination/notes/gpu.md` ("gpu-dxt, 2026-12-27"): above all what GLEngine
   writes into a compressed level's container words (the guess in the first entry). Until that is read, nothing here
   is known to meet a real compressed texture.
3. If the internal word turns out to be the compressed code: the four case labels in `xenos_fragment.c`'s `glBase`
   (`gpu`'s or Brief 2's file), then test-texture's compressed frames with the code as the internal format
   (`frame()`, where `gFrameDxt` sets `t.internal`), and a compressed case in test-raster.
4. For a sitting (`gpu`'s): the brief's DXT1 quad through the GPU path by the check program, and a Quake demo run on
   the merged tip for no regression.

## Entries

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
