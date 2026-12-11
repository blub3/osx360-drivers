/*
 * XenonStats: the processor source.
 *
 * The busy share of all running processors over the last interval, from the
 * host's tick counters (HOST_CPU_LOAD_INFO, summed over all processors).
 * One Mach call per sample, no allocation. See DESIGN.md, 3.
 */

#include <string.h>
#include <sys/types.h>
#include <sys/sysctl.h>

#include "xs_sources.h"

static unsigned int xs_sysctl_uint(const char *name, unsigned int fallback) {
  int     value = 0;
  size_t  length = sizeof(value);

  if ((sysctlbyname(name, &value, &length, NULL, 0) != 0) || (length != sizeof(value)) || (value < 0)) {
    return fallback;
  }
  return (unsigned int) value;
}

static unsigned int xs_permille(unsigned int part, unsigned int total) {
  /* Rounded; total is at most 4,000,000 here, so part * 1000 fits in 32 bits. */
  return ((part * 1000u) + (total / 2u)) / total;
}

//
// The counts of processors: configured (hw.ncpu) and running (hw.activecpu).
// Read at the start and when the menu opens, not every interval.
//
void xs_cpu_counts(xs_cpu *c) {
  c->configured = xs_sysctl_uint("hw.ncpu", 0);
  c->running    = xs_sysctl_uint("hw.activecpu", c->configured);
}

int xs_cpu_open(xs_cpu *c) {
  memset(c, 0, sizeof(*c));
  c->host   = mach_host_self();
  c->status = XS_WARMING;
  xs_cpu_counts(c);
  return 0;
}

xs_status xs_cpu_sample(xs_cpu *c) {
  host_cpu_load_info_data_t info;
  mach_msg_type_number_t    count = HOST_CPU_LOAD_INFO_COUNT;
  kern_return_t             kr;
  natural_t                 delta[CPU_STATE_MAX];
  unsigned int              user;
  unsigned int              system;
  unsigned int              total;
  int                       i;

  kr = host_statistics(c->host, HOST_CPU_LOAD_INFO, (host_info_t) &info, &count);
  if (kr != KERN_SUCCESS) {
    c->status = XS_FAILED;
    c->error  = kr;
    return c->status;
  }

  if (!c->have_last) {
    memcpy(c->last, info.cpu_ticks, sizeof(c->last));
    c->have_last = 1;
    c->status    = XS_WARMING;
    return c->status;
  }

  // Unsigned differences: a counter that wrapped since the last sample still gives the right step.
  for (i = 0; i < CPU_STATE_MAX; i++) {
    delta[i]   = info.cpu_ticks[i] - c->last[i];
    c->last[i] = info.cpu_ticks[i];
  }

  user   = delta[CPU_STATE_USER] + delta[CPU_STATE_NICE];
  system = delta[CPU_STATE_SYSTEM];
  total  = user + system + delta[CPU_STATE_IDLE];

  if (total == 0) {
    // Two samples within one tick: keep the last reading.
    c->status = XS_STALE;
    return c->status;
  }

  c->ticks = total;
  while (total > 4000000u) {
    user   >>= 1;
    system >>= 1;
    total  >>= 1;
  }

  c->user_permille   = xs_permille(user, total);
  c->system_permille = xs_permille(system, total);
  c->busy_permille   = xs_permille(user + system, total);
  c->status          = XS_OK;
  c->error           = 0;
  return c->status;
}

void xs_cpu_close(xs_cpu *c) {
  if (c->host != MACH_PORT_NULL) {
    mach_port_deallocate(mach_task_self(), c->host);
    c->host = MACH_PORT_NULL;
  }
}
