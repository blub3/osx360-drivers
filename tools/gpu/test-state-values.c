/*
 * test-state-values: libxenos state block values against the register headers in the tree (GPU plan step 2.1).
 *   gcc -std=gnu99 -w -I XenonCoreGraphics/src -I libxenos -I XenosGPU/src -o t tools/gpu/test-state-values.c \
 *       libxenos/xenos_state.c libxenos/xenos_cmd.c && ./t
 */
#include <stdio.h>
#include <stdint.h>
#include "adreno_common.xml.h"
#include "adreno_pm4.xml.h"
#include "a2xx.xml.h"
#include "xenos_state.h"
#include "xenos_cmd.h"
static int failures;
static void check(const char *what, uint32_t expected, uint32_t value) {
  printf("%-12s %08x %08x%s\n", what, expected, value, expected == value ? "" : " DIFFERENT");
  failures += expected != value;
}

int main(void) {
  XenosState s; xenos_state_default(&s, 32, 32);
  uint32_t vte = A2XX_PA_CL_VTE_CNTL_VTX_W0_FMT | A2XX_PA_CL_VTE_CNTL_VPORT_X_SCALE_ENA | A2XX_PA_CL_VTE_CNTL_VPORT_X_OFFSET_ENA |
                 A2XX_PA_CL_VTE_CNTL_VPORT_Y_SCALE_ENA | A2XX_PA_CL_VTE_CNTL_VPORT_Y_OFFSET_ENA;
  check("vte", vte, xenos_state_vte_control(&s));
  s.directXClip = 1;
  check("vte z", vte | A2XX_PA_CL_VTE_CNTL_VPORT_Z_SCALE_ENA | A2XX_PA_CL_VTE_CNTL_VPORT_Z_OFFSET_ENA, xenos_state_vte_control(&s));
  check("clip", A2XX_PA_CL_CLIP_CNTL_DX_CLIP_SPACE_DEF(DXCLIP_DIRECTX), 1u << 19);
  xenos_state_default(&s, 32, 32); xenos_state_source_over(&s);
  check("blend", A2XX_RB_BLEND_CONTROL_COLOR_SRCBLEND(FACTOR_SRC_ALPHA) | A2XX_RB_BLEND_CONTROL_COLOR_DESTBLEND(FACTOR_ONE_MINUS_SRC_ALPHA) |
    A2XX_RB_BLEND_CONTROL_ALPHA_SRCBLEND(FACTOR_ONE) | A2XX_RB_BLEND_CONTROL_ALPHA_DESTBLEND(FACTOR_ONE_MINUS_SRC_ALPHA), xenos_state_blend_control(&s));
  XenosState d; xenos_state_default(&d, 32, 32); d.depthTest = d.depthWrite = 1;
  check("depth", A2XX_RB_DEPTHCONTROL_Z_ENABLE | A2XX_RB_DEPTHCONTROL_Z_WRITE_ENABLE | A2XX_RB_DEPTHCONTROL_ZFUNC(FUNC_LESS), xenos_state_depth_control(&d));
  XenosState t; xenos_state_default(&t, 32, 32); t.stencil = 1; t.stencilFunc = XENOS_FUNC_ALWAYS; t.stencilPass = XENOS_STENCIL_REPLACE; t.stencilRef = 1;
  check("stamp", A2XX_RB_DEPTHCONTROL_STENCIL_ENABLE | A2XX_RB_DEPTHCONTROL_Z_ENABLE | A2XX_RB_DEPTHCONTROL_ZFUNC(FUNC_ALWAYS) |
    A2XX_RB_DEPTHCONTROL_STENCILFUNC(FUNC_ALWAYS) | A2XX_RB_DEPTHCONTROL_STENCILZPASS(STENCIL_REPLACE), xenos_state_depth_control(&t));
  check("refmask", A2XX_RB_STENCILREFMASK_STENCILREF(1) | A2XX_RB_STENCILREFMASK_STENCILMASK(0xff) | A2XX_RB_STENCILREFMASK_STENCILWRITEMASK(0xff), xenos_state_stencil_refmask(&t));
  XenosState e; xenos_state_default(&e, 32, 32); e.depthTest = 1; e.stencil = 1; e.stencilFunc = XENOS_FUNC_EQUAL; e.stencilFail = e.stencilDepthFail = 5;
  check("stencil ops", A2XX_RB_DEPTHCONTROL_STENCIL_ENABLE | A2XX_RB_DEPTHCONTROL_Z_ENABLE | A2XX_RB_DEPTHCONTROL_ZFUNC(FUNC_LESS) | A2XX_RB_DEPTHCONTROL_STENCILFUNC(FUNC_EQUAL) |
    A2XX_RB_DEPTHCONTROL_STENCILFAIL(STENCIL_INVERT) | A2XX_RB_DEPTHCONTROL_STENCILZFAIL(STENCIL_INVERT), xenos_state_depth_control(&e));
  XenosState op; xenos_state_default(&op, 32, 32); op.blend = 1; op.colorSrc = 6; op.colorDst = 7; op.alphaSrc = 4; op.alphaDst = 5; op.colorOp = 4; op.alphaOp = 3;
  check("blend ops", A2XX_RB_BLEND_CONTROL_COLOR_SRCBLEND((enum adreno_rb_blend_factor)6) | A2XX_RB_BLEND_CONTROL_COLOR_DESTBLEND((enum adreno_rb_blend_factor)7) | A2XX_RB_BLEND_CONTROL_COLOR_COMB_FCN(BLEND2_DST_MINUS_SRC) |
    A2XX_RB_BLEND_CONTROL_ALPHA_SRCBLEND((enum adreno_rb_blend_factor)4) | A2XX_RB_BLEND_CONTROL_ALPHA_DESTBLEND((enum adreno_rb_blend_factor)5) | A2XX_RB_BLEND_CONTROL_ALPHA_COMB_FCN(BLEND2_MAX_DST_SRC), xenos_state_blend_control(&op));
  printf("test-state-values: %s\n", failures ? "FAIL" : "PASS");
  return failures != 0;
}
