/*
 * test-limits: the limits file of the WindowServer build (xenos_gld_limits.c, GPU plan step 4.3, g3-0).
 *   gcc -std=c99 -Wall -I XenosGLD/src -o test-limits XenosGLD/test/test-limits.c XenosGLD/src/xenos_gld_limits.c
 */
#define _POSIX_C_SOURCE 200809L
#include "xenos_gld_limits.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static unsigned checks, failures;
static void expect(int ok, const char *what, const char *detail) {
  checks++;
  if (!ok && failures++ < 25) printf("FAIL: %s (%s)\n", what, detail);
}
static char path[256];
static void put(const char *text) {
  FILE *f = fopen(path, "w");
  fputs(text, f);
  fclose(f);
}
static void contents(char *out, size_t size) {
  FILE *f = fopen(path, "r");
  size_t n = f ? fread(out, 1, size - 1, f) : 0;
  out[n] = 0;
  if (f) fclose(f);
}

int main(int argc, char **argv) {
  static const char *good[] = {"refuse 0 0 1", "check 20 32768 1\n", "show 2147483647 2147483647 2147483647", "check 0 0 0"};
  static const char *bad[] = {"", "\n", "check", "check 20 32768", "check 20 32768 1 1", "check  20 32768 1x", "Check 20 32768 1", "check 20 -1 1", "check 20 32768 2147483648",
                              "check 20 32768 99999999999", "show20 1 1 1", "refuses 1 1 1", "check 20 32768 1\n\n", "check 20 32768 1 ", "check 20 3 2768 1", "check 0x10 1 1", "\ncheck 1 1 1", "check\t1 1 1", "re fuse 1 1 1",
                              "check 4294967296 1 1", "check 00000000001 1 1", "check 1 \t1 1", "show20 1 1", " 1 1 1", "1 1 1"};
  const char *dir = argc > 1 ? argv[1] : "/tmp";
  XenosLimits l, marker;
  char text[400];
  unsigned i;
  snprintf(path, sizeof path, "%s/xenos-limits-test.%d", dir, (int)getpid());
  for (i = 0; i < sizeof good / sizeof *good; i++) expect(xenos_limits_parse(good[i], &l), "a good line is refused", good[i]);
  expect(xenos_limits_parse("check 20 32768 3", &l) && l.mode == 1 && l.updates == 20 && l.pixels == 32768 && l.starts == 3, "the values", "check");
  expect(xenos_limits_parse("refuse 1 2 3", &l) && l.mode == 0 && xenos_limits_parse("show 4 5 6\n", &l) && l.mode == 2 && l.starts == 6, "modes", "");
  /* B-09: " paced" after direct only */
  expect(xenos_limits_parse("direct 1 2 3 paced\n", &l) && l.mode == 3 && l.starts == 3 && l.paced == 1, "direct paced", "");
  expect(xenos_limits_parse("direct 1 2 3", &l) && l.mode == 3 && l.paced == 0 && l.cache == 0, "direct without pace", "");
  expect(xenos_limits_parse("direct 1 2 3 cache", &l) && l.paced == 0 && l.cache == 1, "direct cache", "");
  expect(xenos_limits_parse("direct 1 2 3 paced cache\n", &l) && l.paced == 1 && l.cache == 1, "direct paced cache", "");
  /* b06: " lazy" last, after direct only */
  expect(xenos_limits_parse("direct 1 2 3 paced cache lazy\n", &l) && l.paced == 1 && l.cache == 1 && l.lazy == 1, "direct paced cache lazy", "");
  expect(xenos_limits_parse("direct 1 2 3 lazy", &l) && l.paced == 0 && l.cache == 0 && l.lazy == 1, "direct lazy", "");
  expect(xenos_limits_parse("direct 1 2 3 paced cache", &l) && l.lazy == 0, "direct without lazy", "");
  /* B-04: " shrink" last, after check, show or direct */
  expect(xenos_limits_parse("direct 1 2 3 paced cache lazy shrink\n", &l) && l.lazy == 1 && l.shrink == 1, "direct paced cache lazy shrink", "");
  expect(xenos_limits_parse("check 1 2 3 shrink", &l) && l.mode == 1 && l.shrink == 1, "check shrink", "");
  expect(xenos_limits_parse("show 1 2 3 shrink\n", &l) && l.mode == 2 && l.shrink == 1, "show shrink", "");
  expect(xenos_limits_parse("direct 1 2 3 cache", &l) && l.shrink == 0 && l.pictures == 0, "direct without shrink", "");
  /* B-05: " pictures" last, after check, show or direct */
  expect(xenos_limits_parse("direct 1 2 3 paced cache lazy shrink pictures\n", &l) && l.shrink == 1 && l.pictures == 1 && l.priv == 0, "everything", "");
  /* b14: " private" after lazy, before shrink, after direct only */
  expect(xenos_limits_parse("direct 1 2 3 paced cache lazy private shrink pictures\n", &l) && l.lazy == 1 && l.priv == 1 && l.shrink == 1,
         "everything with private", "");
  expect(xenos_limits_parse("direct 1 2 3 paced private", &l) && l.priv == 1 && l.lazy == 0, "direct paced private", "");
  {
    static const char *badPrivate[] = {"check 1 2 3 private", "show 1 2 3 private", "direct 1 2 3 private lazy", "direct 1 2 3 private paced",
                                       "direct 1 2 3 shrink private", "direct 1 2 3 private private", "direct 1 2 3 privatex"};
    unsigned k;
    for (k = 0; k < sizeof badPrivate / sizeof *badPrivate; k++) expect(!xenos_limits_parse(badPrivate[k], &l), "a wrong private line is taken", badPrivate[k]);
  }
  expect(xenos_limits_parse("show 1 2 3 pictures", &l) && l.mode == 2 && l.pictures == 1 && l.shrink == 0, "show pictures", "");
  {
    static const char *badPictures[] = {"refuse 1 2 3 pictures", "direct 1 2 3 pictures shrink", "direct 1 2 3 pictures lazy", "show 1 2 3 picture",
                                        "show 1 2 3 pictures pictures", "show 1 2 3 picturesx", "show 1 2 3 pictures "};
    for (i = 0; i < sizeof badPictures / sizeof *badPictures; i++) expect(!xenos_limits_parse(badPictures[i], &l), "a wrong pictures line is taken", badPictures[i]);
  }
  {
    static const char *badShrink[] = {"refuse 1 2 3 shrink", "direct 1 2 3 shrink lazy", "direct 1 2 3 shrink paced", "direct 1 2 3 shrink shrink",
                                      "direct 1 2 3 shrinkx", "direct 1 2 3 shrink ", "check 1 2 3  shrink", "check 1 2 3 shrink cache"};
    for (i = 0; i < sizeof badShrink / sizeof *badShrink; i++) expect(!xenos_limits_parse(badShrink[i], &l), "a wrong shrink line is taken", badShrink[i]);
  }
  {
    static const char *badLazy[] = {"check 1 2 3 lazy", "show 1 2 3 lazy", "direct 1 2 3 lazy paced", "direct 1 2 3 lazy cache",
                                    "direct 1 2 3 lazy lazy", "direct 1 2 3 lazyx", "direct 1 2 3 lazy ", "direct 1 2 3  lazy"};
    for (i = 0; i < sizeof badLazy / sizeof *badLazy; i++) expect(!xenos_limits_parse(badLazy[i], &l), "a wrong lazy line is taken", badLazy[i]);
  }
  {
    static const char *badPace[] = {"check 1 2 3 paced", "show 1 2 3 paced", "direct 1 2 3 paced ", "direct 1 2 3 pace", "direct 1 2 3  paced",
                                    "direct 1 2 3 pacedx", "direct 1 2 paced", "direct 1 2 3 paced\n\n",
                                    "direct 1 2 3 cache paced", "direct 1 2 3 cache cache", "direct 1 2 3 paced paced", "check 1 2 3 cache",
                                    "show 1 2 3 cache", "direct 1 2 3 cachex", "direct 1 2 3 paced  cache"};
    for (i = 0; i < sizeof badPace / sizeof *badPace; i++) expect(!xenos_limits_parse(badPace[i], &l), "a wrong paced line is taken", badPace[i]);
  }
  for (i = 0; i < sizeof bad / sizeof *bad; i++) {
    put("direct 9 8 2 paced\n");
  expect(xenos_limits_take(path, &l) == XL_OK && l.mode == 3 && l.paced == 1 && l.starts == 2, "paced start", "");
  contents(text, sizeof text);
  expect(!strcmp(text, "direct 9 8 1 paced\n"), "the paced file after it", text);
  put("direct 9 8 2 paced cache\n");
  expect(xenos_limits_take(path, &l) == XL_OK && l.paced == 1 && l.cache == 1 && l.starts == 2, "paced cache start", "");
  contents(text, sizeof text);
  expect(!strcmp(text, "direct 9 8 1 paced cache\n"), "the paced cache file after it", text);
  put("direct 9 8 2 cache\n");
  expect(xenos_limits_take(path, &l) == XL_OK && l.paced == 0 && l.cache == 1, "cache start", "");
  contents(text, sizeof text);
  expect(!strcmp(text, "direct 9 8 1 cache\n"), "the cache file after it", text);
  put("direct 9 8 2 cache lazy\n");
  expect(xenos_limits_take(path, &l) == XL_OK && l.paced == 0 && l.cache == 1 && l.lazy == 1, "cache lazy start", "");
  contents(text, sizeof text);
  expect(!strcmp(text, "direct 9 8 1 cache lazy\n"), "the cache lazy file after it", text);
  put("direct 9 8 2 paced lazy private\n");
  expect(xenos_limits_take(path, &l) == XL_OK && l.paced == 1 && l.lazy == 1 && l.priv == 1, "paced lazy private start", "");
  contents(text, sizeof text);
  expect(!strcmp(text, "direct 9 8 1 paced lazy private\n"), "the private file after it", text);
  /* decision 16, route 1: " alphazero" last, after check, show or direct */
  expect(xenos_limits_parse("direct 1 2 3 paced cache lazy private pictures alphazero\n", &l) && l.alphazero == 1 && l.pictures == 1 &&
         l.priv == 1, "direct ... pictures alphazero", "");
  expect(xenos_limits_parse("direct 1 2 3 paced cache lazy private pictures", &l) && l.alphazero == 0, "without alphazero", "");
  {
    static const char *badZero[] = {"refuse 1 2 3 alphazero", "direct 1 2 3 alphazero pictures", "direct 1 2 3 alphazero alphazero",
                                    "direct 1 2 3 alphazer", "direct 1 2 3 alphazerox", "direct 1 2 3 alphazero "};
    unsigned j;
    for (j = 0; j < sizeof badZero / sizeof *badZero; j++) expect(!xenos_limits_parse(badZero[j], &l), "a wrong alphazero line is taken", badZero[j]);
  }
  expect(xenos_limits_parse("direct 1 2 3 cache pictures alphazero texlog", &l) && l.texlog == 1 && l.alphazero == 1, "texlog last", "");
  expect(xenos_limits_parse("direct 1 2 3 cache texlog", &l) && l.texlog == 1 && l.alphazero == 0, "texlog alone", "");
  expect(!xenos_limits_parse("show 1 2 3 texlog", &l) && !xenos_limits_parse("direct 1 2 3 texlog alphazero", &l) &&
         !xenos_limits_parse("direct 1 2 3 texlogx", &l), "a wrong texlog line is taken", "");
  expect(xenos_limits_parse("direct 1 2 3 cache pictures alphazero texlog doubles", &l) && l.doubles == 1 && l.texlog == 1, "doubles last", "");
  expect(!xenos_limits_parse("show 1 2 3 doubles", &l) && !xenos_limits_parse("direct 1 2 3 doubles texlog", &l), "a wrong doubles line is taken", "");
  expect(xenos_limits_parse("direct 1 2 3 cache texlog doubles stagetime", &l) && l.stagetime == 1 && l.doubles == 1, "stagetime last", "");
  expect(xenos_limits_parse("direct 1 2 3 cache", &l) && l.stagetime == 0, "stagetime off by default", "");
  expect(!xenos_limits_parse("show 1 2 3 stagetime", &l) && !xenos_limits_parse("direct 1 2 3 stagetime doubles", &l), "a wrong stagetime line is taken", "");
  expect(xenos_limits_parse("direct 1 2 3 paced cache lazy private pictures alphazero texlog stagetime reuse quick", &l) && l.reuse == 1 &&
         l.quick == 1 && l.stagetime == 1, "quick last", "");
  expect(xenos_limits_parse("direct 1 2 3 cache lazy reuse", &l) && l.quick == 0 && l.reuse == 1, "quick off by default", "");
  expect(!xenos_limits_parse("show 1 2 3 quick", &l) && !xenos_limits_parse("direct 1 2 3 quick reuse", &l), "a wrong quick line is taken", "");
  /* r11: "filter" and "frac", direct only, after quick, in this order */
  expect(xenos_limits_parse("direct 2147483647 2073600 3 paced cache lazy private pictures alphazero reuse quick filter frac", &l) &&
         l.filter == 1 && l.frac == 1 && l.quick == 1 && l.pixels == 2073600, "r11: filter and frac last", "");
  expect(xenos_limits_parse("direct 1 2 3 frac", &l) && l.frac == 1 && l.filter == 0, "r11: frac alone", "");
  expect(xenos_limits_parse("direct 1 2 3 filter", &l) && l.frac == 0 && l.filter == 1, "r11: filter alone", "");
  expect(xenos_limits_parse("direct 1 2 3 cache lazy reuse quick", &l) && l.filter == 0 && l.frac == 0, "r11: off by default", "");
  /* r12: "warp", direct only, after frac */
  expect(xenos_limits_parse("direct 2147483647 2073600 3 paced cache lazy private pictures alphazero reuse quick filter frac warp", &l) &&
         l.warp == 1 && l.frac == 1 && l.filter == 1, "r12: warp last", "");
  expect(xenos_limits_parse("direct 1 2 3 filter warp", &l) && l.warp == 1 && l.frac == 0, "r12: warp without frac", "");
  expect(xenos_limits_parse("direct 1 2 3 filter frac", &l) && l.warp == 0, "r12: off by default", "");
  expect(!xenos_limits_parse("direct 1 2 3 warp filter", &l), "r12: warp before filter refused", "");
  expect(!xenos_limits_parse("show 1 2 3 warp", &l), "r12: warp outside direct refused", "");
  /* r14: "layers", direct only, last */
  expect(xenos_limits_parse("direct 2147483647 2073600 3 paced cache lazy private pictures alphazero texlog stagetime reuse quick filter frac warp layers", &l) &&
         l.layers == 1 && l.warp == 1 && l.texlog == 1, "r14: layers last", "");
  expect(xenos_limits_parse("direct 1 2 3 layers", &l) && l.layers == 1, "r14: layers alone", "");
  expect(xenos_limits_parse("direct 1 2 3 warp", &l) && l.layers == 0, "r14: off by default", "");
  expect(!xenos_limits_parse("direct 1 2 3 layers warp", &l), "r14: layers before warp refused", "");
  /* r15: "whole", direct only, after layers */
  expect(xenos_limits_parse("direct 2147483647 2073600 3 paced cache lazy private pictures alphazero reuse quick filter frac warp layers whole", &l) &&
         l.whole == 1 && l.layers == 1 && l.warp == 1, "r15: whole last", "");
  expect(xenos_limits_parse("direct 1 2 3 whole", &l) && l.whole == 1 && l.layers == 0, "r15: whole alone", "");
  expect(xenos_limits_parse("direct 1 2 3 layers", &l) && l.whole == 0, "r15: off by default", "");
  expect(!xenos_limits_parse("direct 1 2 3 whole layers", &l), "r15: whole before layers refused", "");
  expect(!xenos_limits_parse("software 1 2 3 whole", &l), "r15: whole direct only", "");
  /* r16: "shear", after whole, needs warp */
  expect(xenos_limits_parse("direct 2147483647 2073600 3 paced cache lazy private pictures alphazero texlog reuse quick filter frac warp layers shear", &l) &&
         l.shear == 1 && l.whole == 0 && l.warp == 1, "r16: shear last", "");
  expect(xenos_limits_parse("direct 1 2 3 warp layers whole shear", &l) && l.shear == 1 && l.whole == 1, "r16: after whole", "");
  expect(!xenos_limits_parse("direct 1 2 3 shear", &l), "r16: shear without warp refused", "");
  expect(xenos_limits_parse("direct 1 2 3 warp", &l) && l.shear == 0, "r16: off by default", "");
  expect(!xenos_limits_parse("show 1 2 3 layers", &l), "r14: layers outside direct refused", "");
  expect(!xenos_limits_parse("direct 1 2 3 frac filter", &l) && !xenos_limits_parse("show 1 2 3 filter", &l) &&
         !xenos_limits_parse("check 1 2 3 frac", &l) && !xenos_limits_parse("direct 1 2 3 filter quick", &l) &&
         !xenos_limits_parse("direct 1 2 3 filterfrac", &l) && !xenos_limits_parse("direct 1 2 3 frac frac", &l),
         "r11: a wrong filter or frac line is taken", "");
  put("direct 9 8 2 cache pictures alphazero\n");
  expect(xenos_limits_take(path, &l) == XL_OK && l.alphazero == 1 && l.pictures == 1, "alphazero start", "");
  {
    char back[200];
    const int f = open(path, O_RDONLY);
    const ssize_t got = f >= 0 ? read(f, back, sizeof back - 1) : -1;
    if (f >= 0) close(f);
    back[got > 0 ? got : 0] = 0;
    expect(!strcmp(back, "direct 9 8 1 cache pictures alphazero\n"), "alphazero written back", back);
  }
  put("direct 2147483647 300000 2 paced cache lazy private pictures alphazero texlog stagetime reuse quick\n");
  expect(xenos_limits_take(path, &l) == XL_OK && l.quick == 1 && l.reuse == 1 && l.pixels == 300000, "quick start", "");
  {
    char back[200];
    const int f = open(path, O_RDONLY);
    const ssize_t got = f >= 0 ? read(f, back, sizeof back - 1) : -1;
    if (f >= 0) close(f);
    back[got > 0 ? got : 0] = 0;
    expect(!strcmp(back, "direct 2147483647 300000 1 paced cache lazy private pictures alphazero texlog stagetime reuse quick\n"),
           "quick written back", back);
  }
  put("direct 9 8 2 lazy shrink pictures\n");
  expect(xenos_limits_take(path, &l) == XL_OK && l.lazy == 1 && l.shrink == 1 && l.pictures == 1, "lazy shrink pictures start", "");
  contents(text, sizeof text);
  expect(!strcmp(text, "direct 9 8 1 lazy shrink pictures\n"), "the lazy shrink pictures file after it", text);
  put("check 9 8 2 shrink\n");
  expect(xenos_limits_take(path, &l) == XL_OK && l.mode == 1 && l.shrink == 1 && l.lazy == 0, "check shrink start", "");
  contents(text, sizeof text);
  expect(!strcmp(text, "check 9 8 1 shrink\n"), "the check shrink file after it", text);
  memset(&l, 0x5a, sizeof l);
    marker = l;
    expect(!xenos_limits_parse(bad[i], &l) && !memcmp(&l, &marker, sizeof l), "a wrong line is taken", bad[i]);
  }
  unlink(path);
  expect(xenos_limits_take(path, &l) == XL_NO_FILE, "no file", "");
  put("check 20 32768 2\n");
  memset(&l, 0, sizeof l);
  expect(xenos_limits_take(path, &l) == XL_OK && l.mode == 1 && l.updates == 20 && l.starts == 2, "the first start", "");
  contents(text, sizeof text);
  expect(!strcmp(text, "check 20 32768 1\n"), "the file after it", text);
  expect(xenos_limits_take(path, &l) == XL_OK && l.starts == 1, "the second start", "");
  contents(text, sizeof text);
  expect(!strcmp(text, "check 20 32768 0\n"), "the file after the second", text);
  memset(&l, 0x5a, sizeof l);
  marker = l;
  expect(xenos_limits_take(path, &l) == XL_NO_STARTS && !memcmp(&l, &marker, sizeof l), "no start left", "");
  contents(text, sizeof text);
  expect(!strcmp(text, "check 20 32768 0\n"), "no start: the file is unchanged", text);
  put("check 20 32768\n");
  expect(xenos_limits_take(path, &l) == XL_FORM, "a wrong file", "");
  {
    char big[300];
    memset(big, 'x', sizeof big - 1);
    big[sizeof big - 1] = 0;
    put(big);
    expect(xenos_limits_take(path, &l) == XL_FORM, "a long file", "");
  }
  put("");
  expect(xenos_limits_take(path, &l) == XL_FORM, "an empty file", "");
  {                                      /* a link is not followed */
    char other[300];
    snprintf(other, sizeof other, "%s.target", path);
    unlink(path);
    put("x");
    rename(path, other);
    put("check 1 1 1\n");
    rename(path, other);
    expect(symlink(other, path) == 0, "a link", "");
    expect(xenos_limits_take(path, &l) == XL_NO_FILE, "a link is followed", "");
    unlink(path);
    unlink(other);
  }
  if (getuid() != 0) {                   /* a directory that cannot be written: the start is not used */
    char d2[300];
    snprintf(d2, sizeof d2, "%s.dir", path);
    mkdir(d2, 0700);
    snprintf(text, sizeof text, "%s/limit", d2);
    {
      FILE *f = fopen(text, "w");
      fputs("show 5 5 1\n", f);
      fclose(f);
    }
    chmod(d2, 0500);
    expect(xenos_limits_take(text, &l) == XL_WRITE, "a file that cannot be written anew", "");
    chmod(d2, 0700);
    {
      FILE *f = fopen(text, "r");
      char got[64] = {0};
      if (f) { fread(got, 1, sizeof got - 1, f); fclose(f); }
      expect(!strcmp(got, "show 5 5 1\n"), "the file is unchanged after a failed write", got);
    }
    unlink(text);
    rmdir(d2);
  }
  {                                      /* C-05: the permanent configuration, the crash guard and the off switch */
    char conf[300], off[300], count[300], c2[300];
    const unsigned me = (unsigned)getuid();
    const char *line = "direct 2147483647 480000 3 paced cache lazy private pictures alphazero reuse quick\n";
    FILE *f;
    snprintf(conf, sizeof conf, "%s.conf", path);
    snprintf(off, sizeof off, "%s.off", path);
    snprintf(count, sizeof count, "%s.starts", path);
    unlink(conf); unlink(off); unlink(count);
    expect(xenos_limits_take_conf(conf, off, count, me, 1000, &l) == XL_NO_FILE, "conf: no file", "");
    expect(access(count, F_OK) != 0, "conf: no file writes no count", "");
    f = fopen(conf, "w"); fputs(line, f); fclose(f); chmod(conf, 0644);
    memset(&l, 0, sizeof l);
    expect(xenos_limits_take_conf(conf, off, count, me, 1000, &l) == XL_OK && l.mode == 3 && l.pixels == 480000 &&
           l.reuse == 1 && l.quick == 1 && l.texlog == 0 && l.starts == 2, "conf: the first start of a boot", "");
    expect(xenos_limits_take_conf(conf, off, count, me, 1000, &l) == XL_OK && l.starts == 1, "conf: the second start", "");
    expect(xenos_limits_take_conf(conf, off, count, me, 1000, &l) == XL_OK && l.starts == 0, "conf: the third start", "");
    marker = l;
    expect(xenos_limits_take_conf(conf, off, count, me, 1000, &l) == XL_NO_STARTS && !memcmp(&l, &marker, sizeof l),
           "conf: the fourth start of the same boot is refused", "");
    {
      FILE *g = fopen(count, "r");
      char got[64] = {0};
      if (g) { fread(got, 1, sizeof got - 1, g); fclose(g); }
      expect(!strcmp(got, "1000 3\n"), "conf: the count after three starts", got);
    }
    expect(xenos_limits_take_conf(conf, off, count, me, 2000, &l) == XL_OK && l.starts == 2, "conf: a new boot starts again", "");
    {
      FILE *g = fopen(conf, "r");
      char got[160] = {0};
      if (g) { fread(got, 1, sizeof got - 1, g); fclose(g); }
      expect(!strcmp(got, line), "conf: the configuration is never written", got);
    }
    f = fopen(count, "w"); fputs("garbage", f); fclose(f);
    expect(xenos_limits_take_conf(conf, off, count, me, 2000, &l) == XL_OK && l.starts == 2, "conf: an unreadable count is 0", "");
    f = fopen(count, "w"); fputs("2000 4000000000\n", f); fclose(f);
    expect(xenos_limits_take_conf(conf, off, count, me, 2000, &l) == XL_NO_STARTS, "conf: a huge count refuses", "");
    /* r11: kern.boottime moved by 1 s after the first WindowServer start (2026-12-12): within XL_SAME_BOOT seconds it is the same
       boot, and the file keeps its first BOOT */
    {
      static const struct { unsigned long boot; int result; unsigned starts; const char *after; } steps[] = {
        { 5001, XL_OK, 1, "5000 2\n" }, { 5060, XL_OK, 0, "5000 3\n" }, { 4941, XL_NO_STARTS, 0, "5000 3\n" },
        { 5040, XL_NO_STARTS, 0, "5000 3\n" }, { 5061, XL_OK, 2, "5061 1\n" }, { 5000, XL_OK, 2, "5000 1\n" },
        { 4999, XL_OK, 1, "5000 2\n" }
      };
      f = fopen(count, "w"); fputs("5000 1\n", f); fclose(f);
      for (i = 0; i < sizeof steps / sizeof steps[0]; i++) {
        FILE *g;
        char got[64] = {0};
        XenosLimitsReason r = xenos_limits_take_conf(conf, off, count, me, steps[i].boot, &l);
        g = fopen(count, "r");
        if (g) { fread(got, 1, sizeof got - 1, g); fclose(g); }
        expect((int)r == steps[i].result && (r != XL_OK || l.starts == steps[i].starts) && !strcmp(got, steps[i].after),
               "conf r11: the same boot within 60 s", got);
      }
    }
    unlink(count);
    f = fopen(off, "w"); fclose(f);
    expect(xenos_limits_take_conf(conf, off, count, me, 3000, &l) == XL_OFF, "conf: the off switch", "");
    expect(access(count, F_OK) != 0, "conf: the off switch writes no count", "");
    unlink(off);
    expect(mkdir(off, 0700) == 0 && xenos_limits_take_conf(conf, off, count, me, 3000, &l) == XL_OFF, "conf: an off directory", "");
    rmdir(off);
    f = fopen(off, "w"); fclose(f);
    unlink(conf);
    expect(xenos_limits_take_conf(conf, off, count, me, 3000, &l) == XL_OFF, "conf: the off switch without a configuration", "");
    unlink(off);
    f = fopen(conf, "w"); fputs(line, f); fclose(f);
    chmod(conf, 0664);
    expect(xenos_limits_take_conf(conf, off, count, me, 3000, &l) == XL_UNSAFE, "conf: group-writable is unsafe", "");
    chmod(conf, 0646);
    expect(xenos_limits_take_conf(conf, off, count, me, 3000, &l) == XL_UNSAFE, "conf: world-writable is unsafe", "");
    chmod(conf, 0644);
    expect(xenos_limits_take_conf(conf, off, count, me + 1, 3000, &l) == XL_UNSAFE, "conf: another owner is unsafe", "");
    snprintf(c2, sizeof c2, "%s.conf2", path);
    unlink(c2);
    expect(symlink(conf, c2) == 0 && xenos_limits_take_conf(c2, off, count, me, 3000, &l) == XL_UNSAFE, "conf: a link is unsafe", "");
    unlink(c2);
    expect(access(count, F_OK) != 0, "conf: unsafe files write no count", "");
    f = fopen(conf, "w"); fputs("direct 1 1 0\n", f); fclose(f); chmod(conf, 0644);
    expect(xenos_limits_take_conf(conf, off, count, me, 3000, &l) == XL_FORM, "conf: zero starts per boot is a wrong line", "");
    f = fopen(conf, "w"); fputs("direct 1 1 2 quick paced\n", f); fclose(f);
    expect(xenos_limits_take_conf(conf, off, count, me, 3000, &l) == XL_FORM, "conf: a wrong line", "");
    for (i = 0; i < sizeof bad / sizeof bad[0]; i++) {
      f = fopen(conf, "w"); fputs(bad[i], f); fclose(f);
      expect(xenos_limits_take_conf(conf, off, count, me, 3000, &l) != XL_OK, "conf: a bad line taken", bad[i]);
    }
    expect(access(count, F_OK) != 0, "conf: wrong lines write no count", "");
    unlink(conf); unlink(count);
  }
  for (i = 0; i < XL_REASONS; i++) expect(xenos_limits_name((XenosLimitsReason)i)[0] != '?', "a reason without a name", "");
  expect(xenos_limits_name((XenosLimitsReason)99)[0] == '?', "an unknown reason", "");
  unlink(path);
  printf("test-limits: %s (%u checks, %u failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
