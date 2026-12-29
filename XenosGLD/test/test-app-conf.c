/*
 * test-app-conf: the pure parts of the app variant's hooks (xenos_app_conf.c): the configuration's lines, and the copy of a
 * resolved picture into a drawable (every pixel from its own word, rows top or bottom, row bytes wider than the picture,
 * nothing outside the picture written), over the sizes the bands plan.
 *   gcc -std=gnu99 -Wall -Wextra -I XenosGLD/src -I libxenos -o test-app-conf XenosGLD/test/test-app-conf.c \
 *     XenosGLD/src/xenos_app_conf.c libxenos/xenos_bands.c libxenos/xenos_band_tests.c (and their objects)
 */
#include "xenos_gld_app_gpu.h"
#include "xenos_band_tests.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned long checks, failures;
static unsigned gMatchTried, gMatchFound;   /* r46 */
static void expect(int ok, const char *what, long a, long b) {
  checks++;
  if (!ok && failures++ < 20) printf("FAIL: %s (%ld, %ld)\n", what, a, b);
}

static void conf(const char *text, const char *program, XenosAppConfReason want, const char *what) {
  XenosAppConf c;
  XenosAppConfReason got = xenos_app_conf_parse(text, program, &c);
  expect(got == want, what, (long)got, (long)want);
}

int main(void) {
  const char *P = "/Users/Shared/gl-check";
  XenosAppConf c;
  conf("", P, XAC_NO_ROWS, "empty: no rows line");
  conf("rows top\n", P, XAC_NOT_NAMED, "no program line");
  conf("program /Users/Shared/gl-check\n", P, XAC_NO_ROWS, "no rows line");
  conf("program /Users/Shared/gl-check\nrows top\n", P, XAC_OK, "named, rows top");
  conf("program /Users/Shared/gl-cube\nrows top\n", P, XAC_NOT_NAMED, "another program");
  conf("program /Users/Shared/gl-check-old\nrows top\n", P, XAC_NOT_NAMED, "a longer name is another program");
  conf("program gl-check\nrows top\n", P, XAC_BAD_LINE, "a relative path");
  conf("program /Users/Shared/gl-check extra\nrows top\n", P, XAC_BAD_LINE, "a third word");
  /* r33: a quoted path with spaces */
  conf("program \"/Applications/Quake 3/Quake3.app/Contents/MacOS/Quake3\"\nrows top\n", "/Applications/Quake 3/Quake3.app/Contents/MacOS/Quake3",
       XAC_OK, "a quoted path with a space");
  conf("program \"/Applications/Quake 3/Quake3.app/Contents/MacOS/Quake3\"  \nrows top\n", "/Applications/Quake 3/Quake3.app/Contents/MacOS/Quake3",
       XAC_OK, "spaces after the quote");
  conf("program \"/Applications/Quake 3/Quake3\"\nrows top\n", "/Applications/Quake 3/Quake3.app/Contents/MacOS/Quake3", XAC_NOT_NAMED,
       "a quoted path of another program");
  conf("program \"/Applications/Quake 3/Quake3\nrows top\n", P, XAC_BAD_LINE, "no closing quote");
  conf("program \"/Applications/Quake 3/Quake3\" x\nrows top\n", P, XAC_BAD_LINE, "a word after the quote");
  conf("program \"Quake 3/Quake3\"\nrows top\n", P, XAC_BAD_LINE, "a quoted relative path");
  conf("program \"/Users/Shared/gl-check\"\nrows top\n", P, XAC_OK, "a quoted path without spaces");
  conf("program /Users/Shared/gl-check\nrows middle\n", P, XAC_BAD_LINE, "rows middle");
  conf("program /Users/Shared/gl-check\nrows top\ndepth on\n", P, XAC_DEPTH, "depth on refused");
  conf("program /Users/Shared/gl-check\nrows top\ndepth off\n", P, XAC_OK, "depth off");
  {   /* r20 */
    XenosAppConf c;
    expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ndepth shadow\n", P, &c) == XAC_OK && c.depthShadow == 1,
           "depth shadow", (long)c.depthShadow, 1);
    expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ndepth gpu\n", P, &c) == XAC_OK && c.depthGpu == 1 && c.depthShadow == 0,
           "r46: depth gpu", (long)c.depthGpu, 1);
    expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ndepth gpu\ndepth shadow\n", P, &c) == XAC_OK && c.depthGpu == 0 &&
           c.depthShadow == 1, "r46: depth shadow after gpu", (long)c.depthGpu, 0);
    expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.depthGpu == 0, "r46: no depth gpu by default",
           (long)c.depthGpu, 0);
    expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ndepth shadow\ndepth off\n", P, &c) == XAC_OK && c.depthShadow == 0,
           "depth off after shadow", (long)c.depthShadow, 0);
    expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.depthShadow == 0,
           "no depth line: no shadow", (long)c.depthShadow, 0);
  }
  conf("program /Users/Shared/gl-check\nrows top\nenter 0\n", P, XAC_BAD_LINE, "enter 0");
  conf("program /Users/Shared/gl-check\nrows top\nenter -1\n", P, XAC_BAD_LINE, "enter -1");
  conf("program /Users/Shared/gl-check\nrows top\nenter 9x\n", P, XAC_BAD_LINE, "enter 9x");
  conf("program /Users/Shared/gl-check\nrows top\nspeed 3\n", P, XAC_BAD_LINE, "an unknown word");
  conf("# a comment\n\n  program /Users/Shared/gl-check   # mine\nrows bottom\n", P, XAC_OK, "comments and blanks");
  conf("program /Users/Shared/gl-check\nrows top", NULL, XAC_NOT_NAMED, "no program name known");
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ntextures on\n", P, &c) == XAC_OK && c.textures == 1,
         "A1b: textures on", (long)c.textures, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.textures == 0, "A1b: textures off by default",
         (long)c.textures, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nnearest -16\n", P, &c) == XAC_OK && c.nearest == -16,
         "A1b: nearest -16", (long)c.nearest, -16);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.zscale == 1,
         "r25: zscale 1 by default", (long)c.zscale, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nzscale 1073741824\n", P, &c) == XAC_OK &&
         c.zscale == 1073741824u, "r25: zscale 2^30 (queue 112: number() stopped at 1000000)", (long)c.zscale, 1073741824L);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nzscale 4294967295\n", P, &c) == XAC_OK &&
         c.zscale == 4294967295u, "r25: zscale at its top", (long)(c.zscale >> 1), 2147483647L);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nzscale 0\n", P, &c) == XAC_BAD_LINE,
         "r25: zscale 0 is a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nzscale 4294967296\n", P, &c) == XAC_BAD_LINE,
         "r25: zscale above 32 bits is a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.homogeneous == 0,
         "r28: homogeneous off by default", (long)c.homogeneous, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nhomogeneous on\n", P, &c) == XAC_OK &&
         c.homogeneous == 1, "r28: homogeneous on", (long)c.homogeneous, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nhomogeneous yes\n", P, &c) == XAC_BAD_LINE,
         "r28: homogeneous yes is a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.depthFree == 0,
         "r53e: depthfree off by default", (long)c.depthFree, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ndepthfree on\n", P, &c) == XAC_OK && c.depthFree == 1,
         "r53e: depthfree on", (long)c.depthFree, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ndepthfree yes\n", P, &c) == XAC_BAD_LINE,
         "r53e: depthfree yes is a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.inflight == 1,
         "r56: inflight 1 by default", (long)c.inflight, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ninflight 2\n", P, &c) == XAC_OK && c.inflight == 2,
         "r56: inflight 2", (long)c.inflight, 2);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ninflight 3\n", P, &c) == XAC_BAD_LINE,
         "r56: inflight 3 is a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.probe == 0,
         "r56c: probe 0 by default", (long)c.probe, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nprobe 4\n", P, &c) == XAC_OK && c.probe == 4,
         "r56c: probe 4", (long)c.probe, 4);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nprobe 8\n", P, &c) == XAC_OK && c.probe == 8,
         "r56c: probe 8", (long)c.probe, 8);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nprobe 9\n", P, &c) == XAC_BAD_LINE,
         "r56c: probe 9 is a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nprobe 10\n", P, &c) == XAC_BAD_LINE,
         "r56c: probe 10 is a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nprobe on\n", P, &c) == XAC_BAD_LINE,
         "r56c: probe on is a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.times == 0,
         "r40: times off by default", (long)c.times, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ntimes on\n", P, &c) == XAC_OK && c.times == 1,
         "r40: times on", (long)c.times, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ntimes 1\n", P, &c) == XAC_BAD_LINE && c.badLine == 3,
         "r40: times 1 is a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.hideWindow == 0,
         "r47a: hide none by default", (long)c.hideWindow, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nhide window\n", P, &c) == XAC_OK && c.hideWindow == 1,
         "r47a: hide window", (long)c.hideWindow, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nhide all\n", P, &c) == XAC_BAD_LINE,
         "r47a: hide all refused", 0, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.rasterThread == 0,
         "r48: raster inline by default", (long)c.rasterThread, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nraster thread\n", P, &c) == XAC_OK && c.rasterThread == 1,
         "r48: raster thread", (long)c.rasterThread, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nraster pipeline\n", P, &c) == XAC_OK && c.rasterThread == 2,
         "r48c: raster pipeline", (long)c.rasterThread, 2);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nraster pair\n", P, &c) == XAC_OK && c.rasterThread == 3,
         "r48f: raster pair", (long)c.rasterThread, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nraster pair\n", P, &c) == XAC_OK && c.queueSame == 0,
         "r51a: queue same off by default", (long)c.queueSame, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nraster pair\nqueue same\n", P, &c) == XAC_OK && c.queueSame == 1,
         "r51a: queue same", (long)c.queueSame, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nqueue same\nqueue full\n", P, &c) == XAC_OK && c.queueSame == 0,
         "r51a: queue full", (long)c.queueSame, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nqueue half\n", P, &c) == XAC_BAD_LINE,
         "r51a: queue half is a bad line", 0, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.beginDraw == 0 && c.depthPart == 0,
         "r49: begin clear and depth whole by default", (long)c.beginDraw, (long)c.depthPart);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nbegin draw\ndepth gpu\ndepth part\n", P, &c) == XAC_OK &&
         c.beginDraw == 1 && c.depthPart == 1 && c.depthGpu == 1,
         "r49: begin draw, depth part (depth gpu kept)", (long)c.beginDraw, (long)c.depthPart);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.sharedStreams == 0,
         "r50d: streams own by default", (long)c.sharedStreams, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nstreams shared\n", P, &c) == XAC_OK && c.sharedStreams == 1,
         "r50d: streams shared", (long)c.sharedStreams, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nstreams many\n", P, &c) == XAC_BAD_LINE,
         "r50d: streams many refused", 0, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.splitWords == 0,
         "r50f: split off by default", (long)c.splitWords, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nsplit 1500\n", P, &c) == XAC_OK && c.splitWords == 1500,
         "r50f: split 1500", (long)c.splitWords, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nsplit 1500\nsplit off\n", P, &c) == XAC_OK && c.splitWords == 0,
         "r50f: split off", (long)c.splitWords, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nsplit 100\n", P, &c) == XAC_BAD_LINE,
         "r50f: split under 500 refused", 0, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.acceleratedBit == 0,
         "r50e: accelerated off by default", (long)c.acceleratedBit, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\naccelerated 0x100\n", P, &c) == XAC_OK && c.acceleratedBit == 0x100,
         "r50e: accelerated 0x100", (long)c.acceleratedBit, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\naccelerated 0x2000\naccelerated off\n", P, &c) == XAC_OK &&
         c.acceleratedBit == 0, "r50e: accelerated off again", (long)c.acceleratedBit, 0);
  /* r50k: the full-screen stand-in drawable from the display's numbers */
  {
    uint32_t w[4] = {0, 0, 0, 0};
    expect(xenos_app_fs_drawable(1920, 1080, 7680, 32, 0x80000000u, w) == 1 && w[0] == 1920 && w[1] == 1080 && w[2] == 7680 &&
           w[3] == 0x80000000u, "r50k: 1920 x 1080 at 32 bits", (long)w[0], 1920);
    expect(xenos_app_fs_drawable(800, 600, 3328, 32, 0x10000000u, w) == 1 && w[2] == 3328, "r50k: 800 x 600, padded rows", (long)w[2], 3328);
    expect(xenos_app_fs_drawable(1920, 1080, 3840, 16, 0x80000000u, w) == 0, "r50k: 16 bits refused", 0, 0);
    expect(xenos_app_fs_drawable(2560, 1440, 10240, 32, 0x80000000u, w) == 0, "r50k: over 2048 refused", 0, 0);
    expect(xenos_app_fs_drawable(1920, 1080, 7676, 32, 0x80000000u, w) == 0, "r50k: rows too short refused", 0, 0);
    expect(xenos_app_fs_drawable(1920, 1080, 7680, 32, 0, w) == 0, "r50k: no address refused", 0, 0);
    expect(xenos_app_fs_drawable(0, 1080, 7680, 32, 0x80000000u, w) == 0, "r50k: no width refused", 0, 0);
  }
  /* r50i: fsformat, one bit or off */
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.fsFormatBit == 0,
         "r50i: fsformat off by default", (long)c.fsFormatBit, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nfsformat 0x2\n", P, &c) == XAC_OK && c.fsFormatBit == 0x2,
         "r50i: fsformat 0x2", (long)c.fsFormatBit, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nfsformat 0x80000000\n", P, &c) == XAC_OK && c.fsFormatBit == 0x80000000u,
         "r50i: fsformat 0x80000000", (long)c.fsFormatBit, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nfsformat 0x6\n", P, &c) == XAC_BAD_LINE && c.fsFormatBit == 0,
         "r50i: fsformat two bits refused", (long)c.fsFormatBit, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nfsformat 2\n", P, &c) == XAC_BAD_LINE,
         "r50i: fsformat without 0x refused", (long)c.fsFormatBit, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nfsformat 0x\n", P, &c) == XAC_BAD_LINE,
         "r50i: fsformat 0x alone refused", (long)c.fsFormatBit, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nfsformat 0x100000000\n", P, &c) == XAC_BAD_LINE,
         "r50i: fsformat over 32 bits refused", (long)c.fsFormatBit, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nfsformat 0x20\nfsformat off\n", P, &c) == XAC_OK && c.fsFormatBit == 0,
         "r50i: fsformat off again", (long)c.fsFormatBit, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\naccelerated 0x4\n", P, &c) == XAC_BAD_LINE,
         "r50e: accelerated 0x4 refused (not a candidate)", 0, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nbegin draw\nbegin clear\ndepth part\ndepth whole\n", P, &c) == XAC_OK &&
         c.beginDraw == 0 && c.depthPart == 0, "r49: begin clear, depth whole", (long)c.beginDraw, (long)c.depthPart);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nbegin soon\n", P, &c) == XAC_BAD_LINE,
         "r49: begin soon refused", 0, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nraster maybe\n", P, &c) == XAC_BAD_LINE,
         "r48: raster maybe refused", 0, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.presentThread == 0,
         "r46z: present inline by default", (long)c.presentThread, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\npresent thread\n", P, &c) == XAC_OK && c.presentThread == 1,
         "r46z: present thread", (long)c.presentThread, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\npresent soon\n", P, &c) == XAC_BAD_LINE,
         "r46z: present soon refused", 0, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.lodGpu == 0,
         "r46y: lod cpu by default", (long)c.lodGpu, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nlod gpu\n", P, &c) == XAC_OK && c.lodGpu == 1,
         "r46y: lod gpu", (long)c.lodGpu, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nlod fast\n", P, &c) == XAC_BAD_LINE,
         "r46y: lod fast refused", 0, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.mipmaps == 0,
         "r39: mipmaps cpu by default", (long)c.mipmaps, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nmipmaps gpu\n", P, &c) == XAC_OK && c.mipmaps == 1,
         "r39: mipmaps gpu", (long)c.mipmaps, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nmipmaps gpu\nmipmaps cpu\n", P, &c) == XAC_OK && c.mipmaps == 0,
         "r39: mipmaps cpu", (long)c.mipmaps, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nmipmaps on\n", P, &c) == XAC_BAD_LINE && c.badLine == 3,
         "r39: mipmaps on is a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.border == 0,
         "r42: border cpu by default", (long)c.border, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nborder gpu\n", P, &c) == XAC_OK && c.border == 1,
         "r42: border gpu", (long)c.border, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nborder gpu-opaque\nborder cpu\nborder gpu-opaque\n", P, &c) == XAC_OK &&
         c.border == 2, "r42: border gpu-opaque, the last line wins", (long)c.border, 2);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.rgbShared == 0,
         "r45: programs rgb by default", (long)c.rgbShared, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nprograms shared\n", P, &c) == XAC_OK && c.rgbShared == 1,
         "r45: programs shared", (long)c.rgbShared, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.keepConstants == 0,
         "r45: constants send by default", (long)c.keepConstants, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nconstants keep\n", P, &c) == XAC_OK && c.keepConstants == 1,
         "r45: constants keep", (long)c.keepConstants, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.uploadsOnce == 0 && c.convertTile == 0,
         "r46: uploads again and convert texel by default", (long)(c.uploadsOnce + c.convertTile), 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nuploads once\nconvert tile\n", P, &c) == XAC_OK &&
         c.uploadsOnce == 1 && c.convertTile == 1, "r46: uploads once, convert tile", (long)(c.uploadsOnce + c.convertTile), 2);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ncapture 100\ncapture 250\n", P, &c) == XAC_OK && c.captures == 2 &&
         c.capture[0] == 100 && c.capture[1] == 250, "r46: two captures", (long)c.captures, 2);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ncapture 1\ncapture 2\ncapture 3\ncapture 4\ncapture 5\n", P, &c) ==
         XAC_BAD_LINE && c.badLine == 7, "r46: a fifth capture is a bad line", (long)c.badLine, 7);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.captures == 0, "r46: no capture by default",
         (long)c.captures, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nbackground last\n", P, &c) == XAC_OK && c.background == 1 &&
         c.backgroundLast == 1, "r46: background last", (long)c.backgroundLast, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nbackground last\nbackground on\n", P, &c) == XAC_OK &&
         c.background == 1 && c.backgroundLast == 0, "r46: background on after last", (long)c.backgroundLast, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nbackground on\n", P, &c) == XAC_OK && c.backgroundLast == 0,
         "r46: background on is not last", (long)c.backgroundLast, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.margin == 64, "r46: margin 64 by default",
         (long)c.margin, 64);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nmargin 8\n", P, &c) == XAC_OK && c.margin == 8, "r46: margin 8",
         (long)c.margin, 8);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nmargin 1\n", P, &c) == XAC_BAD_LINE && c.badLine == 3,
         "r46: margin 1 a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nmargin 65\n", P, &c) == XAC_BAD_LINE && c.badLine == 3,
         "r46: margin 65 a bad line", (long)c.badLine, 3);
  /* r46p: submit fixed by default, kernel and fixed taken, anything else a bad line */
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.submitKernel == 0, "r46p: submit fixed by default",
         (long)c.submitKernel, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nsubmit kernel\n", P, &c) == XAC_OK && c.submitKernel == 1,
         "r46p: submit kernel", (long)c.submitKernel, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nsubmit kernel\nsubmit fixed\n", P, &c) == XAC_OK && c.submitKernel == 0,
         "r46p: submit fixed", (long)c.submitKernel, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nsubmit 7680\n", P, &c) == XAC_BAD_LINE && c.badLine == 3,
         "r46p: submit 7680 a bad line", (long)c.badLine, 3);
  /* r46n: count off by default, on and off taken, anything else a bad line */
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.count == 0, "r46n: count off by default",
         (long)c.count, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ncount on\n", P, &c) == XAC_OK && c.count == 1, "r46n: count on",
         (long)c.count, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ncount on\ncount off\n", P, &c) == XAC_OK && c.count == 0,
         "r46n: count off", (long)c.count, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ncount 1\n", P, &c) == XAC_BAD_LINE && c.badLine == 3,
         "r46n: count 1 a bad line", (long)c.badLine, 3);
  /* r46k: copiers 1 to 3, 1 by default */
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.copiers == 1, "r46k: copiers 1 by default",
         (long)c.copiers, 1);
  for (uint32_t k = 1; k <= 3; k++) {
    char text[96];
    snprintf(text, sizeof text, "program /Users/Shared/gl-check\nrows top\ncopy block\ncopiers %u\n", (unsigned)k);
    expect(xenos_app_conf_parse(text, P, &c) == XAC_OK && c.copiers == k && c.copyBlock == 1, "r46k: copiers k", (long)c.copiers, (long)k);
  }
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ncopiers 0\n", P, &c) == XAC_BAD_LINE && c.badLine == 3 && c.copiers == 1,
         "r46k: copiers 0 a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ncopiers 4\n", P, &c) == XAC_BAD_LINE && c.badLine == 3 && c.copiers == 1,
         "r46k: copiers 4 a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ncopiers two\n", P, &c) == XAC_BAD_LINE && c.badLine == 3,
         "r46k: copiers two a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ncache 32\n", P, &c) == XAC_OK && c.cacheMiB == 32, "r46: cache 32",
         (long)c.cacheMiB, 32);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.cacheMiB == 0, "r46: no cache by default",
         (long)c.cacheMiB, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ncache 97\n", P, &c) == XAC_BAD_LINE, "r46: cache 97 is a bad line", 0, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ncache 0\n", P, &c) == XAC_BAD_LINE, "r46: cache 0 is a bad line", 0, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ncopy block\n", P, &c) == XAC_OK && c.copyBlock == 1,
         "r46: copy block", (long)c.copyBlock, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.copyBlock == 0,
         "r46: copy pixel by default", (long)c.copyBlock, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ncopy fast\n", P, &c) == XAC_BAD_LINE, "r46: copy fast is a bad line", 0, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nuploads twice\n", P, &c) == XAC_BAD_LINE,
         "r46: uploads twice is a bad line", 0, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nconvert fast\n", P, &c) == XAC_BAD_LINE,
         "r46: convert fast is a bad line", 0, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nconstants on\n", P, &c) == XAC_BAD_LINE && c.badLine == 3,
         "r45: constants on is a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nprograms on\n", P, &c) == XAC_BAD_LINE && c.badLine == 3,
         "r45: programs on is a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nborder on\n", P, &c) == XAC_BAD_LINE && c.badLine == 3,
         "r42: border on is a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.background == 0,
         "r36: background off by default", (long)c.background, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nbackground on\n", P, &c) == XAC_OK && c.background == 1,
         "r36: background on", (long)c.background, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nbackground maybe\n", P, &c) == XAC_BAD_LINE &&
         c.badLine == 3, "r36: background maybe is a bad line", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ncensus 3\n", P, &c) == XAC_OK && c.census == 3,
         "r29: census 3", (long)c.census, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.fullScreen == 0,
         "r46v: full screen off by default", (long)c.fullScreen, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nfullscreen on\n", P, &c) == XAC_OK && c.fullScreen == 1,
         "r46v: fullscreen on", (long)c.fullScreen, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nfullscreen 300\n", P, &c) == XAC_OK && c.fullScreen == 300,
         "r46v: fullscreen 300", (long)c.fullScreen, 300);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nfullscreen 0\n", P, &c) == XAC_BAD_LINE,
         "r46v: fullscreen 0 refused", (long)c.fullScreen, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.fsDrop == 0 && c.fsDropCap == 0,
         "r53: fsdrop off by default", (long)c.fsDrop, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nfsdrop on\n", P, &c) == XAC_OK && c.fsDrop == 1 && c.fsDropCap == 0,
         "r53: fsdrop on", (long)c.fsDrop, 1);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nfsdrop 4000\n", P, &c) == XAC_OK && c.fsDrop == 1 && c.fsDropCap == 4000,
         "r53: fsdrop 4000", (long)c.fsDropCap, 4000);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nfsdrop 999\n", P, &c) == XAC_BAD_LINE,
         "r53: fsdrop 999 refused", (long)c.fsDropCap, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nfsdrop 15361\n", P, &c) == XAC_BAD_LINE,
         "r53: fsdrop 15361 refused", (long)c.fsDropCap, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nrecord 20\n", P, &c) == XAC_OK && c.record == 20,
         "r46s: record 20", (long)c.record, 20);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nrecord 0\n", P, &c) == XAC_BAD_LINE,
         "r46s: record 0 refused", 0, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.census == 0 && c.record == 0,
         "r29: no census by default", (long)c.census, 0);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nnearest 70000\n", P, &c) == XAC_BAD_LINE,
         "A1b: nearest out of range refused", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\nnearest 3x\n", P, &c) == XAC_BAD_LINE,
         "A1b: nearest 3x refused", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\ntextures maybe\n", P, &c) == XAC_BAD_LINE && c.badLine == 3,
         "A1b: textures maybe refused", (long)c.badLine, 3);
  expect(xenos_app_conf_parse("program /a\nprogram /Users/Shared/gl-check\nrows bottom\nenter 5\nbackoff 32\nforgive 7\n", P, &c) == XAC_OK &&
         c.enter == 5 && c.backoff == 32 && c.forgive == 7 && c.rowsTop == 0, "the settings read", (long)c.enter, (long)c.forgive);
  expect(xenos_app_conf_parse("program /Users/Shared/gl-check\nrows top\n", P, &c) == XAC_OK && c.enter == 2 && c.backoff == 256 &&
         c.forgive == 64 && c.rowsTop == 1, "the defaults", (long)c.enter, (long)c.backoff);
  expect(xenos_app_conf_parse("rows top\nbad\n", P, &c) == XAC_BAD_LINE && c.badLine == 2, "the bad line's number", (long)c.badLine, 2);

  /* the copy: sizes the bands plan, both row orders, a wider row */
  static const uint32_t sizes[][2] = {{1, 1}, {7, 3}, {32, 32}, {33, 31}, {64, 64}, {100, 90}, {257, 129}, {640, 480}, {1024, 768}};
  unsigned planned = 0;
  for (unsigned i = 0; i < sizeof sizes / sizeof sizes[0]; i++)
    for (int depth = 0; depth < 2; depth++)
      for (int top = 0; top < 2; top++) {
        XenosBands plan;
        const uint32_t w = sizes[i][0], h = sizes[i][1], rowBytes = w * 4 + 12;
        if (!xenos_bands_plan(&plan, w, h, depth)) { expect(0, "a size the bands do not plan", (long)w, (long)h); continue; }
        planned++;
        uint32_t *picture = calloc(plan.destBytes / 4, 4);
        uint8_t *drawable = malloc((size_t)rowBytes * h + 64);
        memset(picture, 0xee, plan.destBytes);
        memset(drawable, 0x77, (size_t)rowBytes * h + 64);
        for (uint32_t y = 0; y < h; y++)
          for (uint32_t x = 0; x < w; x++) {
            const uint32_t at = xenos_band_word(&plan, x, y);
            expect(at < plan.destBytes / 4, "a pixel's word inside the picture", (long)at, (long)(plan.destBytes / 4));
            expect(picture[at] == 0xeeeeeeeeu, "every pixel its own word", (long)x, (long)y);
            picture[at] = 0x80000000u | y << 12 | x;
          }
        for (int blocks = 0; blocks < 5; blocks++) {       /* r46: texel by texel, then by blocks; r46k: then in 1, 2, 3 parts,
                                                              the last part first */
        memset(drawable, 0x77, (size_t)rowBytes * h + 64);
        if (blocks >= 2) {
          const uint32_t parts = (uint32_t)blocks - 1;
          xenos_app_copy_blocks_prepare();
          for (uint32_t k = parts; k-- > 0;) xenos_app_copy_picture_blocks_part(&plan, picture, drawable, rowBytes, top, k, parts);
        } else if (blocks) xenos_app_copy_picture_blocks(&plan, picture, drawable, rowBytes, top);
        else xenos_app_copy_picture(&plan, picture, drawable, rowBytes, top);
        unsigned wrong = 0, outside = 0;
        for (uint32_t r = 0; r < h; r++) {
          const uint32_t y = top ? r : h - 1 - r;
          const uint32_t *row = (const uint32_t *)(void *)(drawable + (size_t)r * rowBytes);
          for (uint32_t x = 0; x < w; x++) wrong += row[x] != (0x80000000u | y << 12 | x);
          for (uint32_t b = w * 4; b < rowBytes; b++) outside += drawable[(size_t)r * rowBytes + b] != 0x77;
        }
        for (uint32_t b = 0; b < 64; b++) outside += drawable[(size_t)rowBytes * h + b] != 0x77;
        expect(wrong == 0, "the copy: every pixel from its word", (long)w, (long)wrong);
        expect(outside == 0, "the copy: nothing outside the picture", (long)w, (long)outside);
        }
        /* r46: the drawable after the copy matches the picture at every sample count; one pixel changed (a corner, or each pixel
           in turn for the smaller sizes) is found once it is sampled; a picture of the other row order does not match */
        expect(xenos_app_picture_matches(&plan, picture, drawable, rowBytes, top, 64), "r46: the copied drawable matches", (long)w, (long)h);
        expect(xenos_app_picture_matches(&plan, picture, drawable, rowBytes, top, 0), "r46: no samples match", (long)w, (long)h);
        for (int corner = 0; corner < 4; corner++) {
          const uint32_t x = corner & 1 ? w - 1 : 0, r = corner & 2 ? h - 1 : 0;
          const uint32_t y = top ? r : h - 1 - r;
          uint32_t *p = (uint32_t *)(void *)(drawable + (size_t)r * rowBytes) + x;
          (void)y;
          *p ^= 1;
          expect(!xenos_app_picture_matches(&plan, picture, drawable, rowBytes, top, 4), "r46: a changed corner found", (long)w, corner);
          *p ^= 1;
        }
        if (h > 1) expect(!xenos_app_picture_matches(&plan, picture, drawable, rowBytes, !top, 4), "r46: the other row order differs",
                          (long)w, (long)h);
        {
          /* every pixel changed in turn: found by 4096 samples in most cases (all for small sizes) */
          unsigned found = 0, tried = 0;
          for (uint32_t r = 0; r < h && tried < 4096; r += 1 + h / 32)
            for (uint32_t x = 0; x < w && tried < 4096; x += 1 + w / 32) {
              uint32_t *p = (uint32_t *)(void *)(drawable + (size_t)r * rowBytes) + x;
              *p ^= 0x00010000u;
              found += !xenos_app_picture_matches(&plan, picture, drawable, rowBytes, top, 4096);
              tried++;
              *p ^= 0x00010000u;
            }
          if ((uint64_t)w * h <= 256) expect(found == tried, "r46: every changed pixel of a small picture found", (long)found, (long)tried);
          gMatchTried += tried; gMatchFound += found;
        }
        free(picture); free(drawable);
      }
  printf("r46 picture match: %u single pixels changed, %u found by 4096 samples\n", gMatchTried, gMatchFound);
  /* r46k: the shared copy, first with no thread started (the caller copies it all), then with the threads of copiers 3: every
     pixel from its word, nothing outside; many copies of changing pictures (a thread must not copy an old job or miss one) */
  unsigned sharedCopies = 0, sharedThreads = 0;
  for (int started = 0; started < 2; started++) {
    if (started) {
      sharedThreads = xenos_app_copiers_start(3);
      expect(sharedThreads == 3, "r46k: three copiers", (long)sharedThreads, 3);
      expect(xenos_app_copiers_start(2) == sharedThreads, "r46k: started once", (long)xenos_app_copiers_start(2), (long)sharedThreads);
    }
    for (unsigned i = 0; i < sizeof sizes / sizeof sizes[0]; i++)
      for (int top = 0; top < 2; top++) {
        XenosBands plan;
        const uint32_t w = sizes[i][0], h = sizes[i][1], rowBytes = w * 4 + 12;
        const unsigned rounds = started && (w == 640 || w == 257 || w == 33) ? 120 : 2;
        if (!xenos_bands_plan(&plan, w, h, 1)) continue;
        uint32_t *picture = calloc(plan.destBytes / 4, 4);
        uint8_t *drawable = malloc((size_t)rowBytes * h + 64);
        for (unsigned round = 0; round < rounds; round++) {
          const uint32_t mark = (round * 2654435761u) & 0x7f000000u;
          for (uint32_t y = 0; y < h; y++)
            for (uint32_t x = 0; x < w; x++) picture[xenos_band_word(&plan, x, y)] = mark | y << 12 | x;
          memset(drawable, 0x77, (size_t)rowBytes * h + 64);
          xenos_app_copy_picture_shared(&plan, picture, drawable, rowBytes, top);
          sharedCopies++;
          unsigned wrong = 0, outside = 0;
          for (uint32_t r = 0; r < h; r++) {
            const uint32_t y = top ? r : h - 1 - r;
            const uint32_t *row = (const uint32_t *)(void *)(drawable + (size_t)r * rowBytes);
            for (uint32_t x = 0; x < w; x++) wrong += row[x] != (mark | y << 12 | x);
            for (uint32_t b = w * 4; b < rowBytes; b++) outside += drawable[(size_t)r * rowBytes + b] != 0x77;
          }
          for (uint32_t b = 0; b < 64; b++) outside += drawable[(size_t)rowBytes * h + b] != 0x77;
          expect(wrong == 0, "r46k: the shared copy: every pixel from its word", (long)w, (long)wrong);
          expect(outside == 0, "r46k: the shared copy: nothing outside the picture", (long)w, (long)outside);
        }
        free(picture); free(drawable);
      }
  }
  printf("r46k shared copy: %u copies, %u threads in all\n", sharedCopies, sharedThreads);
  printf("test-app-conf: %s, %lu checks (%u planned sizes and orders)\n", failures ? "FAIL" : "PASS", checks, planned);
  return failures ? 1 : 0;
}
