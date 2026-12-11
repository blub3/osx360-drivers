/* xenos_gld_draw.h: the measuring build of XenosGLD (xenos_gld_draw.c). */
#ifndef xenos_gld_draw_h
#define xenos_gld_draw_h
#include "xenos_gld.h"
void xenos_gld_draw_take(uint32_t plugin, uint32_t *table);
void xenos_gld_draw_forget(uint32_t plugin);
void xenos_gld_draw_call(uint32_t index, const uint32_t *args);
#endif
