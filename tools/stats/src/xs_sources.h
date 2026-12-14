/*
 * XenonStats: the sources of the figures.
 *
 * Each source is plain C behind the same small interface:
 *   xs_<name>_open()   once: take what the source needs (a port, a node)
 *   xs_<name>_sample() each interval: fill the reading, return its state
 *   xs_<name>_close()  release what open took
 * A source that is not on this system says XS_MISSING, and the rest of the
 * program works on. The sources that compute a rate or judge staleness keep
 * that logic in a pure function (xs_<name>_update) that takes the raw values
 * and the time, so it can be tested with fixed values (test/xs_test.c).
 * See DESIGN.md, 3.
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

/* Seconds since some fixed point, with microseconds (gettimeofday). */
double xs_now(void);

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

/* Load averages and uptime. */
typedef struct {
  /* reading */
  xs_status     status;
  int           error;
  unsigned int  load100[3];       /* 1, 5, 15 minutes, times 100, rounded */
  unsigned long uptime_s;         /* now - kern.boottime */
} xs_load;

int       xs_load_open(xs_load *l);
xs_status xs_load_sample(xs_load *l);
void      xs_load_close(xs_load *l);

/* Network: bytes per second on one interface, from the 32-bit if_data counters. */
#define XS_IFNAME 16
typedef struct {
  /* reading */
  xs_status     status;
  int           error;
  char          name[XS_IFNAME];  /* the interface shown ("en3"); empty if none */
  unsigned int  in_bps;           /* bytes per second over the last interval */
  unsigned int  out_bps;
  unsigned int  in_total;         /* the counters as last read (they wrap at 4 GB) */
  unsigned int  out_total;
  /* private */
  char          want[XS_IFNAME];  /* the configured name; empty: the first one up */
  int           have_last;
  unsigned int  last_in;
  unsigned int  last_out;
  double        last_time;
} xs_net;

int       xs_net_open(xs_net *n, const char *name);   /* name may be NULL or "" */
xs_status xs_net_sample(xs_net *n);
/* The pure part: present = the interface was found up; name = its name. */
xs_status xs_net_update(xs_net *n, int present, const char *name,
                        unsigned int in, unsigned int out, double now);
void      xs_net_close(xs_net *n);

/* Disk: the space of "/", and the read and write rates of the disk under it. */
#define XS_DEVNAME 32
typedef struct {
  /* reading: space */
  xs_status     status;
  int           error;
  unsigned int  total_mb;
  unsigned int  free_mb;          /* available to users (f_bavail) */
  unsigned int  used_mb;          /* total - free blocks (f_bfree) */
  /* reading: throughput */
  xs_status     rate_status;
  unsigned int  read_bps;
  unsigned int  write_bps;
  unsigned long long read_total;  /* the driver's counters as last read */
  unsigned long long write_total;
  char          device[XS_DEVNAME];  /* the BSD name of "/" ("disk0s3") */
  /* private */
  mach_port_t   driver;           /* the IOBlockStorageDriver above "/" (0: none) */
  int           have_last;
  unsigned long long last_read;
  unsigned long long last_write;
  double        last_time;
} xs_disk;

int       xs_disk_open(xs_disk *d);
xs_status xs_disk_sample(xs_disk *d);
/* The pure part of the throughput: present = the counters were read. */
xs_status xs_disk_update_rate(xs_disk *d, int present, unsigned long long read,
                              unsigned long long written, double now);
void      xs_disk_close(xs_disk *d);

/* System controller values, as XenonSMC publishes them on its registry node. */
/* Why XS_MISSING: no driver; the driver without the poll (no SMCSensorSeconds); the poll on, no reply published yet. */
enum { XS_SMC_REASON_NONE = 0, XS_SMC_REASON_NO_DRIVER, XS_SMC_REASON_POLL_OFF, XS_SMC_REASON_WAITING };
enum { XS_SMC_CPU = 0, XS_SMC_GPU, XS_SMC_EDRAM, XS_SMC_CHASSIS, XS_SMC_TEMPS };
#define XS_SMC_SECONDS_DEFAULT  10u   /* the driver's default poll */
#define XS_SMC_STALE_FACTOR     3u    /* stale after 3 polls without a reply */

typedef struct {                      /* one read of the node, before judging */
  int           driver;               /* the XenonSMC service exists */
  int           temps;                /* all four temperature keys present */
  unsigned int  centi[XS_SMC_TEMPS];  /* hundredths of a degree Celsius */
  int           have_fan;
  unsigned int  fan_raw;
  int           have_seconds;
  unsigned int  seconds;              /* SMCSensorSeconds */
  int           have_replies;
  unsigned int  replies;              /* SMCSensorReplies */
} xs_smc_raw;

typedef struct {
  /* reading */
  xs_status     status;
  int           error;
  int           reason;               /* why XS_MISSING */
  int           celsius[XS_SMC_TEMPS];/* whole degrees, rounded */
  unsigned int  centi[XS_SMC_TEMPS];  /* as published, hundredths of a degree (0 while missing) */
  int           fan_raw;              /* the byte as it is; -1 if absent */
  unsigned int  poll_seconds;         /* SMCSensorSeconds, or the default */
  unsigned int  reply_age;            /* seconds since SMCSensorReplies last moved */
  /* private */
  mach_port_t   service;              /* the XenonSMC service (0: none) */
  int           have_replies;
  unsigned int  last_replies;
  double        replies_time;
} xs_smc;

int       xs_smc_open(xs_smc *s);
xs_status xs_smc_sample(xs_smc *s);
xs_status xs_smc_update(xs_smc *s, const xs_smc_raw *raw, double now);
void      xs_smc_close(xs_smc *s);

/* The program itself: its processor time since its start. */
typedef struct {
  xs_status     status;
  double        used_s;               /* user + system time */
  double        elapsed_s;
  double        share_percent;        /* of one processor */
  unsigned long samples;              /* ticks taken (filled by the caller) */
  unsigned long changes;              /* menu bar text changes (filled by the caller) */
  double        started;
} xs_self;

int       xs_self_open(xs_self *s);
xs_status xs_self_sample(xs_self *s);

/* All sources together: what the menu bar text and the menu are made from. */
typedef struct {
  xs_cpu   cpu;
  xs_mem   mem;
  xs_load  load;
  xs_net   net;
  xs_disk  disk;
  xs_smc   smc;
  xs_self  self;
} xs_all;

void xs_all_open(xs_all *a, const char *net_name);
void xs_all_close(xs_all *a);

#endif /* XS_SOURCES_H */
