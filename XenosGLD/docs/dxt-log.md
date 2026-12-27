# gpu-dxt: compressed textures (DXT1, DXT3, DXT5) on the GPU path

The log of the helper session `gpu-dxt` (branch `gpu/dxt`, from
`gpu/xenos-driver` at 8b1a4f0). Host and G5 only; nothing on the Xbox.
The brief: `coordination/notes/lead.md`, "gpu: briefs for parallel sessions",
Brief 1. The way: decode each compressed level on the CPU into the 32-bit
texel words the GPU path already uploads.

## Next step

(18:37) The decoder, its reference and its cases are in and pushed (23f6adc); test-texture passes on the host and on the
G5. Running: the whole `make-gld.sh` on the G5 from clean (`~/osx360-build/dxt/r1-src` to `r1-out`, log
`~/osx360-build/dxt/r1-build.log`, started 18:36:05). Next, in this order:

1. Read `r1-build.log` on the G5: the count of PASS lines (39 expected, as `gpu`'s r50m build), `make-gld-exit 0`, and
   test-raster's three counts there. Write them here.
2. `gpu`'s answers to the four points in `coordination/notes/gpu.md` ("gpu-dxt, 2026-12-27"): above all what GLEngine
   writes into a compressed level's container words (the guess below). Until that is read, nothing here is known to
   meet a real compressed texture.
3. Then, if the guess holds: a compressed case in test-texture's frames through the GPU model (a drawing with a DXT
   texture against GL's rule, not only the conversion), and the block path's `xenos_tile_word` call per texel replaced
   by the table `xenos_texture_convert_blocks` already has (speed only).

## Entries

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
