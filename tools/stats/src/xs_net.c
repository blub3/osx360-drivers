/*
 * XenonStats: the network source.
 *
 * Bytes per second in and out on one interface, from the AF_LINK entry's
 * if_data (getifaddrs). The counters are 32 bits and wrap at 4 GB: the
 * difference is taken in unsigned 32-bit arithmetic, which is right across
 * one wrap per interval (at 100 Mbit/s a wrap takes 343 s, far longer than
 * an interval). Packets are not shown: the Xbox's driver keeps no packet
 * counts yet (NW-2). See DESIGN.md, 3.
 *
 * The interface: the configured name, or the first one that is up and
 * running, not loopback, with an IPv4 address.
 */

#include <errno.h>
#include <ifaddrs.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <net/if.h>

#include "xs_sources.h"
#include "xs_settings.h"

int xs_net_open(xs_net *n, const char *name) {
  memset(n, 0, sizeof(*n));
  if (name != NULL) {
    strlcpy(n->want, name, sizeof(n->want));
  }
  n->status = XS_WARMING;
  return 0;
}

//
// One walk over the interface list: the name to show and its two counters.
// Returns 1 when found and up, 0 when not, -1 when getifaddrs failed.
//
static int xs_net_find(const char *want, char *name, size_t size,
                       unsigned int *in, unsigned int *out, int *error) {
  struct ifaddrs        *list;
  struct ifaddrs        *ifa;
  const struct if_data  *data;
  const unsigned int    upMask = IFF_UP | IFF_RUNNING;
  int                   found = 0;

  if (getifaddrs(&list) != 0) {
    *error = errno;
    return -1;
  }

  name[0] = '\0';
  if (want[0] != '\0') {
    strlcpy(name, want, size);
  } else {
    for (ifa = list; ifa != NULL; ifa = ifa->ifa_next) {
      if ((ifa->ifa_addr != NULL) && (ifa->ifa_addr->sa_family == AF_INET) &&
          ((ifa->ifa_flags & upMask) == upMask) && ((ifa->ifa_flags & IFF_LOOPBACK) == 0)) {
        strlcpy(name, ifa->ifa_name, size);
        break;
      }
    }
  }

  if (name[0] != '\0') {
    for (ifa = list; ifa != NULL; ifa = ifa->ifa_next) {
      if ((ifa->ifa_addr != NULL) && (ifa->ifa_addr->sa_family == AF_LINK) &&
          (ifa->ifa_data != NULL) && (strcmp(ifa->ifa_name, name) == 0)) {
        data  = (const struct if_data *) ifa->ifa_data;
        *in   = data->ifi_ibytes;
        *out  = data->ifi_obytes;
        found = ((ifa->ifa_flags & IFF_UP) != 0);
        break;
      }
    }
  }

  freeifaddrs(list);
  return found;
}

xs_status xs_net_sample(xs_net *n) {
  char          name[XS_IFNAME];
  unsigned int  in = 0;
  unsigned int  out = 0;
  int           error = 0;
  int           found;

  found = xs_net_find(n->want, name, sizeof(name), &in, &out, &error);
  if (found < 0) {
    n->status    = XS_FAILED;
    n->error     = error;
    n->have_last = 0;
    return n->status;
  }
  return xs_net_update(n, found, name, in, out, xs_now());
}

xs_status xs_net_update(xs_net *n, int present, const char *name,
                        unsigned int in, unsigned int out, double now) {
  double        elapsed;
  unsigned int  deltaIn;
  unsigned int  deltaOut;

  if (!present) {
    n->status    = XS_MISSING;
    n->have_last = 0;
    n->in_bps    = 0;
    n->out_bps   = 0;
    strlcpy(n->name, (name != NULL) ? name : "", sizeof(n->name));
    return n->status;
  }

  if (strcmp(name, n->name) != 0) {
    // Another interface than last time: start over.
    strlcpy(n->name, name, sizeof(n->name));
    n->have_last = 0;
  }
  n->in_total  = in;
  n->out_total = out;

  if (!n->have_last) {
    n->last_in   = in;
    n->last_out  = out;
    n->last_time = now;
    n->have_last = 1;
    n->status    = XS_WARMING;
    return n->status;
  }

  elapsed = now - n->last_time;
  if (elapsed < 0.5) {
    // Too soon for a rate: keep the last one.
    return n->status;
  }

  deltaIn  = in - n->last_in;     // unsigned: right across one wrap
  deltaOut = out - n->last_out;
  n->in_bps    = (unsigned int) (((double) deltaIn / elapsed) + 0.5);
  n->out_bps   = (unsigned int) (((double) deltaOut / elapsed) + 0.5);
  n->last_in   = in;
  n->last_out  = out;
  n->last_time = now;
  n->status    = XS_OK;
  n->error     = 0;
  return n->status;
}

void xs_net_close(xs_net *n) {
  (void) n;
}

/* For the menu's interface choices: each interface that is up and not
   loopback, once, by its link entry, in the system's order. */
int xs_net_list(char names[][XS_IFNAME], int max) {
  struct ifaddrs  *list;
  struct ifaddrs  *ifa;
  int             count = 0;
  int             seen;
  int             i;

  if (getifaddrs(&list) != 0) {
    return 0;
  }
  for (ifa = list; (ifa != NULL) && (count < max); ifa = ifa->ifa_next) {
    if ((ifa->ifa_addr == NULL) || (ifa->ifa_addr->sa_family != AF_LINK) ||
        ((ifa->ifa_flags & IFF_UP) == 0) || ((ifa->ifa_flags & IFF_LOOPBACK) != 0)) {
      continue;
    }
    seen = 0;
    for (i = 0; i < count; i++) {
      seen |= (strcmp(names[i], ifa->ifa_name) == 0);
    }
    if (!seen) {
      strlcpy(names[count], ifa->ifa_name, XS_IFNAME);
      count++;
    }
  }
  freeifaddrs(list);
  return count;
}
