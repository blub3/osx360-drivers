/*
 * XenonStats: the sources of the figures.
 *
 * Each source is plain C behind the same small interface:
 *   xs_<name>_open()   once: take what the source needs (a port, a node)
 *   xs_<name>_sample() each interval: fill the reading, return its state
 *   xs_<name>_close()  release what open took
 * A source allocates nothing per sample. A source that is not on this system
 * says XS_MISSING, and the rest of the program works on. See DESIGN.md, 3.
 *
 * Built for Mac OS X 10.4 and 10.5 on PowerPC, 32-bit, no AltiVec.
 */

#ifndef XS_SOURCES_H
#define XS_SOURCES_H

#include <mach/mach.h>

typedef enum {
  XS_OK = 0,      /* read in this interval */
  XS_WARMING,     /* the first sample: a rate needs two */
  XS_MISSING,     /* not on this system (no driver, no key, no interface) */
  XS_STALE,       /* present, but not updated in its expected time */
  XS_FAILED       /* the call failed; the error is in .error */
} xs_status;

/* Processor: the busy share of all running processors over the last interval. */
typedef struct {
  /* reading */
  xs_status     status;
  int           error;            /* kern_return_t or errno when XS_FAILED */
  unsigned int  busy_permille;    /* user + system + nice, 0 to 1000 */
  unsigned int  user_permille;    /* user + nice */
  unsigned int  system_permille;
  unsigned int  ticks;            /* all ticks in the interval (for tests) */
  unsigned int  running;          /* hw.activecpu */
  unsigned int  configured;       /* hw.ncpu */
  /* private */
  mach_port_t   host;
  natural_t     last[CPU_STATE_MAX];
  int           have_last;
} xs_cpu;

int       xs_cpu_open(xs_cpu *c);
xs_status xs_cpu_sample(xs_cpu *c);
void      xs_cpu_counts(xs_cpu *c);  /* refresh running and configured (menu opens) */
void      xs_cpu_close(xs_cpu *c);

/* Memory: the four kinds of pages, in MB (1 MB = 1,048,576 bytes). */
typedef struct {
  /* reading */
  xs_status     status;
  int           error;
  unsigned int  total_mb;         /* hw.memsize */
  unsigned int  wired_mb;
  unsigned int  active_mb;
  unsigned int  inactive_mb;
  unsigned int  free_mb;
  unsigned int  used_mb;          /* wired + active: what the menu bar shows */
  /* private */
  mach_port_t   host;
  unsigned int  page_kb;          /* page size in KB */
} xs_mem;

int       xs_mem_open(xs_mem *m);
xs_status xs_mem_sample(xs_mem *m);
void      xs_mem_close(xs_mem *m);

#endif /* XS_SOURCES_H */
