/*
 * xenos_gld_slots.c: see xenos_gld_slots.h.
 */
#include "xenos_gld_slots.h"
#include <libkern/OSAtomic.h>
#include <mach/mach.h>
#include <pthread.h>
#include <string.h>

typedef struct {
  uint32_t context;                                  /* 0: free */
  int tableLogged;
  const uint32_t *readable;                          /* r46q: a table read whole before, so read directly */
  XenosGLDFunction original[XGS_SLOTS];
} Context;

static XgsHooks hooks;
static Context contexts[XGS_CONTEXTS];
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int32_t counts[XGS_SLOTS], lost;
static uint32_t reported[XGS_SLOTS], lostReported, lastReport;
static int fullLogged;
static uint32_t directReads;

void xenos_gld_slots_setup(const XgsHooks *h) { hooks = *h; }

static void say(char kind, const char *name, const uint32_t *words, unsigned count) {
  if (hooks.line) hooks.line(kind, name, words, count);
}

/* A stock function vanished from under a stub (its context was destroyed while GLEngine still called through the old
   table): counted as lost, answers 0. Not expected; the report says if it happened. */
static uint32_t nothing(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e, uint32_t f, uint32_t g, uint32_t h) {
  (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; (void)g; (void)h;
  return 0;
}

static void report(void) {
  unsigned i;
  for (i = 0; i < XGS_SLOTS; i++) {
    const uint32_t now = (uint32_t)counts[i];
    if (now != reported[i]) {
      const uint32_t words[2] = {i, now};
      reported[i] = now;
      say('S', "slot", words, 2);
    }
  }
  if ((uint32_t)lost != lostReported) {
    const uint32_t words[2] = {0xffffffffu, (uint32_t)lost};
    lostReported = (uint32_t)lost;
    say('S', "slot", words, 2);
  }
}

void xenos_gld_slots_report(void) {
  pthread_mutex_lock(&lock);
  report();
  if (hooks.microseconds) lastReport = hooks.microseconds();
  pthread_mutex_unlock(&lock);
}

uint32_t xenos_gld_slots_direct_reads(void) { return directReads; }

uint32_t xenos_gld_slots_count(uint32_t slot) { return slot < XGS_SLOTS ? (uint32_t)counts[slot] : (uint32_t)lost; }

XenosGLDFunction xenos_gld_slot_enter(uint32_t index) {
  const uint32_t c = index / XGS_SLOTS, slot = index % XGS_SLOTS;
  XenosGLDFunction original = c < XGS_CONTEXTS ? contexts[c].original[slot] : NULL;
  if (original == NULL) {
    OSAtomicIncrement32(&lost);
    return nothing;
  }
  /* every 2 s a report, by whichever thread finds the lock free (a drawing thread never waits for it); r48g: the clock read
     at every 32nd call of a slot only (row 195: the clock 2.5 % of the game thread) */
  if ((OSAtomicIncrement32(&counts[slot]) & 31) == 0 && hooks.microseconds && hooks.microseconds() - lastReport > 2000000u &&
      pthread_mutex_trylock(&lock) == 0) {
    report();
    lastReport = hooks.microseconds();
    pthread_mutex_unlock(&lock);
  }
  return original;
}

static Context *find(uint32_t context, int make) {
  unsigned i;
  for (i = 0; i < XGS_CONTEXTS; i++)
    if (contexts[i].context == context) return &contexts[i];
  for (i = 0; make && i < XGS_CONTEXTS; i++)
    if (contexts[i].context == 0) {
      memset(&contexts[i], 0, sizeof contexts[i]);
      contexts[i].context = context;
      return &contexts[i];
    }
  return NULL;
}

XenosGLDFunction xenos_gld_slots_original(uint32_t context, uint32_t slot) {
  XenosGLDFunction f = NULL;
  Context *x;
  if (slot >= XGS_SLOTS) return NULL;
  pthread_mutex_lock(&lock);
  if ((x = find(context, 0)) != NULL) f = x->original[slot];
  pthread_mutex_unlock(&lock);
  return f;
}

void xenos_gld_slots_take(uint32_t context, uint32_t *table) {
  uint32_t words[XGS_SLOTS], mask[2] = {0, 0};
  vm_size_t got = 0;
  Context *x;
  unsigned i, n, c;
  if (table == NULL || context == 0 || hooks.isStock == NULL) return;
  pthread_mutex_lock(&lock);
  x = find(context, 1);
  if (x == NULL) {
    if (!fullLogged) {
      fullLogged = 1;
      say('D', "full", &context, 1);
    }
    pthread_mutex_unlock(&lock);
    return;
  }
  c = (unsigned)(x - contexts);
  /* the table as far as it can be read (it may end before XGS_SLOTS words, at the end of its memory). r46q (queue 169:
     the 64 single reads were 41 % of Quake 3's main thread, as GLEngine updates the dispatch at most glBegin and glClear
     calls): a table this context had read whole before is read directly, as it is written below anyway; a new or short
     table is read word by word as before, and a whole one is then remembered. */
  if (table == x->readable) {
    memcpy(words, table, sizeof words);
    n = XGS_SLOTS;
    directReads++;
  } else {
    for (n = 0; n < XGS_SLOTS; n++) {
      if (vm_read_overwrite(mach_task_self(), (vm_address_t)(uintptr_t)(table + n), 4, (vm_address_t)(uintptr_t)&words[n],
                            &got) || got != 4)
        break;
    }
    x->readable = n == XGS_SLOTS ? table : NULL;
  }
  if (!x->tableLogged) {
    uint32_t line[1 + XGS_SLOTS];
    x->tableLogged = 1;
    line[0] = context;
    memcpy(line + 1, words, n * 4);
    say('D', "table", line, 1 + n);
  }
  for (i = 0; i < n; i++) {
    const uint32_t stub = xenos_gld_slot_stub_table[c * XGS_SLOTS + i];
    if (words[i] == stub || !hooks.isStock(words[i])) continue;
    x->original[i] = (XenosGLDFunction)(uintptr_t)words[i];
    table[i] = stub;
    mask[i / 32] |= 1u << (i % 32);
  }
  if (mask[0] | mask[1]) {
    const uint32_t line[3] = {context, mask[0], mask[1]};
    say('D', "taken", line, 3);
  }
  pthread_mutex_unlock(&lock);
}

void xenos_gld_slots_forget(uint32_t context) {
  Context *x;
  pthread_mutex_lock(&lock);
  if ((x = find(context, 0)) != NULL) memset(x, 0, sizeof *x);
  report();
  pthread_mutex_unlock(&lock);
}
