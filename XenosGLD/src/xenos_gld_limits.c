/*
 * xenos_gld_limits.c: see xenos_gld_limits.h.
 */
#if defined(__linux__)
#define _GNU_SOURCE                     /* O_NOFOLLOW on this computer's tests */
#endif
#include "xenos_gld_limits.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

const char *xenos_limits_name(XenosLimitsReason reason) {
  static const char *names[XL_REASONS] = {"ok", "no limits file", "a wrong line", "no start left", "cannot write the file",
                                          "off switch", "an unsafe file"};
  return (unsigned)reason < XL_REASONS ? names[reason] : "?";
}

static int number(const char **at, uint32_t *value) {
  const char *p = *at;
  uint32_t v = 0;
  int digits = 0;
  while (*p == ' ') p++;
  while (*p >= '0' && *p <= '9') {
    if (v > 214748364u) return 0;
    v = v * 10 + (uint32_t)(*p - '0');
    if (v > 0x7fffffffu) return 0;
    p++;
    digits++;
  }
  if (!digits || digits > 10) return 0;
  *value = v;
  *at = p;
  return 1;
}

int xenos_limits_parse(const char *text, XenosLimits *limits) {
  static const char *modes[4] = {"refuse", "check", "show", "direct"};   /* direct: B-03 */
  XenosLimits l;
  const char *at = text;
  int i;
  l.mode = -1;
  for (i = 0; i < 4; i++)
    if (!strncmp(at, modes[i], strlen(modes[i])) && at[strlen(modes[i])] == ' ') { l.mode = i; at += strlen(modes[i]); }
  if (l.mode < 0) return 0;
  if (!number(&at, &l.updates) || !number(&at, &l.pixels) || !number(&at, &l.starts)) return 0;
  l.paced = l.cache = l.lazy = l.priv = l.shrink = l.pictures = l.alphazero = l.texlog = l.doubles = l.stagetime = l.reuse = l.quick = l.filter = l.frac = l.warp = l.layers = l.whole = l.shear = 0;
  if (l.mode == 3 && !strncmp(at, " paced", 6)) { l.paced = 1; at += 6; }
  if (l.mode == 3 && !strncmp(at, " cache", 6)) { l.cache = 1; at += 6; }
  if (l.mode == 3 && !strncmp(at, " lazy", 5)) { l.lazy = 1; at += 5; }
  if (l.mode == 3 && !strncmp(at, " private", 8)) { l.priv = 1; at += 8; }
  if (l.mode >= 1 && !strncmp(at, " shrink", 7)) { l.shrink = 1; at += 7; }
  if (l.mode >= 1 && !strncmp(at, " pictures", 9)) { l.pictures = 1; at += 9; }
  if (l.mode >= 1 && !strncmp(at, " alphazero", 10)) { l.alphazero = 1; at += 10; }
  if (l.mode == 3 && !strncmp(at, " texlog", 7)) { l.texlog = 1; at += 7; }
  if (l.mode == 3 && !strncmp(at, " doubles", 8)) { l.doubles = 1; at += 8; }
  if (l.mode == 3 && !strncmp(at, " stagetime", 10)) { l.stagetime = 1; at += 10; }
  if (l.mode == 3 && !strncmp(at, " reuse", 6)) { l.reuse = 1; at += 6; }
  if (l.mode == 3 && !strncmp(at, " quick", 6)) { l.quick = 1; at += 6; }
  if (l.mode == 3 && !strncmp(at, " filter", 7)) { l.filter = 1; at += 7; }
  if (l.mode == 3 && !strncmp(at, " frac", 5)) { l.frac = 1; at += 5; }
  if (l.mode == 3 && !strncmp(at, " warp", 5)) { l.warp = 1; at += 5; }
  if (l.mode == 3 && !strncmp(at, " layers", 7)) { l.layers = 1; at += 7; }
  if (l.mode == 3 && !strncmp(at, " whole", 6)) { l.whole = 1; at += 6; }
  if (l.mode == 3 && l.warp && !strncmp(at, " shear", 6)) { l.shear = 1; at += 6; }
  if (*at == '\n') at++;
  if (*at != 0) return 0;
  *limits = l;
  return 1;
}

XenosLimitsReason xenos_limits_take(const char *path, XenosLimits *limits) {
  static const char *modes[4] = {"refuse", "check", "show", "direct"};
  char text[128], next[160], fresh[1100];
  XenosLimits l;
  ssize_t got;
  int file, length;
  file = open(path, O_RDONLY | O_NOFOLLOW);
  if (file < 0) return XL_NO_FILE;
  got = read(file, text, sizeof text - 1);
  close(file);
  if (got <= 0 || got >= (ssize_t)sizeof text - 1) return XL_FORM;
  text[got] = 0;
  if (!xenos_limits_parse(text, &l)) return XL_FORM;
  if (l.starts == 0) return XL_NO_STARTS;
  length = snprintf(next, sizeof next, "%s %u %u %u%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s\n", modes[l.mode], (unsigned)l.updates, (unsigned)l.pixels, (unsigned)(l.starts - 1),
                    l.paced ? " paced" : "", l.cache ? " cache" : "", l.lazy ? " lazy" : "", l.priv ? " private" : "", l.shrink ? " shrink" : "",
                    l.pictures ? " pictures" : "", l.alphazero ? " alphazero" : "",
                    l.texlog ? " texlog" : "", l.doubles ? " doubles" : "", l.stagetime ? " stagetime" : "", l.reuse ? " reuse" : "",
                    l.quick ? " quick" : "", l.filter ? " filter" : "", l.frac ? " frac" : "", l.warp ? " warp" : "", l.layers ? " layers" : "", l.whole ? " whole" : "", l.shear ? " shear" : "");
  if (snprintf(fresh, sizeof fresh, "%s.new", path) >= (int)sizeof fresh) return XL_WRITE;
  unlink(fresh);
  file = open(fresh, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
  if (file < 0) return XL_WRITE;
  if (write(file, next, (size_t)length) != length || fsync(file) != 0) { close(file); unlink(fresh); return XL_WRITE; }
  close(file);
  if (rename(fresh, path) != 0) { unlink(fresh); return XL_WRITE; }
  *limits = l;
  return XL_OK;
}

/* Writes text as path's new contents: a new file renamed over the old one. */
static int writeAnew(const char *path, const char *text, int length) {
  char fresh[1100];
  int file;
  if (snprintf(fresh, sizeof fresh, "%s.new", path) >= (int)sizeof fresh) return 0;
  unlink(fresh);
  file = open(fresh, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0600);
  if (file < 0) return 0;
  if (write(file, text, (size_t)length) != length || fsync(file) != 0) { close(file); unlink(fresh); return 0; }
  close(file);
  if (rename(fresh, path) != 0) { unlink(fresh); return 0; }
  return 1;
}

XenosLimitsReason xenos_limits_take_conf(const char *confPath, const char *offPath, const char *countPath, unsigned owner,
                                         unsigned long boot, XenosLimits *limits) {
  char text[128], next[64];
  XenosLimits l;
  struct stat st;
  ssize_t got;
  unsigned long countBoot;
  unsigned used = 0;
  int file, length;
  if (lstat(offPath, &st) == 0) return XL_OFF;
  if (lstat(confPath, &st) != 0) return XL_NO_FILE;
  if (!S_ISREG(st.st_mode) || st.st_uid != (uid_t)owner || (st.st_mode & (S_IWGRP | S_IWOTH))) return XL_UNSAFE;
  file = open(confPath, O_RDONLY | O_NOFOLLOW);
  if (file < 0) return XL_NO_FILE;
  got = read(file, text, sizeof text - 1);
  close(file);
  if (got <= 0 || got >= (ssize_t)sizeof text - 1) return XL_FORM;
  text[got] = 0;
  if (!xenos_limits_parse(text, &l) || l.starts == 0) return XL_FORM;
  file = open(countPath, O_RDONLY | O_NOFOLLOW);
  if (file >= 0) {
    got = read(file, text, sizeof text - 1);
    close(file);
    if (got > 0 && got < (ssize_t)sizeof text - 1) {
      text[got] = 0;
      /* r11: within XL_SAME_BOOT seconds it is this boot, and its first BOOT is kept (no drift over many starts) */
      if (sscanf(text, "%lu %u", &countBoot, &used) != 2 ||
          (countBoot > boot ? countBoot - boot : boot - countBoot) > (unsigned long)XL_SAME_BOOT) used = 0;
      else boot = countBoot;
    }
  }
  if (used >= l.starts) return XL_NO_STARTS;
  length = snprintf(next, sizeof next, "%lu %u\n", boot, used + 1);
  if (length <= 0 || length >= (int)sizeof next || !writeAnew(countPath, next, length)) return XL_WRITE;
  l.starts -= used + 1;
  *limits = l;
  return XL_OK;
}
