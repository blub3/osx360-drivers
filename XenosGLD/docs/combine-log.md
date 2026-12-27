# gpu-combine: GL_ARB_texture_env_combine on two units (log)

Branch `gpu/combine`, from `gpu/xenos-driver` at 8b1a4f0. A helper session of
the thread `gpu` in the burst of 2026-12-27 (host and G5 only, nothing on the
Xbox). The brief: `coordination/notes/lead.md`, "gpu: briefs for parallel
sessions", brief 2.

## Next step

(2026-12-27 18:23) Read xenos_fragment.h/.c, xenos_cpu_draw.c's combineKnown,
xenos_compose.c's setA and the block of xenos_raster.c that reads the texture
environment. Then: the layout of the combine fragment key and the test cases
in test-fragment.c against the CPU path; then the shader building; then
test-fragment and test-raster on the host; then the G5 if its load is below
1.5.
