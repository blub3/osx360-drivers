/*
 * XenonStats: the start.
 *
 *   XenonStats.app                       the menu bar program (no Dock icon)
 *   XenonStats --sample [--interval S] [--count N]
 *                                        no window server: one line per interval
 *                                        to stdout, for tests over SSH and for
 *                                        measuring (DESIGN.md, 7.2). S at least 1,
 *                                        default 2; N lines, default 0 = until stopped.
 */

#import <Cocoa/Cocoa.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "xs_sources.h"
#include "xs_format.h"
#import "XSController.h"

static int xs_usage(void) {
  fprintf(stderr, "usage: XenonStats --sample [--interval seconds] [--count lines]\n");
  return 2;
}

static int xs_sample_mode(int argc, const char *argv[]) {
  xs_cpu        cpu;
  xs_mem        mem;
  char          line[512];
  char          when[32];
  time_t        now;
  long          interval = 2;
  long          count = 0;
  long          printed = 0;
  int           i;

  for (i = 2; i < argc; i++) {
    if ((strcmp(argv[i], "--interval") == 0) && (i + 1 < argc)) {
      interval = strtol(argv[++i], NULL, 10);
    } else if ((strcmp(argv[i], "--count") == 0) && (i + 1 < argc)) {
      count = strtol(argv[++i], NULL, 10);
    } else {
      return xs_usage();
    }
  }
  if ((interval < 1) || (count < 0)) {
    return xs_usage();
  }

  xs_cpu_open(&cpu);
  xs_mem_open(&mem);
  xs_cpu_sample(&cpu);   /* the starting point of the first interval */

  while ((count == 0) || (printed < count)) {
    sleep((unsigned int) interval);
    xs_cpu_sample(&cpu);
    xs_mem_sample(&mem);
    now = time(NULL);
    strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", localtime(&now));
    xs_format_sample_line(line, sizeof(line), &cpu, &mem);
    printf("%s %s\n", when, line);
    fflush(stdout);
    printed++;
  }

  xs_cpu_close(&cpu);
  xs_mem_close(&mem);
  return 0;
}

int main(int argc, const char *argv[]) {
  NSAutoreleasePool *pool;
  XSController      *controller;

  /* LaunchServices may pass "-psn_..." as the first word; only "--sample" is ours. */
  if ((argc > 1) && (strcmp(argv[1], "--sample") == 0)) {
    return xs_sample_mode(argc, argv);
  }

  pool = [[NSAutoreleasePool alloc] init];
  [NSApplication sharedApplication];
  controller = [[XSController alloc] init];
  [NSApp setDelegate:controller];
  [NSApp run];

  [controller release];
  [pool release];
  return 0;
}
