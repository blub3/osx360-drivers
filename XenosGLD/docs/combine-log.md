# gpu-combine: GL_ARB_texture_env_combine on two units (log)

Branch `gpu/combine`, from `gpu/xenos-driver` at 8b1a4f0. A helper session of
the thread `gpu` in the burst of 2026-12-27 (host and G5 only, nothing on the
Xbox). The brief: `coordination/notes/lead.md`, "gpu: briefs for parallel
sessions", brief 2.

## 2026-12-27 18:32: the key, the shader building and one unit against the CPU path (host)

- The key: `XenosFragmentKey` has `combine[2]` and `combine1[2]` at its end (a unit's colour part and alpha part, one
  word each, made by `xenos_fragment_combine_part` from GL's names; bit 31 marks a made word, so a key with the mode
  COMBINE and no words stays unknown, as before). `xenos_fragment_key` leaves them 0: no caller makes a COMBINE key yet,
  and the raster refuses COMBINE as before.
- The shader: only what libxenos' encoder has (ADD, MUL, MAX, MULADD, a register's negation), in the shapes the older
  shaders use: at most one constant operand an instruction, only a register negated. GL's clamp of a unit's result
  costs four instructions where the function or the scale can leave [0, 1] (no clamp bit and no MIN in the encoder).
  The ALU instructions go six to an exec. One unit keeps `XF_PROGRAM` (five registers), two units `XF_PROGRAM2` (eight).
- The constants: `xenos_fragment_constants_combine` (constants 3 to 6 beside the two environment colours: 1, -1/2, 2, 4;
  zero; 1 - each environment colour). The raster's `sendConstants` does not send them: it is outside the block this
  branch may edit (question to gpu).
- Kept shaders: 64 keys with a COMBINE unit, then NULL until `xenos_fragment_combine_reset`.
- test-fragment on the host (gcc, -O2): PASS, 15,729 checks, 0 failures. The old frames as before (14,400); new: 940
  COMBINE frames of one unit (every pair of the six functions, 25 random choices each of sources, operands, scales and
  base; CoreGraphics' set A on the four bases), 962,560 pixels, each within 1 a channel of `xenos_cpu_draw` (28,397
  channels 1 off), and 8 checks of the key, the keeping, the limit and the two-unit shaders' validity.
- Not shown: two units with COMBINE are built and valid for the check, but no model run yet (the test has no third
  vertex stream). Nothing ran on hardware.

## 2026-12-27 18:38: two units through the model; test-raster unchanged; the G5's first run

- test-fragment has two-unit frames now (1,200: COMBINE over COMBINE, COMBINE over MODULATE or REPLACE, those over
  COMBINE; random functions, sources, operands, scales and bases; the textures tiled in texture constants 0 and 1, a
  third vertex stream by `xenos_vertices3`), each against `xenos_cpu_draw` with two units. Host (gcc, -O2): PASS,
  16,929 checks, 0 failures; 940 frames of one unit and 1,200 of two, 2,186,240 pixels within 1 a channel (63,515
  channels 1 off).
- **5 of the 1,200 two-unit frames are not run by the model**: their shaders are longer than the 96 words the model
  holds (`tools/gpu/gpu-model.h`, `programWords[96]` and 32 steps; not this branch's file). They pass XenosGPU's
  command check and are counted in the test's output; the longest is 105 words (35 slots). All five are COMBINE over
  COMBINE. Whether the hardware has a length limit near that is not known here (question to gpu).
- The old cases' count: the base's test-fragment (8b1a4f0) has 14,781 checks; this one 14,781 + 940 + 1,200 + 8.
- test-raster on the host: the base 423,534 checks, 0 failures; this branch at 45f1a36 the same 423,534, 0 failures
  (the plain run; not the XR_STREAMS and XR_SPLIT runs of make-gld).
- The G5 (gcc 4.0.1, -O2, folder `~/osx360-build/combine/`, load 0.04 before): test-fragment at 45f1a36 (one unit
  only): PASS, 15,729 checks, 0 failures, 2 min 10 s. The two-unit frames have not run on the G5 yet.

## 2026-12-27 18:42: every word of a part (an optional run); the note for gpu

- `XF_COMBINE_ALL=1 test-fragment`: every word a part can have (function, scale, each argument's source and
  operand: 15,408 for the colour, 2,328 for the alpha), on each of the four bases, beside a random other part:
  70,944 one-unit frames more. Host: PASS, 87,873 checks, 0 failures (88 s). The plain run stays at 16,929 checks.
- By hand count a unit has at most 18 ALU instructions (7 a part, 4 for the clamp), so a two-unit shader at most
  44 slots (132 words); the longest seen in the random frames is 105 words.
- The note for gpu with five questions is in `coordination/notes/gpu.md` under "gpu-combine, 2026-12-27".
- The G5's load was 2.39 at 18:38 and 2.86 at 18:39 (another thread's work): the two-unit frames were not run there.

## Next step

(18:38) The two-unit test-fragment on the G5 (if its load is below 1.5), then make-gld's 39 on the G5 (not run by
this session: test-raster alone takes 4 minutes on the host). Then the raster's block: unit 0's COMBINE from `env[]`
by `xenos_fragment_combine_part`; it waits for gpu's answers in `coordination/notes/gpu.md` ("gpu-combine,
2026-12-27"): the constants in `sendConstants`, unit 1's nine other environment words in `XenosGLDState`, the
model's program length, a clamp bit in the encoder. Not done at all: trilinear with COMBINE, the sources TEXTUREn
(crossbar), DOT3.
