/*
 * XenonStats: the load source.
 *
 * The three load averages (getloadavg) and the uptime (now - kern.boottime).
 * Two system calls, no allocation; sampled when the menu opens. Note: the
 * uptime comes from the clock, and the Xbox's clock loses about 8 s an hour
 * (DESIGN.md, 10.7).
 */

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <sys/time.h>

#include "xs_sources.h"

int xs_load_open(xs_load *l) {
  memset(l, 0, sizeof(*l));
  l->status = XS_WARMING;
  return 0;
}

xs_status xs_load_sample(xs_load *l) {
  double          averages[3];
  struct timeval  boot;
  size_t          length = sizeof(boot);
  int             mib[2] = { CTL_KERN, KERN_BOOTTIME };
  time_t          now;
  int             i;

  if (getloadavg(averages, 3) != 3) {
    l->status = XS_FAILED;
    l->error  = errno;
    return l->status;
  }
  for (i = 0; i < 3; i++) {
    l->load100[i] = (averages[i] > 0.0) ? (unsigned int) ((averages[i] * 100.0) + 0.5) : 0;
  }

  if ((sysctl(mib, 2, &boot, &length, NULL, 0) != 0) || (boot.tv_sec == 0)) {
    l->status = XS_FAILED;
    l->error  = errno;
    return l->status;
  }
  now = time(NULL);
  l->uptime_s = (now > boot.tv_sec) ? (unsigned long) (now - boot.tv_sec) : 0;

  l->status = XS_OK;
  l->error  = 0;
  return l->status;
}

void xs_load_close(xs_load *l) {
  (void) l;
}
