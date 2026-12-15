/*
 * stallbeacon: one state line over UDP every few seconds, so that a stall of the disk path leaves
 * evidence on another computer. Platform thread, 2026-12-15 (the stall of 2026-12-14 on the default
 * profile: the kernel and the network alive, the disk's write path stopped, nothing in any log).
 *
 * For Mac OS X 10.4 (PowerPC). Off Mac OS X it builds with a fake machine layer for the host tests.
 *
 * Three threads, so that one blocked kernel call cannot stop the line:
 *   heartbeat (main)  Mach calls and sendto only: no kernel funnel, no file, no allocation, no stdio.
 *                     One datagram per tick. It reports the two others with their age and their step.
 *   sampler           everything that can block: sysctl (takes the kernel funnel), task ports, the I/O
 *                     registry, stat, /dev/kmem.
 *   probe             a 4 KiB write with fsync (the data path) and, less often, F_FULLFSYNC (the journal
 *                     and the drive's cache).
 * It never forks, never calls syslog and opens no file after its start.
 *
 * Build for the Xbox (on the G5):
 *   gcc -std=gnu99 -O2 -Wall -Werror -arch ppc -isysroot /Developer/SDKs/MacOSX10.4u.sdk \
 *       -mmacosx-version-min=10.4 -o stallbeacon stallbeacon.c -framework IOKit -framework CoreFoundation
 * Build for the host tests:
 *   gcc -std=gnu99 -O2 -Wall -Werror -pthread -o stallbeacon-fake stallbeacon.c
 *
 * The line's fields are described in README.md beside this file.
 */
#ifndef __APPLE__
#define _GNU_SOURCE
#endif
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <errno.h>
#include <signal.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define SB_TAG        "SB1"
#define SB_LINE_MAX   1400          /* one datagram, below any Ethernet fragment limit */
#define SB_SLOW_MAX   900
#define SB_MAXCPU     8
#define SB_NAMES      4
#define SB_KTEXT_MAX  2048
#define SB_KLINES_MAX 8             /* kernel message lines sent per scan, at most */
#define SB_PROBE_SIZE 4096

struct sb_vm    { uint32_t free_p, active_p, inactive_p, wired_p, pageins, pageouts, ticks_total, ticks_busy; };
struct sb_cpu1  { uint32_t total, busy; };
struct sb_procs { int nproc, maxpid, zombies, u_now, u_stuck, unreadable, kthreads, kthreads_u;
                  char names[SB_NAMES][20]; };
struct sb_disk  { uint64_t ops_r, ops_w, errs, retries, wr_ms, rd_ms; };

/* ---- the machine layer (two implementations below) ------------------------------------------- */
static void     m_init_fast(void);
static uint64_t m_mono_ns(void);
static void     m_wait_until_ns(uint64_t t);
static int      m_vm(struct sb_vm *v);
static void     m_facts(int *ncpu, int *hz, uint32_t *boot_sec, int *pagesize);
static void     m_init_slow(const char *disk, int want_kmem, char *note, size_t n);
static int      m_load(uint32_t milli[3]);
static int      m_swap(uint32_t *used_mb, uint32_t *total_mb);
static int      m_cpus(struct sb_cpu1 *c, int max);
static int      m_procs(struct sb_procs *p);
static int      m_disk(struct sb_disk *d);
static int      m_kmem(uint32_t *ext, uint32_t *dec, int max, char *ktext, int kmax, int *klen, int *klost);
static int      m_fsync(int fd, int full);
static void     m_lock_image(int *locked, int *failed);
static void     m_lock_stack(void);

/* ---- shared state: one mutex, held only around copies, never across a call that can block ----- */
static pthread_mutex_t g_mx = PTHREAD_MUTEX_INITIALIZER;
static volatile sig_atomic_t g_stop, g_hold;
static volatile int g_quit;

static struct {
  uint32_t gen; uint64_t done_ns; const char *stage; uint64_t stage_ns; char text[SB_SLOW_MAX];
} g_slow = { 0, 0, "start", 0, "" };

static struct {
  int on, kind_in_flight, err; uint64_t start_ns;
  uint32_t n_fs, n_ff, last_fs_us, last_ff_us; uint64_t done_fs_ns, done_ff_ns;
} g_probe;

static struct {
  const char *dest; int port; uint32_t interval_ms; long max_ticks; int to_stdout, want_kmem;
  const char *probe_path; uint32_t fsync_ms, full_ms; const char *disk; const char *log_path;
  const char *pidfile;
} g_opt = { NULL, 47236, 5000, 0, 0, 0, NULL, 10000, 60000, NULL, "/var/log/system.log", NULL };

static int g_sock = -1;
static struct sockaddr_in g_to;
static uint32_t g_send_errors;

/* ---- small formatter for the heartbeat (no stdio there) ---------------------------------------- */
static char *put_s(char *p, char *e, const char *s) { while (*s && p < e) *p++ = *s++; return p; }
static char *put_u(char *p, char *e, uint64_t v) {
  char t[24]; int i = 0;
  do { t[i++] = (char)('0' + v % 10); v /= 10; } while (v);
  while (i && p < e) *p++ = t[--i];
  return p;
}
/* v in thousandths, printed with `digits` decimals (1 or 3) */
static char *put_frac(char *p, char *e, uint64_t milli, int digits) {
  p = put_u(p, e, milli / 1000);
  if (p < e) *p++ = '.';
  uint32_t f = (uint32_t)(milli % 1000);
  if (digits == 1) { if (p < e) *p++ = (char)('0' + f / 100); return p; }
  if (p < e) *p++ = (char)('0' + f / 100);
  if (p < e) *p++ = (char)('0' + f / 10 % 10);
  if (p < e) *p++ = (char)('0' + f % 10);
  return p;
}
static char *put_kv(char *p, char *e, const char *k, uint64_t v) { p = put_s(p, e, k); return put_u(p, e, v); }

static void emit(const char *line, size_t len) {
  if (g_sock >= 0) {
    if (sendto(g_sock, line, len, 0, (struct sockaddr *)&g_to, sizeof g_to) < 0) g_send_errors++;
  }
  if (g_opt.to_stdout) {
    char out[SB_LINE_MAX + 2];
    if (len > SB_LINE_MAX) len = SB_LINE_MAX;
    memcpy(out, line, len); out[len] = '\n';
    if (write(1, out, len + 1) < 0) g_send_errors++;
  }
}

static void set_stage(const char *s) {
  uint64_t now = m_mono_ns();
  pthread_mutex_lock(&g_mx); g_slow.stage = s; g_slow.stage_ns = now; pthread_mutex_unlock(&g_mx);
}

static void nap_ms(uint32_t ms) {            /* for the two helper threads only */
  uint64_t end = m_mono_ns() + (uint64_t)ms * 1000000ULL;
  while (!g_quit) {
    uint64_t now = m_mono_ns();
    if (now >= end) break;
    uint64_t left = end - now;
    if (left > 200000000ULL) left = 200000000ULL;
    struct timespec ts = { 0, (long)left };
    nanosleep(&ts, NULL);
  }
}

static void block_signals(void) { sigset_t s; sigfillset(&s); pthread_sigmask(SIG_BLOCK, &s, NULL); }

/* ---- sampler ---------------------------------------------------------------------------------- */
static void send_kernel_lines(char *kt, int klen, int klost, uint32_t *kseq) {
  char line[512]; int sent = 0, i = 0;
  if (klost > 0) {
    int n = snprintf(line, sizeof line, SB_TAG " K k=%u lost=%d", (unsigned)(*kseq)++, klost);
    emit(line, (size_t)n);
  }
  while (i < klen && sent < SB_KLINES_MAX) {
    int j = i;
    while (j < klen && kt[j] != '\n') j++;
    int n = snprintf(line, sizeof line, SB_TAG " K k=%u ", (unsigned)(*kseq)++);
    for (int c = i; c < j && n < (int)sizeof line - 1; c++) {
      unsigned char ch = (unsigned char)kt[c];
      line[n++] = (ch >= 32 && ch < 127) ? (char)ch : '?';
    }
    if (j > i) { emit(line, (size_t)n); sent++; }
    i = j + 1;
  }
  if (i < klen) {
    int n = snprintf(line, sizeof line, SB_TAG " K k=%u more=%d", (unsigned)(*kseq)++, klen - i);
    emit(line, (size_t)n);
  }
}

static void addf(char *b, int *n, int size, const char *fmt, ...) __attribute__((format(printf, 4, 5)));
static void addf(char *b, int *n, int size, const char *fmt, ...) {
  if (*n >= size - 1) return;
  va_list ap; va_start(ap, fmt);
  int r = vsnprintf(b + *n, (size_t)(size - *n), fmt, ap);
  va_end(ap);
  if (r > 0) *n += r;
  if (*n > size - 1) *n = size - 1;
}

static void *sampler(void *arg) {
  (void)arg;
  block_signals(); m_lock_stack();
  static char note[160];
  set_stage("init");
  m_init_slow(g_opt.disk, g_opt.want_kmem, note, sizeof note);
  { char line[300]; int n = snprintf(line, sizeof line, SB_TAG " NOTE %s", note); emit(line, (size_t)n); }

  struct sb_cpu1 prev[SB_MAXCPU]; int have_prev = 0; uint32_t kseq = 0;
  static char kt[SB_KTEXT_MAX];
  while (!g_quit) {
    if (g_hold) { set_stage("hold"); nap_ms(1000); continue; }
    char b[SB_SLOW_MAX]; int n = 0;
#define ADD(...) addf(b, &n, (int)sizeof b, __VA_ARGS__)
    set_stage("load");
    uint32_t la[3];
    if (m_load(la) == 0) ADD("load=%u.%02u,%u.%02u,%u.%02u", (unsigned)(la[0] / 1000), (unsigned)(la[0] % 1000 / 10),
                             (unsigned)(la[1] / 1000), (unsigned)(la[1] % 1000 / 10),
                             (unsigned)(la[2] / 1000), (unsigned)(la[2] % 1000 / 10));
    else ADD("load=-");
    set_stage("swap");
    uint32_t su, st;
    if (m_swap(&su, &st) == 0) ADD(" sw=%u/%u", (unsigned)su, (unsigned)st); else ADD(" sw=-");
    set_stage("cpus");
    struct sb_cpu1 cur[SB_MAXCPU]; int nc = m_cpus(cur, SB_MAXCPU);
    if (nc > 0) {
      ADD(" pc=");
      for (int i = 0; i < nc; i++) {
        uint32_t dt = have_prev ? cur[i].total - prev[i].total : 0, db = have_prev ? cur[i].busy - prev[i].busy : 0;
        ADD("%s%u/%u", i ? "," : "", (unsigned)dt, (unsigned)db);
        prev[i] = cur[i];
      }
      have_prev = 1;
    } else ADD(" pc=-");
    set_stage("procs");
    struct sb_procs pr; memset(&pr, 0, sizeof pr);
    if (m_procs(&pr) == 0) {
      ADD(" np=%d mp=%d z=%d u=%d us=%d nr=%d kt=%d/%d un=", pr.nproc, pr.maxpid, pr.zombies, pr.u_now, pr.u_stuck,
          pr.unreadable, pr.kthreads, pr.kthreads_u);
      int any = 0;
      for (int i = 0; i < SB_NAMES; i++) if (pr.names[i][0]) { ADD("%s%s", any ? "," : "", pr.names[i]); any = 1; }
      if (!any) ADD("-");
    } else ADD(" np=-");
    set_stage("disk");
    struct sb_disk dk; memset(&dk, 0, sizeof dk);
    if (m_disk(&dk) == 0) ADD(" dk=%llu/%llu/%llu/%llu/%llu/%llu", (unsigned long long)dk.ops_r, (unsigned long long)dk.ops_w,
                              (unsigned long long)dk.errs, (unsigned long long)dk.retries,
                              (unsigned long long)dk.rd_ms, (unsigned long long)dk.wr_ms);
    else ADD(" dk=-");
    set_stage("stat");
    struct stat sb;
    if (g_opt.log_path && stat(g_opt.log_path, &sb) == 0) ADD(" log=%llu", (unsigned long long)sb.st_size); else ADD(" log=-");
    set_stage("kmem");
    uint32_t ext[SB_MAXCPU], dec[SB_MAXCPU]; int klen = 0, klost = 0;
    int kc = m_kmem(ext, dec, SB_MAXCPU, kt, SB_KTEXT_MAX, &klen, &klost);
    if (kc > 0) { ADD(" ki="); for (int i = 0; i < kc; i++) ADD("%s%u/%u", i ? "," : "", (unsigned)ext[i], (unsigned)dec[i]); }
    else ADD(" ki=-");
    if (klen > 0 || klost > 0) { set_stage("ksend"); send_kernel_lines(kt, klen, klost, &kseq); }
#undef ADD
    b[n] = 0;
    uint64_t now = m_mono_ns();
    pthread_mutex_lock(&g_mx);
    memcpy(g_slow.text, b, (size_t)n + 1); g_slow.gen++; g_slow.done_ns = now;
    g_slow.stage = "idle"; g_slow.stage_ns = now;
    pthread_mutex_unlock(&g_mx);
    nap_ms(g_opt.interval_ms);
  }
  return NULL;
}

/* ---- disk probe -------------------------------------------------------------------------------- */
static void *probe(void *arg) {
  (void)arg;
  block_signals(); m_lock_stack();
  static char blk[SB_PROBE_SIZE];
  int fd = open(g_opt.probe_path, O_WRONLY | O_CREAT | O_TRUNC, 0600);
  if (fd < 0) { pthread_mutex_lock(&g_mx); g_probe.err = errno; g_probe.on = 0; pthread_mutex_unlock(&g_mx); return NULL; }
  uint64_t next_full = m_mono_ns() + (uint64_t)g_opt.full_ms * 1000000ULL; uint32_t count = 0;
  while (!g_quit) {
    if (g_hold) { nap_ms(1000); continue; }
    uint64_t t0 = m_mono_ns();
    int full = g_opt.full_ms && t0 >= next_full;
    if (full) next_full = t0 + (uint64_t)g_opt.full_ms * 1000000ULL;
    pthread_mutex_lock(&g_mx); g_probe.kind_in_flight = full ? 2 : 1; g_probe.start_ns = t0; pthread_mutex_unlock(&g_mx);
    memset(blk, 'a' + (int)(count++ % 26), sizeof blk);
    int r = (pwrite(fd, blk, sizeof blk, 0) == (ssize_t)sizeof blk) ? m_fsync(fd, full) : -1;
    int e = r < 0 ? errno : 0;
    uint64_t t1 = m_mono_ns(); uint32_t us = (uint32_t)((t1 - t0) / 1000ULL);
    pthread_mutex_lock(&g_mx);
    if (full) { g_probe.n_ff++; g_probe.last_ff_us = us; g_probe.done_ff_ns = t1; }
    else      { g_probe.n_fs++; g_probe.last_fs_us = us; g_probe.done_fs_ns = t1; }
    g_probe.kind_in_flight = 0; g_probe.err = e;
    pthread_mutex_unlock(&g_mx);
    nap_ms(g_opt.fsync_ms);
  }
  close(fd);
  pthread_mutex_lock(&g_mx); g_probe.on = 2; pthread_mutex_unlock(&g_mx);   /* 2: ended cleanly */
  return NULL;
}

/* ---- heartbeat --------------------------------------------------------------------------------- */
static char *put_age(char *p, char *e, uint64_t now, uint64_t then) {   /* seconds, one decimal; "-" if never */
  if (!then) return put_s(p, e, "-");
  if (then > now) then = now;          /* the other thread's stamp can be newer than this tick's "now" */
  return put_frac(p, e, (now - then) / 1000000ULL, 1);
}

static size_t build_line(char *line, uint32_t seq, uint64_t start_ns, uint64_t now, uint32_t late_ms,
                         const struct sb_vm *v, int vm_ok, uint32_t d_total, uint32_t d_busy) {
  char *p = line, *e = line + SB_LINE_MAX - 1;
  struct timeval tv; gettimeofday(&tv, NULL);
  p = put_s(p, e, SB_TAG " n="); p = put_u(p, e, seq);
  p = put_s(p, e, " t="); p = put_u(p, e, (uint64_t)tv.tv_sec); if (p < e) *p++ = '.';
  { uint32_t ms = (uint32_t)(tv.tv_usec / 1000);
    if (p < e) *p++ = (char)('0' + ms / 100);
    if (p < e) *p++ = (char)('0' + ms / 10 % 10);
    if (p < e) *p++ = (char)('0' + ms % 10); }
  p = put_kv(p, e, " up=", (now - start_ns) / 1000000000ULL);
  p = put_kv(p, e, " late=", late_ms);
  if (vm_ok) {
    p = put_kv(p, e, " vm=", v->free_p); p = put_kv(p, e, "/", v->active_p);
    p = put_kv(p, e, "/", v->inactive_p); p = put_kv(p, e, "/", v->wired_p);
    p = put_kv(p, e, " pg=", v->pageins); p = put_kv(p, e, "/", v->pageouts);
    p = put_kv(p, e, " ct=", d_total); p = put_kv(p, e, "/", d_busy);
  } else p = put_s(p, e, " vm=- pg=- ct=-");

  pthread_mutex_lock(&g_mx);
  p = put_kv(p, e, " sm=", g_slow.gen); if (p < e) *p++ = ':';
  p = put_age(p, e, now, g_slow.done_ns); if (p < e) *p++ = ':';
  p = put_s(p, e, g_slow.stage); if (p < e) *p++ = ':';
  p = put_age(p, e, now, g_slow.stage_ns);
  if (g_probe.on) {
    uint64_t fl = g_probe.kind_in_flight && now > g_probe.start_ns ? (now - g_probe.start_ns) / 1000000ULL : 0;
    p = put_kv(p, e, " fs=", g_probe.n_fs); if (p < e) *p++ = ':';
    p = put_frac(p, e, g_probe.last_fs_us, 1); if (p < e) *p++ = ':';
    p = put_age(p, e, now, g_probe.done_fs_ns); if (p < e) *p++ = ':';
    p = put_frac(p, e, g_probe.kind_in_flight == 1 ? fl : 0, 1);
    p = put_kv(p, e, " ff=", g_probe.n_ff); if (p < e) *p++ = ':';
    p = put_frac(p, e, g_probe.last_ff_us, 1); if (p < e) *p++ = ':';
    p = put_age(p, e, now, g_probe.done_ff_ns); if (p < e) *p++ = ':';
    p = put_frac(p, e, g_probe.kind_in_flight == 2 ? fl : 0, 1);
    p = put_kv(p, e, " pe=", (uint64_t)g_probe.err);
  } else {
    p = put_s(p, e, " fs=off ff=off"); p = put_kv(p, e, " pe=", (uint64_t)g_probe.err);
  }
  p = put_kv(p, e, " se=", g_send_errors);
  p = put_kv(p, e, " hold=", g_hold ? 1 : 0);
  p = put_s(p, e, " | ");
  p = put_s(p, e, g_slow.text);
  pthread_mutex_unlock(&g_mx);
  return (size_t)(p - line);
}

static void on_signal(int s) {
  if (s == SIGUSR1) g_hold = 1;
  else if (s == SIGUSR2) g_hold = 0;
  else g_stop = s;
}

static uint32_t parse_ms(const char *s) {     /* "5" = seconds, "200ms" = milliseconds */
  char *end; unsigned long v = strtoul(s, &end, 10);
  if (!strcmp(end, "ms")) return (uint32_t)v;
  return (uint32_t)(v * 1000UL);
}

static void usage(void) {
  fprintf(stderr,
    "usage: stallbeacon -d ADDRESS [-p PORT] [-i SECONDS|Nms] [-f PROBEFILE [-F SECONDS] [-J SECONDS]]\n"
    "                   [-D DISK] [-L LOGFILE] [-k] [-P PIDFILE] [-o] [-n TICKS]\n"
    "  -d  numeric IPv4 address of the receiver (no name lookup is ever made); -o alone prints to stdout\n"
    "  -i  the line's period (default 5 s)        -f  probe file: 4 KiB write with fsync every -F (10 s),\n"
    "  -J  F_FULLFSYNC instead every J s (60; 0 = never)   -D  whole disk for the statistics (default: the root's)\n"
    "  -L  a log file whose size is reported (default /var/log/system.log)   -k  read /dev/kmem (Tiger, root)\n"
    "  -n  stop after TICKS lines (tests)   SIGTERM: a last line, then exit   SIGUSR1/SIGUSR2: hold/resume\n");
  exit(2);
}

int main(int argc, char **argv) {
  int c;
  while ((c = getopt(argc, argv, "d:p:i:f:F:J:D:L:kP:on:")) != -1) switch (c) {
    case 'd': g_opt.dest = optarg; break;
    case 'p': g_opt.port = atoi(optarg); break;
    case 'i': g_opt.interval_ms = parse_ms(optarg); break;
    case 'f': g_opt.probe_path = optarg; break;
    case 'F': g_opt.fsync_ms = parse_ms(optarg); break;
    case 'J': g_opt.full_ms = parse_ms(optarg); break;
    case 'D': g_opt.disk = optarg; break;
    case 'L': g_opt.log_path = optarg; break;
    case 'k': g_opt.want_kmem = 1; break;
    case 'P': g_opt.pidfile = optarg; break;
    case 'o': g_opt.to_stdout = 1; break;
    case 'n': g_opt.max_ticks = atol(optarg); break;
    default: usage();
  }
  if (!g_opt.dest && !g_opt.to_stdout) usage();
  if (g_opt.interval_ms < 50 || g_opt.fsync_ms < 50) usage();
  if (g_opt.dest) {
    memset(&g_to, 0, sizeof g_to);
    g_to.sin_family = AF_INET; g_to.sin_port = htons((uint16_t)g_opt.port);
    if (inet_pton(AF_INET, g_opt.dest, &g_to.sin_addr) != 1) { fprintf(stderr, "stallbeacon: -d wants a numeric IPv4 address\n"); return 2; }
    g_sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (g_sock < 0) { perror("stallbeacon: socket"); return 1; }
    fcntl(g_sock, F_SETFL, fcntl(g_sock, F_GETFL, 0) | O_NONBLOCK);     /* a full buffer drops a line, never blocks */
  }
  if (g_opt.pidfile) {
    FILE *f = fopen(g_opt.pidfile, "w");
    if (!f) { perror("stallbeacon: pid file"); return 1; }
    fprintf(f, "%d\n", (int)getpid()); fclose(f);
  }
  struct sigaction sa; memset(&sa, 0, sizeof sa); sa.sa_handler = on_signal; sigemptyset(&sa.sa_mask);
  sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL); sigaction(SIGHUP, &sa, NULL);
  sigaction(SIGUSR1, &sa, NULL); sigaction(SIGUSR2, &sa, NULL);
  signal(SIGPIPE, SIG_IGN);

  m_init_fast();
  int ncpu, hz, pagesize; uint32_t boot; m_facts(&ncpu, &hz, &boot, &pagesize);
  uint64_t start = m_mono_ns();
  g_slow.stage_ns = start;
  g_probe.on = g_opt.probe_path ? 1 : 0;

  pthread_t ts, tp; int have_ts = 0, have_tp = 0;
  sigset_t all, old; sigfillset(&all); pthread_sigmask(SIG_BLOCK, &all, &old);   /* the helpers inherit a full mask */
  if (pthread_create(&ts, NULL, sampler, NULL) == 0) have_ts = 1;
  if (g_opt.probe_path && pthread_create(&tp, NULL, probe, NULL) == 0) have_tp = 1;
  pthread_sigmask(SIG_SETMASK, &old, NULL);

  int locked = 0, lock_failed = 0;
  m_lock_image(&locked, &lock_failed); m_lock_stack();

  static char line[SB_LINE_MAX + 8];
  { int n = snprintf(line, SB_LINE_MAX, SB_TAG " START pid=%d interval_ms=%u ncpu=%d hz=%d page=%d boot=%u probe=%s fsync_ms=%u full_ms=%u"
                     " kmem=%d locked=%d lockfail=%d threads=%d%d", (int)getpid(), (unsigned)g_opt.interval_ms, ncpu, hz, pagesize,
                     (unsigned)boot, g_opt.probe_path ? "on" : "off", (unsigned)g_opt.fsync_ms, (unsigned)g_opt.full_ms,
                     g_opt.want_kmem, locked, lock_failed, have_ts, have_tp);
    emit(line, (size_t)n); }

  struct sb_vm v, pv; int have_pv = 0; memset(&v, 0, sizeof v); memset(&pv, 0, sizeof pv);
  uint32_t seq = 0; uint64_t iv = (uint64_t)g_opt.interval_ms * 1000000ULL, next = start + iv;
  while (!g_stop) {
    m_wait_until_ns(next);
    if (g_stop) break;
    uint64_t now = m_mono_ns();
    if (now < next) continue;                       /* woken early by a signal */
    uint32_t late = (uint32_t)((now - next) / 1000000ULL);
    int ok = m_vm(&v) == 0;
    uint32_t dt = (ok && have_pv) ? v.ticks_total - pv.ticks_total : 0, db = (ok && have_pv) ? v.ticks_busy - pv.ticks_busy : 0;
    if (ok) { pv = v; have_pv = 1; }
    size_t len = build_line(line, seq++, start, now, late, &v, ok, dt, db);
    emit(line, len);
    if (g_opt.max_ticks && (long)seq >= g_opt.max_ticks) break;
    next += iv;
    if (now > next) next = now + iv;                /* after a long stall: no burst of old ticks */
  }

  { int n = snprintf(line, SB_LINE_MAX, SB_TAG " END n=%u reason=%s%d", (unsigned)seq, g_stop ? "signal" : "ticks", (int)g_stop);
    emit(line, (size_t)n); }
  g_quit = 1;
  uint64_t give_up = m_mono_ns() + 2000000000ULL;   /* a helper blocked in the kernel is not waited for */
  int probe_clean = !have_tp;
  while (m_mono_ns() < give_up) {
    pthread_mutex_lock(&g_mx);
    int pdone = !have_tp || g_probe.on != 1;
    pthread_mutex_unlock(&g_mx);
    if (pdone) { probe_clean = 1; break; }
    struct timespec t = { 0, 50000000 }; nanosleep(&t, NULL);
  }
  if (g_opt.probe_path && probe_clean) unlink(g_opt.probe_path);
  if (g_opt.pidfile) unlink(g_opt.pidfile);
  _exit(probe_clean ? 0 : 3);                       /* 3: the probe was still inside a disk call */
}

/* ================================================================================================ */
/* Plain C used by both machine layers and by the tests: the kernel message ring of xnu-792           */
/* (bsd/sys/msgbuf.h: long msg_magic, msg_bufx, msg_bufr; char msg_bufc[4096 - 3 * sizeof(long)]).    */
/* Copies what was written between `last` and `bufx` (the ring wraps at `size`) into out, at most     */
/* `max` bytes (the newest are kept); returns the count and sets *lost to the bytes left out.         */
/* ================================================================================================ */
#define SB_MSG_MAGIC 0x063061
#define SB_MSG_BSIZE (4096 - 12)
int sb_ring_new(const char *ring, int size, int last, int bufx, char *out, int max, int *lost) {
  *lost = 0;
  if (size <= 0 || last < 0 || last >= size || bufx < 0 || bufx >= size) return -1;
  int n = bufx >= last ? bufx - last : size - last + bufx;
  int skip = n > max ? n - max : 0;
  *lost = skip;
  int pos = (last + skip) % size, k = 0;
  for (int i = skip; i < n; i++) { out[k++] = ring[pos]; pos = pos + 1 == size ? 0 : pos + 1; }
  return k;
}

#ifdef __APPLE__
/* ================================================================================================ */
/* Mac OS X 10.4                                                                                      */
/* ================================================================================================ */
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/mach_error.h>
#include <mach-o/loader.h>
#include <mach-o/dyld.h>
#include <sys/sysctl.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <nlist.h>
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOBSD.h>

static host_t g_host;
static mach_timebase_info_data_t g_tb;
static io_registry_entry_t g_drv;
static int g_kfd = -1, g_ncpu = 1, g_klast = -1;
static uint32_t g_msgbuf_addr, g_ppt_addr;

static void m_init_fast(void) { g_host = mach_host_self(); mach_timebase_info(&g_tb); }

/* a * b / c without overflow of the product (a time base value times 10^9 passes 64 bits within days) */
static uint64_t mul_div(uint64_t a, uint32_t b, uint32_t c) { return (a / c) * b + (a % c) * b / c; }

static uint64_t m_mono_ns(void) { return mul_div(mach_absolute_time(), g_tb.numer, g_tb.denom); }

static void m_wait_until_ns(uint64_t t) { mach_wait_until(mul_div(t, g_tb.denom, g_tb.numer)); }

static int m_vm(struct sb_vm *v) {
  vm_statistics_data_t vs; mach_msg_type_number_t c = HOST_VM_INFO_COUNT;
  if (host_statistics(g_host, HOST_VM_INFO, (host_info_t)&vs, &c) != KERN_SUCCESS) return -1;
  host_cpu_load_info_data_t cl; c = HOST_CPU_LOAD_INFO_COUNT;
  if (host_statistics(g_host, HOST_CPU_LOAD_INFO, (host_info_t)&cl, &c) != KERN_SUCCESS) return -1;
  v->free_p = vs.free_count; v->active_p = vs.active_count; v->inactive_p = vs.inactive_count; v->wired_p = vs.wire_count;
  v->pageins = vs.pageins; v->pageouts = vs.pageouts;
  v->ticks_busy = cl.cpu_ticks[CPU_STATE_USER] + cl.cpu_ticks[CPU_STATE_SYSTEM] + cl.cpu_ticks[CPU_STATE_NICE];
  v->ticks_total = v->ticks_busy + cl.cpu_ticks[CPU_STATE_IDLE];
  return 0;
}

static void m_facts(int *ncpu, int *hz, uint32_t *boot_sec, int *pagesize) {
  size_t n = sizeof *ncpu; *ncpu = 1; sysctlbyname("hw.ncpu", ncpu, &n, NULL, 0);
  g_ncpu = *ncpu;
  *hz = (int)sysconf(_SC_CLK_TCK); *pagesize = getpagesize();
  struct timeval bt; n = sizeof bt; int mib[2] = { CTL_KERN, KERN_BOOTTIME };
  *boot_sec = sysctl(mib, 2, &bt, &n, NULL, 0) == 0 ? (uint32_t)bt.tv_sec : 0;
}

static int kread(uint32_t addr, void *buf, size_t len) {
  return pread(g_kfd, buf, len, (off_t)addr) == (ssize_t)len ? 0 : -1;
}

static void m_init_slow(const char *disk, int want_kmem, char *note, size_t n) {
  char name[32] = "", dnote[64] = "disk=none", knote[80] = "kmem=off";
  if (disk) strlcpy(name, disk, sizeof name);
  else {
    struct statfs sf;
    if (statfs("/", &sf) == 0 && !strncmp(sf.f_mntfromname, "/dev/disk", 9)) {     /* /dev/disk2s10 -> disk2 */
      strlcpy(name, sf.f_mntfromname + 5, sizeof name);
      char *s = name + 4; while (*s >= '0' && *s <= '9') s++;
      *s = 0;
    }
  }
  if (name[0]) {
    mach_port_t mp; io_service_t media = 0;
    if (IOMasterPort(MACH_PORT_NULL, &mp) == KERN_SUCCESS) {
      CFMutableDictionaryRef m = IOBSDNameMatching(mp, 0, name);
      if (m) media = IOServiceGetMatchingService(mp, m);
    }
    if (media) {
      if (IORegistryEntryGetParentEntry(media, kIOServicePlane, &g_drv) == KERN_SUCCESS && IOObjectConformsTo(g_drv, "IOBlockStorageDriver"))
        snprintf(dnote, sizeof dnote, "disk=%s", name);
      else { g_drv = 0; snprintf(dnote, sizeof dnote, "disk=%s:no-driver", name); }
      IOObjectRelease(media);
    } else snprintf(dnote, sizeof dnote, "disk=%s:not-found", name);
  }
  if (want_kmem) {
    struct nlist nl[3]; memset(nl, 0, sizeof nl);
    /* the name is the structure's first member in every SDK (n_name in 10.4u's <nlist.h>, n_un.n_name later) */
    *(char **)(void *)&nl[0] = (char *)"_msgbufp"; *(char **)(void *)&nl[1] = (char *)"_PerProcTable";
    uint32_t p = 0, hdr[3];
    nlist("/mach_kernel", nl);                        /* a symbol that is not found keeps the value 0 */
    if (!nl[0].n_value && !nl[1].n_value) snprintf(knote, sizeof knote, "kmem=no-symbols");
    else if ((g_kfd = open("/dev/kmem", O_RDONLY)) < 0) snprintf(knote, sizeof knote, "kmem=open-errno%d", errno);
    else {                                            /* the two parts stand alone: one can work without the other */
      const char *msg = "no-symbol", *irq = "no-symbol";
      if (nl[0].n_value) {
        if (kread((uint32_t)nl[0].n_value, &p, 4) || !p || kread(p, hdr, sizeof hdr)) msg = "read-failed";
        else if (hdr[0] != SB_MSG_MAGIC || hdr[1] >= SB_MSG_BSIZE) msg = "bad-magic";
        else { g_msgbuf_addr = p; g_klast = (int)hdr[1]; msg = "on"; }
      }
      if (nl[1].n_value) {
        uint32_t pp = 0, w = 0;
        if (kread((uint32_t)nl[1].n_value + 0x0C, &pp, 4) || !pp || kread(pp + 0x824, &w, 4)) irq = "read-failed";
        else { g_ppt_addr = (uint32_t)nl[1].n_value; irq = "on"; }
      }
      snprintf(knote, sizeof knote, "kmem=msg:%s,irq:%s", msg, irq);
      if (!g_msgbuf_addr && !g_ppt_addr) { close(g_kfd); g_kfd = -1; }
    }
  }
  snprintf(note, n, "%s %s", dnote, knote);
}

static int m_load(uint32_t milli[3]) {
  double la[3];
  if (getloadavg(la, 3) != 3) return -1;
  for (int i = 0; i < 3; i++) milli[i] = (uint32_t)(la[i] * 1000.0);
  return 0;
}

static int m_swap(uint32_t *used_mb, uint32_t *total_mb) {
  struct xsw_usage x; size_t n = sizeof x;
  int mib[2] = { CTL_VM, VM_SWAPUSAGE };            /* xnu-792 knows this one by number only: by name it is not found */
  if (sysctl(mib, 2, &x, &n, NULL, 0) != 0) {
    n = sizeof x;
    if (sysctlbyname("vm.swapusage", &x, &n, NULL, 0) != 0) return -1;
  }
  *used_mb = (uint32_t)(x.xsu_used >> 20); *total_mb = (uint32_t)(x.xsu_total >> 20);
  return 0;
}

static int m_cpus(struct sb_cpu1 *c, int max) {
  natural_t n = 0; processor_info_array_t info; mach_msg_type_number_t cnt = 0;
  if (host_processor_info(g_host, PROCESSOR_CPU_LOAD_INFO, &n, &info, &cnt) != KERN_SUCCESS) return -1;
  processor_cpu_load_info_t li = (processor_cpu_load_info_t)info;
  int k = (int)n < max ? (int)n : max;
  for (int i = 0; i < k; i++) {
    c[i].busy = li[i].cpu_ticks[CPU_STATE_USER] + li[i].cpu_ticks[CPU_STATE_SYSTEM] + li[i].cpu_ticks[CPU_STATE_NICE];
    c[i].total = c[i].busy + li[i].cpu_ticks[CPU_STATE_IDLE];
  }
  vm_deallocate(mach_task_self(), (vm_address_t)info, cnt * sizeof(integer_t));
  return k;
}

#define SB_MAXPROC 512
#define SB_UTABLE  64
static int m_procs(struct sb_procs *out) {
  static struct kinfo_proc kp[SB_MAXPROC];
  static int prev_u[SB_UTABLE], prev_n;
  int cur_u[SB_UTABLE], cur_n = 0, named = 0;
  int mib[3] = { CTL_KERN, KERN_PROC, KERN_PROC_ALL }; size_t len = sizeof kp;
  if (sysctl(mib, 3, kp, &len, NULL, 0) < 0 && errno != ENOMEM) return -1;
  int n = (int)(len / sizeof kp[0]); pid_t self = getpid(); mach_port_t me = mach_task_self();
  char stuck_names[SB_NAMES][20], now_names[SB_NAMES][20]; int ns = 0, nn = 0;
  out->nproc = n;
  for (int i = 0; i < n; i++) {
    pid_t pid = kp[i].kp_proc.p_pid;
    if (pid > out->maxpid) out->maxpid = pid;
    if (kp[i].kp_proc.p_stat == SZOMB) { out->zombies++; continue; }
    if (pid == self) continue;
    task_t task;
    if (task_for_pid(me, pid, &task) != KERN_SUCCESS) { out->unreadable++; continue; }
    thread_act_array_t list; mach_msg_type_number_t cnt = 0; int is_u = 0;
    if (task_threads(task, &list, &cnt) == KERN_SUCCESS) {
      for (mach_msg_type_number_t j = 0; j < cnt; j++) {
        struct thread_basic_info bi; mach_msg_type_number_t ic = THREAD_BASIC_INFO_COUNT;
        if (thread_info(list[j], THREAD_BASIC_INFO, (thread_info_t)&bi, &ic) == KERN_SUCCESS) {
          int u = bi.run_state == TH_STATE_UNINTERRUPTIBLE;
          if (pid == 0) { out->kthreads++; out->kthreads_u += u; } else if (u) is_u = 1;
        }
        mach_port_deallocate(me, list[j]);
      }
      vm_deallocate(me, (vm_address_t)list, cnt * sizeof(thread_act_t));
    } else out->unreadable++;
    mach_port_deallocate(me, task);
    if (!is_u) continue;
    out->u_now++;
    int was = 0;
    for (int k = 0; k < prev_n; k++) if (prev_u[k] == pid) was = 1;
    if (cur_n < SB_UTABLE) cur_u[cur_n++] = pid;
    char nm[20]; int k = 0;
    for (const char *s = kp[i].kp_proc.p_comm; *s && k < 16; s++)
      nm[k++] = ((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || *s == '.' || *s == '-') ? *s : '_';
    nm[k] = 0;
    if (was) { out->u_stuck++; if (ns < SB_NAMES) strlcpy(stuck_names[ns++], nm, 20); }
    else if (nn < SB_NAMES) strlcpy(now_names[nn++], nm, 20);
  }
  for (int i = 0; i < ns && named < SB_NAMES; i++) snprintf(out->names[named++], 20, "%s!", stuck_names[i]);   /* "!": two scans running */
  for (int i = 0; i < nn && named < SB_NAMES; i++) strlcpy(out->names[named++], now_names[i], 20);
  memcpy(prev_u, cur_u, sizeof cur_u); prev_n = cur_n;
  return 0;
}

static uint64_t dnum(CFDictionaryRef d, CFStringRef key) {
  CFTypeRef v = CFDictionaryGetValue(d, key); int64_t x = 0;
  if (v && CFGetTypeID(v) == CFNumberGetTypeID()) CFNumberGetValue((CFNumberRef)v, kCFNumberSInt64Type, &x);
  return (uint64_t)x;
}

static int m_disk(struct sb_disk *d) {
  if (!g_drv) return -1;
  CFTypeRef st = IORegistryEntryCreateCFProperty(g_drv, CFSTR("Statistics"), kCFAllocatorDefault, 0);
  if (!st) return -1;
  int ok = CFGetTypeID(st) == CFDictionaryGetTypeID();
  if (ok) {
    CFDictionaryRef s = (CFDictionaryRef)st;
    d->ops_r = dnum(s, CFSTR("Operations (Read)")); d->ops_w = dnum(s, CFSTR("Operations (Write)"));
    d->errs = dnum(s, CFSTR("Errors (Read)")) + dnum(s, CFSTR("Errors (Write)"));
    d->retries = dnum(s, CFSTR("Retries (Read)")) + dnum(s, CFSTR("Retries (Write)"));
    d->rd_ms = dnum(s, CFSTR("Total Time (Read)")) / 1000000ULL; d->wr_ms = dnum(s, CFSTR("Total Time (Write)")) / 1000000ULL;
  }
  CFRelease(st);
  return ok ? 0 : -1;
}

/* Per-processor external-interrupt and decrementer counts (per_proc hwCtr, osfmk/ppc/exception.h:    */
/* PerProcTable entries of 16 bytes with the per_proc's address at +0x0C; hwExternals at +0x814 and   */
/* hwDecrementers at +0x824, as tools/host/xbox-common.sh reads them) and the kernel's message ring.  */
static int m_kmem(uint32_t *ext, uint32_t *dec, int max, char *ktext, int kmax, int *klen, int *klost) {
  *klen = 0; *klost = 0;
  if (g_kfd < 0) return 0;
  int k = g_ppt_addr ? (g_ncpu < max ? g_ncpu : max) : 0, got = 0;
  for (int i = 0; i < k; i++) {
    uint32_t pp = 0; ext[i] = dec[i] = 0;
    if (kread(g_ppt_addr + 16 * (uint32_t)i + 0x0C, &pp, 4) || !pp) break;
    if (kread(pp + 0x814, &ext[i], 4) || kread(pp + 0x824, &dec[i], 4)) break;
    got++;
  }
  static struct { uint32_t magic, bufx, bufr; char c[SB_MSG_BSIZE]; } mb;
  if (g_msgbuf_addr && kread(g_msgbuf_addr, &mb, sizeof mb) == 0 && mb.magic == SB_MSG_MAGIC && mb.bufx < SB_MSG_BSIZE) {
    if ((int)mb.bufx != g_klast) {
      int n = sb_ring_new(mb.c, SB_MSG_BSIZE, g_klast, (int)mb.bufx, ktext, kmax, klost);
      if (n > 0) *klen = n;
      g_klast = (int)mb.bufx;
    }
  }
  return got;
}

static int m_fsync(int fd, int full) { return full ? fcntl(fd, F_FULLFSYNC, 0) : fsync(fd); }

static void lock_range(void *addr, size_t len, int *locked, int *failed) {
  uintptr_t pg = (uintptr_t)getpagesize(), a = (uintptr_t)addr & ~(pg - 1), e = ((uintptr_t)addr + len + pg - 1) & ~(pg - 1);
  if (mlock((void *)a, e - a) == 0) (*locked)++; else (*failed)++;
}

/* The program's own text and data, and the pages of the few library routines the heartbeat calls. */
static void m_lock_image(int *locked, int *failed) {
  const struct mach_header *mh = _dyld_get_image_header(0);
  intptr_t slide = _dyld_get_image_vmaddr_slide(0);
  const struct load_command *lc = (const struct load_command *)(mh + 1);
  for (uint32_t i = 0; mh && i < mh->ncmds; i++) {
    if (lc->cmd == LC_SEGMENT) {
      const struct segment_command *sg = (const struct segment_command *)lc;
      if (sg->vmsize && strcmp(sg->segname, "__PAGEZERO") && strcmp(sg->segname, "__LINKEDIT"))
        lock_range((void *)(sg->vmaddr + slide), sg->vmsize, locked, failed);
    }
    lc = (const struct load_command *)((const char *)lc + lc->cmdsize);
  }
  void *fn[] = { (void *)sendto, (void *)mach_wait_until, (void *)host_statistics, (void *)mach_absolute_time,
                 (void *)gettimeofday, (void *)pthread_mutex_lock, (void *)pthread_mutex_unlock, (void *)mach_msg };
  for (unsigned i = 0; i < sizeof fn / sizeof fn[0]; i++) lock_range(fn[i], 1024, locked, failed);
}

static void m_lock_stack(void) {
  char here[1]; int a = 0, b = 0; size_t pg = (size_t)getpagesize();
  lock_range(here - 6 * pg, 8 * pg, &a, &b);                          /* the stack grows down: mostly below */
}

#else
/* ================================================================================================ */
/* The fake machine for the host tests. SB_FAKE holds "name=T,..." with T in seconds since the start:  */
/*   fsync_block=T  the probe's fsync never returns from T on      procs_block=T  the process scan    */
/*   never returns from T on        cpu_stop=T  processor 1 takes no clock tick from T on              */
/*   mem_drop=T  free and inactive pages fall towards zero from T on      disk_stop=T  the disk's      */
/*   write count stops from T on    kmsg=T  two kernel lines appear at T                               */
/* ================================================================================================ */
#include <time.h>

static uint64_t f_start;
static double f_at(const char *name) {
  const char *s = getenv("SB_FAKE"); size_t n = strlen(name);
  while (s && *s) {
    if (!strncmp(s, name, n) && s[n] == '=') return atof(s + n + 1);
    s = strchr(s, ','); if (s) s++;
  }
  return -1.0;
}
static uint64_t m_mono_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000000ULL + (uint64_t)t.tv_nsec; }
static double f_t(void) { return (double)(m_mono_ns() - f_start) / 1e9; }
static int f_on(const char *name) { double a = f_at(name); return a >= 0 && f_t() >= a; }
static void f_block(void) { for (;;) pause(); }

static void m_init_fast(void) { f_start = m_mono_ns(); }
static void m_wait_until_ns(uint64_t t) {
  uint64_t now = m_mono_ns(); if (t <= now) return;
  struct timespec ts = { (time_t)((t - now) / 1000000000ULL), (long)((t - now) % 1000000000ULL) }; nanosleep(&ts, NULL);
}
static uint32_t f_ticks(int cpu) {       /* 100 ticks a second for each of three processors */
  double t = f_t(), stop = f_at("cpu_stop");
  if (cpu == 1 && stop >= 0 && t > stop) t = stop;
  return (uint32_t)(t * 100.0);
}
static int m_vm(struct sb_vm *v) {
  double t = f_t(), d = f_at("mem_drop"); uint32_t fr = 22000, in = 19000;
  if (d >= 0 && t >= d) { double k = (t - d) * 4000.0; fr = k > 21900 ? 100 : (uint32_t)(22000 - k); in = k > 18800 ? 200 : (uint32_t)(19000 - k); }
  v->free_p = fr; v->active_p = 19500; v->inactive_p = in; v->wired_p = 9000;
  v->pageins = 1000 + (uint32_t)t; v->pageouts = (d >= 0 && t >= d) ? (uint32_t)((t - d) * 500) : 0;
  v->ticks_total = f_ticks(0) + f_ticks(1) + f_ticks(2); v->ticks_busy = v->ticks_total / 20;
  return 0;
}
static void m_facts(int *ncpu, int *hz, uint32_t *boot_sec, int *pagesize) { *ncpu = 3; *hz = 100; *boot_sec = 1765783033u; *pagesize = 4096; }
static void m_init_slow(const char *disk, int want_kmem, char *note, size_t n) { snprintf(note, n, "disk=%s kmem=%s fake=1", disk ? disk : "disk2", want_kmem ? "on" : "off"); }
static int m_load(uint32_t milli[3]) { milli[0] = 120; milli[1] = 200; milli[2] = 150; return 0; }
static int m_swap(uint32_t *used_mb, uint32_t *total_mb) { *used_mb = 6; *total_mb = 64; return 0; }
static int m_cpus(struct sb_cpu1 *c, int max) { (void)max; for (int i = 0; i < 3; i++) { c[i].total = f_ticks(i); c[i].busy = c[i].total / 20; } return 3; }
static int m_procs(struct sb_procs *p) {
  if (f_on("procs_block")) f_block();
  p->nproc = 58; p->maxpid = 4321 + (int)f_t(); p->kthreads = 65; p->kthreads_u = 7;
  if (f_on("fsync_block")) { p->u_now = 2; p->u_stuck = f_t() > f_at("fsync_block") + 1.0 ? 2 : 0;
    snprintf(p->names[0], 20, "%s", p->u_stuck ? "syslogd!" : "syslogd"); snprintf(p->names[1], 20, "%s", p->u_stuck ? "update!" : "update"); }
  return 0;
}
static int m_disk(struct sb_disk *d) {
  double t = f_t(), s = f_at("disk_stop"); if (s < 0) s = f_at("fsync_block");
  double tw = (s >= 0 && t > s) ? s : t;
  d->ops_r = 3476755 + (uint64_t)(t * 2); d->ops_w = 2191278 + (uint64_t)(tw * 10); d->errs = 0; d->retries = 0; d->rd_ms = 3824842; d->wr_ms = 3125714 + (uint64_t)(tw * 9);
  return 0;
}
static int m_kmem(uint32_t *ext, uint32_t *dec, int max, char *ktext, int kmax, int *klen, int *klost) {
  static int done; (void)max; *klen = 0; *klost = 0;
  if (!g_opt.want_kmem) return 0;
  for (int i = 0; i < 3; i++) { dec[i] = f_ticks(i); ext[i] = i == 0 ? (uint32_t)(f_t() * 40) : 0; }
  if (!done && f_on("kmsg")) { done = 1; *klen = snprintf(ktext, (size_t)kmax, "jnl: disk2s10: do_jnl_io: strategy err 0x5\nUSB: fake line two\n"); }
  return 3;
}
static int m_fsync(int fd, int full) { (void)full; if (f_on("fsync_block")) f_block(); return fsync(fd); }
static void m_lock_image(int *locked, int *failed) { *locked = 0; *failed = 0; }
static void m_lock_stack(void) { }
#endif
