/*
 * xenos_gld_slots.h
 * G-01 (roadmap, the reading part, 2026-12-04): which slots of GLEngine's dispatch table a program's drawing goes through, and
 * how often. After the stock gldInitDispatch or gldUpdateDispatch every word of the table (the first XGS_SLOTS) that points
 * into the stock renderer's code is replaced by a stub of ours; the stub (gld_slot_stubs.s, made by make-gld.sh) saves r3 to
 * r11 and f1 to f13, counts the call and jumps to the stock function with the caller's registers, stack and return address
 * unchanged, so any signature passes through. One stub per context and slot (XGS_CONTEXTS x XGS_SLOTS), so a slot's stock
 * function is found without knowing what its arguments are. Nothing is drawn differently. A measuring build only, for
 * programs on the software renderer, never WindowServer.
 *
 * Log lines (through the logging GLD's line writer; xenos-gld-log.py reads them):
 *   D <seq> <us> <thread> table <context> <the table's first XGS_SLOTS words as the stock renderer left them>   (first take
 *     of each context)
 *   D <seq> <us> <thread> taken <context> <mask of slots 0-31> <mask of slots 32-63>   every take that took a slot
 *   D <seq> <us> <thread> full <context>              a context beyond XGS_CONTEXTS: its slots are not taken (not counted)
 *   S <seq> <us> <thread> slot <slot> <calls>         calls in total so far, every 2 s while slots are called, at a context's
 *     end and at gldTerminateLibrary (the last line of a slot is its total)
 */
#ifndef xenos_gld_slots_h
#define xenos_gld_slots_h
#include "xenos_gld.h"

enum { XGS_CONTEXTS = 8, XGS_SLOTS = 64 };

typedef struct {
  int (*isStock)(uint32_t address);                  /* 1: an address in the stock renderer's code */
  void (*line)(char kind, const char *name, const uint32_t *words, unsigned count);
  uint32_t (*microseconds)(void);
} XgsHooks;

void xenos_gld_slots_setup(const XgsHooks *hooks);
/* After the stock gldInitDispatch or gldUpdateDispatch (context: their first argument, table: their second). */
void xenos_gld_slots_take(uint32_t context, uint32_t *table);
/* gldDestroyContext: the context's stubs are free again (its counts stay). */
void xenos_gld_slots_forget(uint32_t context);
/* S lines for every slot whose count changed since the last report. */
void xenos_gld_slots_report(void);
/* The counts (for the tests). */
/* r46q: how many dispatch updates read a known table directly (no kernel call) */
uint32_t xenos_gld_slots_direct_reads(void);
uint32_t xenos_gld_slots_count(uint32_t slot);

/* G-07's app glue: the stock function of a context's slot (NULL if the context's slots are not taken). */
XenosGLDFunction xenos_gld_slots_original(uint32_t context, uint32_t slot);
/* Called by stub number index (context * XGS_SLOTS + slot): counts and returns the stock function to jump to. */
XenosGLDFunction xenos_gld_slot_enter(uint32_t index);
/* The stubs' addresses, in index order (gld_slot_stubs.s). */
extern const uint32_t xenos_gld_slot_stub_table[XGS_CONTEXTS * XGS_SLOTS];
#endif
