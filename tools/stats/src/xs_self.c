/*
 * XenonStats: the program's own cost (getrusage), the clock, and all
 * sources together. See DESIGN.md, 3 and 7.
 */

#include <string.h>
#include <sys/resource.h>
#include <sys/time.h>

#include "xs_sources.h"

double xs_now(void) {
  struct timeval tv;

  gettimeofday(&tv, NULL);
  return (double) tv.tv_sec + ((double) tv.tv_usec / 1000000.0);
}

int xs_self_open(xs_self *s) {
  memset(s, 0, sizeof(*s));
  s->status  = XS_WARMING;
  s->started = xs_now();
  return 0;
}

xs_status xs_self_sample(xs_self *s) {
  struct rusage usage;

  if (getrusage(RUSAGE_SELF, &usage) != 0) {
    s->status = XS_FAILED;
    return s->status;
  }
  s->used_s = (double) usage.ru_utime.tv_sec + ((double) usage.ru_utime.tv_usec / 1000000.0) +
              (double) usage.ru_stime.tv_sec + ((double) usage.ru_stime.tv_usec / 1000000.0);
  s->elapsed_s = xs_now() - s->started;
  if (s->elapsed_s <= 0.0) {
    s->status = XS_WARMING;
    return s->status;
  }
  s->share_percent = 100.0 * s->used_s / s->elapsed_s;
  s->status = XS_OK;
  return s->status;
}

void xs_all_open(xs_all *a, const char *net_name) {
  xs_cpu_open(&a->cpu);
  xs_mem_open(&a->mem);
  xs_load_open(&a->load);
  xs_net_open(&a->net, net_name);
  xs_disk_open(&a->disk);
  xs_smc_open(&a->smc);
  xs_self_open(&a->self);
}

void xs_all_close(xs_all *a) {
  xs_cpu_close(&a->cpu);
  xs_mem_close(&a->mem);
  xs_load_close(&a->load);
  xs_net_close(&a->net);
  xs_disk_close(&a->disk);
  xs_smc_close(&a->smc);
}
