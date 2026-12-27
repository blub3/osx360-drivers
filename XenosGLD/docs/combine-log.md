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

## 2026-12-27 18:47: the state at the end of the burst

- Commits on `gpu/combine` after the base 8b1a4f0: 21257c5 (this log), 45f1a36 (the key and the shader building),
  b2cfd82 (two-unit frames), 663266a (the optional run of every word), f0a730b (a rename), 22cd7b5
  (`xenos_fragment_load` sends COMBINE's constants for a one-unit COMBINE key).
- Host, 22cd7b5: test-fragment PASS, 16,929 checks, 0 failures. With `XF_COMBINE_ALL=1` (at 663266a): PASS, 87,873
  checks, 0 failures.
- Host, f0a730b: test-raster (the plain run) PASS, 423,534 checks, 0 failures, the base's count (2 min 47 s). 22cd7b5
  differs from it only in `xenos_fragment_load`, which the raster does not call.
- G5, 22cd7b5 (gcc 4.0.1, -O2; the load 1.30 before, another thread's test-raster running beside it): test-fragment
  PASS, 16,929 checks, 0 failures, 2 min 10 s; the two-unit frames included (63,516 channels 1 off, the host 63,515).
- Not run: make-gld's 39 on the G5, test-raster on the G5, the XR_STREAMS and XR_SPLIT runs of test-raster,
  `XF_COMBINE_ALL=1` on the G5. Nothing ran on the Xbox; no COMBINE shader has run on the hardware.
- Not done of the brief: the raster's block (no COMBINE key reaches the raster; it refuses COMBINE as before), so
  no COMBINE case in test-raster. It waits for gpu's answers (below).

## 2026-12-27 18:56: the raster part as a proposal, on `gpu/combine-raster` (from 642f6da)

The lead's word of 18:48 (the owner at 18:45: finished threads work on): the raster part on a branch of its own, with
the smallest changes outside the brief's files that it needs; `gpu/combine` stays as it is. Every line outside the
brief's files, and why (for gpu to take or redo):

- `xenos_gld_state.h`, `XenosGLDRaster`: one field, `env1Words[9]`, before `clearDepth`. Why: GL_COMBINE on unit 1
  needs unit 1's environment words 1 to 9 (31d8 + 0x7c + 4 on), and the state held only word 0 (`env1`). Why there
  and not in `XenosGLDState`: `tools/gpu/raster-replay.c` (line 278) refuses a recording whose `XenosGLDState` word
  count is not this tree's, but takes fewer words of `XenosGLDRaster`; the part before `clearDepth` is what
  `xenos_gld_app.c` records. So recordings made before stay readable (the words read 0: unit 1's COMBINE refused in
  the replay as it was in the run), and new recordings hold the words. The cost: a recording of this tree cannot be
  read by an older raster-replay (it has 9 raster words more).
- `xenos_gld_state.c`, `xenos_gld_read_raster`: one added line that reads those nine words.
- `xenos_raster.c`, a new static function `combineWords` above `drawOne`: a unit's nine words into the key's two
  (`xenos_fragment_combine_part` twice; the scales from their float bits). Why a function: the block uses it for
  both units.
- `xenos_raster.c`, the block that reads the environment into the key (the brief's block): where a unit's mode is
  0x8570, the key's COMBINE words; a part xenos_fragment does not take refuses the drawing (XT_FORMAT, as before).
- `xenos_raster.c`, one added line at the per-triangle level choice: a one-unit COMBINE key with a trilinear choice
  is refused (XT_TRILINEAR), as two units refuse it two lines below. Why: there is no trilinear COMBINE shader, and
  without the line such a batch would fail only at the build.
- `xenos_raster.c`, `sendConstants`: for a key with a COMBINE unit, the constants 3, 5 and 6 into the group (4 stays
  0). Why: the COMBINE shaders read them; the other keys' words are unchanged, so their command words are too.

In the brief's own files on this branch: `xenos_fragment.c` keeps 64 COMBINE shaders and now gives the oldest one's
place to a 65th key (on `gpu/combine` it gives NULL): the raster can meet any number of keys over a process's life.
test-fragment's check of the limit follows (16,930 checks, one more).

State at this commit: compiled on the host without a warning; test-fragment PASS, 16,930 checks, 0 failures.
test-raster has not run on this commit yet, and has no COMBINE case yet.

## 2026-12-27 19:03: stopped on the lead's word (the usage); the raster proposal's tests

- `gpu/combine-raster` at 1028b7b, host, the whole test-raster in the three ways, each PASS with 0 failures and the
  base's count plus the COMBINE phase's 1,583 checks: plain 425,117 (base 423,534); `XR_STREAMS=1` 425,137 (base
  423,554); `XR_STREAMS=1 XR_SPLIT=600` 424,912 (base 423,329). The bases were run from 8b1a4f0 in the same session.
- The COMBINE phase: 450 frames, 1,125 drawings (543 with two units: both COMBINE 189, unit 0 only 186, unit 1
  only 168), 3,807,600 pixels within 1 a channel of `xenos_cpu_draw`; under XR_SPLIT 400 of 850 submissions end
  inside a band; 8 checks of the keys and the refusals (DOT3, TEXTUREn, a colour operand in alpha, a scale of 3,
  unit 0's ADD under a unit 1). No key had to be left out for the model's 96 words in these frames.
- test-fragment on this branch: PASS, 16,930 checks, 0 failures (host).
- The G5: the script waited from 18:48 for a load below 1.5 and started make-gld.sh from clean at 642f6da
  (`gpu/combine`) at 18:58:56. Stopped by its process ids at 19:02 on the lead's word: 23 PASS lines and 0 FAIL
  lines so far, **not finished** (it stood in test-texture-place); `XF_COMBINE_ALL=1` did not run there. Nothing of
  this session runs on the G5 now. Its folder `~/osx360-build/combine/` holds the tree and the partial `gld-out`.
- Not run on this branch: make-gld (the G5), so the other tests that read `XenosGLDRaster` (test-gld-raster,
  test-gld-app, raster-replay) are not shown with the nine added words. Not started: DOT3, the crossbar sources.
- A proposal for the model, for gpu (not changed here): `tools/gpu/gpu-model.h` `programWords[96]` to 144 and
  `step[32]` to 48: by hand count the longest two-unit COMBINE shader is 44 slots (132 words); 105 words were seen.

## Next step

(19:03; the session ended here) 1. make-gld.sh from clean on the G5: first at `gpu/combine` (642f6da, the 39),
then at `gpu/combine-raster`, which changes `XenosGLDRaster`; then `XF_COMBINE_ALL=1 test-fragment` there. 2. gpu
reads the proposal (`gpu/combine-raster`, the entry of 18:56 names every line outside the brief's files and why)
and the five questions in `coordination/notes/gpu.md`. 3. The crossbar sources (TEXTURE0, TEXTURE1 with two units):
a third bit for a source in the part's word, the other unit's texel register and base in the shader; the CPU path
has them, so the same tests apply. 4. DOT3: no opcode in the encoder (ADD, MUL and swizzles would do it in about
seven instructions), and the CPU path has no DOT3, so its reference must be written from the spec. 5. Trilinear
with COMBINE. 6. On the Xbox (gpu's sitting): a COMBINE quad by a check program before anything relies on it.
