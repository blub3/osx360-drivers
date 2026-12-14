/* xenos_gld_display.h: what xenos_gld_log.c calls for a surface drawable (0x50) when compiled with XENOS_GLD_DISPLAY. */
#ifndef xenos_gld_display_h
#define xenos_gld_display_h
#include "xenos_gld.h"
/* stock is the stock renderer's gldAttachDrawable; parameters are the three words of the call (0, 0, surface ID). */
uint32_t xenos_gld_display_attach(XenosGLDFunction stock, uint32_t plugin, const uint32_t *parameters, uint32_t screen);
#ifdef XENOS_GLD_WINDOWSERVER
int xenos_gld_display_arm(void);          /* see xenos_gld_display.c */
#endif
#endif
