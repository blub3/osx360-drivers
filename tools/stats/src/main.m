/*
 * XenonStats: the start.
 *
 *   XenonStats.app                     the menu bar program (no Dock icon)
 *   XenonStats --menu   [--interval S] [--interface NAME]
 *                                      no window server: reads the preferences
 *                                      as the program does, samples every
 *                                      source twice, S seconds apart (default:
 *                                      the Interval setting), then prints the
 *                                      preferences as taken, the menu bar text
 *                                      and every item of the menu, from the
 *                                      same functions that fill the menu
 *                                      (a submenu's title ends in " >", its
 *                                      choices follow indented, "*" = checked).
 *                                      --interface replaces the setting for
 *                                      this run only; nothing is written.
 *   XenonStats --sample [--interval S] [--count N] [--interface NAME]
 *                                      no window server: one line per interval
 *                                      with every figure and the raw counters,
 *                                      for tests over SSH and for measuring
 *                                      (DESIGN.md, 7.2). N = 0: until stopped.
 *                                      Reads no preferences: a fixed tool.
 *   S at least 1; --sample's default 2.
 */

#import <Cocoa/Cocoa.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "xs_sources.h"
#include "xs_settings.h"
#include "xs_format.h"
#import "XSController.h"

static int xs_usage(void) {
  fprintf(stderr, "usage: XenonStats --menu [--interval seconds] [--interface name]\n"
                  "       XenonStats --sample [--interval seconds] [--count lines] [--interface name]\n");
  return 2;
}

static void xs_sample_all(xs_all *a) {
  xs_cpu_sample(&a->cpu);
  xs_mem_sample(&a->mem);
  xs_load_sample(&a->load);
  xs_net_sample(&a->net);
  xs_disk_sample(&a->disk);
  xs_smc_sample(&a->smc);
}

/* The settings part of the menu as text: as the program builds it. */
static void xs_print_settings(const xs_settings *settings, const char *now_name) {
  xs_menu_entry entries[XS_SETTING_ENTRIES];
  char          names[XS_NET_LIST_MAX][XS_IFNAME];
  int           count;
  int           n;
  int           i;

  count = xs_net_list(names, XS_NET_LIST_MAX);
  n     = xs_format_settings(entries, XS_SETTING_ENTRIES, settings, names, count, now_name);
  for (i = 0; i < n; i++) {
    if (entries[i].level == 0) {
      printf("%s >\n", entries[i].title);
    } else {
      printf("  %s %s\n", entries[i].checked ? "*" : " ", entries[i].title);
    }
  }
}

static int xs_text_mode(int argc, const char *argv[], int menuMode) {
  xs_all        all;
  xs_settings   settings;
  char          line[1024];
  char          lines[XS_MENU_LINES][XS_LINE];
  char          report[768];
  char          title[64];
  char          when[32];
  const char    *interface = NULL;
  time_t        now;
  long          interval = 2;
  long          count = 0;
  long          printed = 0;
  int           intervalGiven = 0;
  int           i;

  for (i = 2; i < argc; i++) {
    if ((strcmp(argv[i], "--interval") == 0) && (i + 1 < argc)) {
      interval = strtol(argv[++i], NULL, 10);
      intervalGiven = 1;
    } else if (!menuMode && (strcmp(argv[i], "--count") == 0) && (i + 1 < argc)) {
      count = strtol(argv[++i], NULL, 10);
    } else if ((strcmp(argv[i], "--interface") == 0) && (i + 1 < argc)) {
      interface = argv[++i];
    } else {
      return xs_usage();
    }
  }
  if ((interval < 1) || (count < 0)) {
    return xs_usage();
  }

  xs_settings_default(&settings);
  if (menuMode) {
    xs_settings_read(&settings);   /* as the program reads them */
    xs_settings_report(report, sizeof(report), &settings);
    if (!intervalGiven) {
      interval = (long) settings.interval;
    }
    if (interface != NULL) {
      strlcpy(settings.interface, interface, sizeof(settings.interface));
    }
    xs_all_open(&all, settings.interface);
  } else {
    xs_all_open(&all, interface);
  }
  xs_sample_all(&all);   /* the starting point of the first interval */

  if (menuMode) {
    sleep((unsigned int) interval);
    xs_sample_all(&all);
    xs_cpu_counts(&all.cpu);
    all.self.samples = 2;
    all.self.changes = 0;
    xs_self_sample(&all.self);
    xs_format_title(title, sizeof(title), &all, settings.show);
    xs_format_menu(lines, &all);
    printf("Preferences: %s\n", report);
    printf("Menu bar: %s\n", title);
    for (i = 0; i < XS_MENU_LINES; i++) {
      printf("%s\n", xs_menu_separator_at(i) ? "-" : lines[i]);
    }
    printf("-\n");
    xs_print_settings(&settings, all.net.name);
    printf("-\n%s\n", XS_MENU_QUIT);
  } else {
    while ((count == 0) || (printed < count)) {
      sleep((unsigned int) interval);
      xs_sample_all(&all);
      now = time(NULL);
      strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", localtime(&now));
      xs_format_sample_line(line, sizeof(line), &all);
      printf("%s %s\n", when, line);
      fflush(stdout);
      printed++;
    }
  }

  xs_all_close(&all);
  return 0;
}

int main(int argc, const char *argv[]) {
  NSAutoreleasePool *pool;
  XSController      *controller;

  /* LaunchServices may pass "-psn_..." as the first word; only these are ours. */
  if ((argc > 1) && (strcmp(argv[1], "--sample") == 0)) {
    return xs_text_mode(argc, argv, 0);
  }
  if ((argc > 1) && (strcmp(argv[1], "--menu") == 0)) {
    return xs_text_mode(argc, argv, 1);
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
