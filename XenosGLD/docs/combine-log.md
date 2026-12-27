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

## Next step

(18:32) test-raster on the host (the count unchanged), then the G5 if its load is below 1.5; then a model run of the
two-unit COMBINE shaders in test-fragment; then the raster's block (unit 0 from `env[]`), which waits for gpu's answer
on the constants and on unit 1's environment words.
