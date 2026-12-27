/*
 * XenonStats: the unit test (`make test`). A separate program, never linked
 * into XenonStats: it feeds fixed raw values to the pure parts of the sources
 * (xs_net_update, xs_disk_update_rate, xs_smc_update) and to the formatter,
 * and checks the results. The fixed values exist only here; the program
 * itself never shows a value it did not read.
 *
 * Exit status: the number of failed cases.
 */

#include <CoreFoundation/CoreFoundation.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "../src/xs_sources.h"
#include "../src/xs_settings.h"
#include "../src/xs_format.h"

static int failures = 0;
static int cases = 0;

static void check_int(const char *what, long got, long want) {
  cases++;
  if (got == want) {
    printf("PASS  %s: %ld\n", what, got);
  } else {
    printf("FAIL  %s: got %ld, want %ld\n", what, got, want);
    failures++;
  }
}

static void check_str(const char *what, const char *got, const char *want) {
  cases++;
  if (strcmp(got, want) == 0) {
    printf("PASS  %s: \"%s\"\n", what, got);
  } else {
    printf("FAIL  %s:\n        got  \"%s\"\n        want \"%s\"\n", what, got, want);
    failures++;
  }
}

static void test_net(void) {
  xs_net  n;
  char    lines[XS_MENU_LINES][XS_LINE];
  xs_all  a;

  xs_net_open(&n, NULL);
  check_int("net: first sample is warming", xs_net_update(&n, 1, "en3", 0xFFFFF000u, 100u, 1000.0), XS_WARMING);
  check_int("net: second sample is ok", xs_net_update(&n, 1, "en3", 0x00001000u, 2148u, 1001.0), XS_OK);
  check_int("net: in across the 32-bit wrap (8192 bytes in 1 s)", n.in_bps, 8192);
  check_int("net: out (2048 bytes in 1 s)", n.out_bps, 2048);
  check_int("net: 1 MB in 2 s", (xs_net_update(&n, 1, "en3", 0x00101000u, 2148u, 1003.0), n.in_bps), 524288);
  check_int("net: too soon keeps the last rate", (xs_net_update(&n, 1, "en3", 0x00201000u, 2148u, 1003.2), n.in_bps), 524288);
  check_int("net: another interface starts over", xs_net_update(&n, 1, "en0", 5u, 5u, 1005.0), XS_WARMING);
  check_int("net: interface gone is missing", xs_net_update(&n, 0, "", 0u, 0u, 1006.0), XS_MISSING);

  memset(&a, 0, sizeof(a));
  a.net = n;
  xs_format_menu(lines, &a);
  check_str("net: missing line", lines[4], "Network: no interface up");
  xs_net_update(&a.net, 1, "en3", 1000u, 1000u, 2000.0);
  xs_net_update(&a.net, 1, "en3", 1000u + 1229u, 1000u + 3u * 1048576u, 2001.0);
  xs_format_menu(lines, &a);
  check_str("net: ok line", lines[4], "Network (en3): in 1.2 KB/s, out 3.0 MB/s");
}

static void test_disk(void) {
  xs_disk d;

  memset(&d, 0, sizeof(d));
  check_int("disk: no statistics is missing", xs_disk_update_rate(&d, 0, 0, 0, 10.0), XS_MISSING);
  check_int("disk: first read is warming", xs_disk_update_rate(&d, 1, 0x100000000ULL, 0x200000000ULL, 10.0), XS_WARMING);
  check_int("disk: 64-bit counters, 10 s", xs_disk_update_rate(&d, 1, 0x100000000ULL + 10485760ULL,
                                                              0x200000000ULL + 67108864ULL, 20.0), XS_OK);
  check_int("disk: read 1 MB/s", d.read_bps, 1048576);
  check_int("disk: write 6.4 MB/s", d.write_bps, 6710886);
  check_int("disk: counters that start again are warming", xs_disk_update_rate(&d, 1, 5ULL, 5ULL, 30.0), XS_WARMING);
}

static void test_smc(void) {
  xs_smc      s;
  xs_smc_raw  raw;
  xs_all      a;
  char        lines[XS_MENU_LINES][XS_LINE];
  char        title[64];

  memset(&s, 0, sizeof(s));
  memset(&raw, 0, sizeof(raw));
  memset(&a, 0, sizeof(a));
  a.cpu.status = XS_OK;
  a.cpu.busy_permille = 123;
  a.mem.status = XS_OK;
  a.mem.used_mb = 96;

  /* Path 1: no driver (the G5). */
  check_int("smc: no driver is missing", xs_smc_update(&s, &raw, 0.0), XS_MISSING);
  a.smc = s;
  xs_format_menu(lines, &a);
  xs_format_title(title, sizeof(title), &a, XS_SHOW_DEFAULT);
  check_str("smc: no driver line", lines[9], "Temperatures: no sensor data (no XenonSMC driver on this machine)");
  check_str("smc: no driver fan line", lines[10], "Fan target: --");
  check_str("smc: no driver title (no temperature)", title, "CPU 12%  MEM 96M");

  /* Path 2: the driver without the keys (poll off). */
  raw.driver = 1;
  check_int("smc: poll off is missing", xs_smc_update(&s, &raw, 0.0), XS_MISSING);
  a.smc = s;
  xs_format_menu(lines, &a);
  xs_format_title(title, sizeof(title), &a, XS_SHOW_DEFAULT);
  check_str("smc: poll off line", lines[9], "Temperatures: no sensor data (XenonSMC's sensor poll is off)");
  check_str("smc: poll off title (no temperature)", title, "CPU 12%  MEM 96M");

  /* Path 3: the values (the smcsen record of 2026-12-06 12:00:05, hundredths as published). */
  raw.temps = 1;
  raw.centi[XS_SMC_CPU] = 6472;
  raw.centi[XS_SMC_GPU] = 6093;
  raw.centi[XS_SMC_EDRAM] = 5645;
  raw.centi[XS_SMC_CHASSIS] = 3750;
  raw.have_fan = 1;
  raw.fan_raw = 27;
  raw.have_seconds = 1;
  raw.seconds = 10;
  raw.have_replies = 1;
  raw.replies = 31;
  check_int("smc: values are ok", xs_smc_update(&s, &raw, 100.0), XS_OK);
  check_int("smc: 64.72 shows 65", s.celsius[XS_SMC_CPU], 65);
  check_int("smc: 37.50 shows 38", s.celsius[XS_SMC_CHASSIS], 38);
  raw.centi[XS_SMC_CPU] = 6449;
  xs_smc_update(&s, &raw, 105.0);
  check_int("smc: 64.49 shows 64", s.celsius[XS_SMC_CPU], 64);
  raw.centi[XS_SMC_CPU] = 6472;
  check_int("smc: 30 s without a reply is still ok", xs_smc_update(&s, &raw, 130.0), XS_OK);
  check_int("smc: 31 s without a reply is stale", xs_smc_update(&s, &raw, 131.0), XS_STALE);
  a.smc = s;
  xs_format_menu(lines, &a);
  xs_format_title(title, sizeof(title), &a, XS_SHOW_DEFAULT);
  check_str("smc: stale line", lines[9], "Temperatures (\xC2\xB0" "C): CPU 65, GPU 61, eDRAM 56, case 38 (stale)");
  check_str("smc: stale fan line", lines[10],
            "Fan target: 27 of 100 (the controller's own value); last reply 31 s ago, poll every 10 s");
  check_str("smc: stale title", title, "CPU 12%  MEM 96M  [65\xC2\xB0]");
  raw.replies = 32;
  check_int("smc: a new reply is ok again", xs_smc_update(&s, &raw, 132.0), XS_OK);
  a.smc = s;
  xs_format_menu(lines, &a);
  xs_format_title(title, sizeof(title), &a, XS_SHOW_DEFAULT);
  check_str("smc: ok line", lines[9], "Temperatures (\xC2\xB0" "C): CPU 65, GPU 61, eDRAM 56, case 38");
  check_str("smc: ok title", title, "CPU 12%  MEM 96M  65\xC2\xB0");
  {
    /* The text mode's sample line carries what was read, in hundredths, for the check against ioreg. */
    char sample[1024];
    xs_format_sample_line(sample, sizeof(sample), &a);
    check_int("smc: sample line has the hundredths, fan, replies, age, poll",
              strstr(sample, "smc ok reason 0 centi 6472 6093 5645 3750 fan 27 replies 32 age 0 every 10; title") != NULL, 1);
  }
  raw.have_seconds = 0;
  xs_smc_update(&s, &raw, 133.0);
  check_int("smc: no SMCSensorSeconds means 10 s", s.poll_seconds, 10);
  raw.temps = 0;
  check_int("smc: keys gone again is missing", xs_smc_update(&s, &raw, 134.0), XS_MISSING);
  check_int("smc: keys gone without SMCSensorSeconds is poll off", s.reason, XS_SMC_REASON_POLL_OFF);
  check_int("smc: missing has no hundredths", (long) s.centi[XS_SMC_CPU], 0);

  /* Path 2b: the poll on (SMCSensorSeconds), no reply published yet: not "poll off". */
  raw.have_seconds = 1;
  raw.seconds = 10;
  check_int("smc: poll on, no reply yet is missing", xs_smc_update(&s, &raw, 135.0), XS_MISSING);
  check_int("smc: poll on, no reply yet is waiting", s.reason, XS_SMC_REASON_WAITING);
  a.smc = s;
  xs_format_menu(lines, &a);
  xs_format_title(title, sizeof(title), &a, XS_SHOW_DEFAULT);
  check_str("smc: waiting line", lines[9], "Temperatures: no sensor data yet (XenonSMC's sensor poll is on, no reply so far)");
  check_str("smc: waiting fan line", lines[10], "Fan target: --");
  check_str("smc: waiting title (no temperature)", title, "CPU 12%  MEM 96M");
}

static void test_units(void) {
  char buf[32];

  xs_format_rate(buf, sizeof(buf), 512u);       check_str("rate 512", buf, "512 B/s");
  xs_format_rate(buf, sizeof(buf), 1229u);      check_str("rate 1229", buf, "1.2 KB/s");
  xs_format_rate(buf, sizeof(buf), 3565158u);   check_str("rate 3565158", buf, "3.4 MB/s");
  xs_format_size(buf, sizeof(buf), 512u);       check_str("size 512 MB", buf, "512 MB");
  xs_format_size(buf, sizeof(buf), 18637u);     check_str("size 18637 MB", buf, "18.2 GB");
  xs_format_uptime(buf, sizeof(buf), 1980ul);   check_str("uptime 33 min", buf, "33 min");
  xs_format_uptime(buf, sizeof(buf), 7620ul);   check_str("uptime 2 h 07 min", buf, "2 h 07 min");
  xs_format_uptime(buf, sizeof(buf), 273600ul); check_str("uptime 3 d 4 h", buf, "3 d 4 h");
}

static void test_layout(void) {
  int i;
  int separators = 0;

  for (i = 0; i < XS_MENU_LINES; i++) {
    separators += xs_menu_separator_at(i) ? 1 : 0;
  }
  check_int("layout: 13 lines with 2 separators", separators, 2);
}

/* The settings' rules: defaults, right values, wrong values back to the default. */
static void test_settings_rules(void) {
  xs_settings s;
  char        report[768];

  xs_settings_default(&s);
  check_int("settings: default interval 2 s", s.interval, 2);
  check_int("settings: default shows CPU, memory, temperature", s.show, XS_SHOW_CPU | XS_SHOW_MEM | XS_SHOW_TEMP);
  check_str("settings: default interface automatic", s.interface, "");

  /* Right values. */
  check_int("Interval \"5\" is set", xs_settings_apply(&s, XS_SET_INTERVAL, "5"), XS_PREF_SET);
  check_int("Interval 5 used", s.interval, 5);
  check_int("Interval \"10\" used", (xs_settings_apply(&s, XS_SET_INTERVAL, "10"), s.interval), 10);
  check_int("ShowCPU \"0\" (a boolean) is set", xs_settings_apply(&s, XS_SET_SHOW_CPU, "0"), XS_PREF_SET);
  check_int("ShowCPU off", xs_settings_is_shown(&s, XS_SET_SHOW_CPU), 0);
  check_int("ShowCPU \"YES\" (text) on", (xs_settings_apply(&s, XS_SET_SHOW_CPU, "YES"), xs_settings_is_shown(&s, XS_SET_SHOW_CPU)), 1);
  check_int("ShowMemory \"false\" off", (xs_settings_apply(&s, XS_SET_SHOW_MEM, "false"), xs_settings_is_shown(&s, XS_SET_SHOW_MEM)), 0);
  check_int("ShowNetwork \"1\" on", (xs_settings_apply(&s, XS_SET_SHOW_NET, "1"), xs_settings_is_shown(&s, XS_SET_SHOW_NET)), 1);
  check_int("NetworkInterface \"en1\" is set", xs_settings_apply(&s, XS_SET_INTERFACE, "en1"), XS_PREF_SET);
  check_str("NetworkInterface en1 used", s.interface, "en1");
  check_int("NetworkInterface \"bridge0\" is set", xs_settings_apply(&s, XS_SET_INTERFACE, "bridge0"), XS_PREF_SET);
  check_int("NetworkInterface \"\" (automatic) is set", xs_settings_apply(&s, XS_SET_INTERFACE, ""), XS_PREF_SET);
  check_str("NetworkInterface automatic used", s.interface, "");

  /* Wrong values: the default, and the value kept for the report. */
  xs_settings_apply(&s, XS_SET_INTERVAL, "5");
  check_int("Interval \"7\" is wrong", xs_settings_apply(&s, XS_SET_INTERVAL, "7"), XS_PREF_WRONG);
  check_int("Interval 7 gives the default 2", s.interval, 2);
  check_int("Interval \"0\" is wrong", xs_settings_apply(&s, XS_SET_INTERVAL, "0"), XS_PREF_WRONG);
  check_int("Interval \"-2\" is wrong", xs_settings_apply(&s, XS_SET_INTERVAL, "-2"), XS_PREF_WRONG);
  check_int("Interval \"2.5\" is wrong", xs_settings_apply(&s, XS_SET_INTERVAL, "2.5"), XS_PREF_WRONG);
  check_int("Interval \"abc\" is wrong", xs_settings_apply(&s, XS_SET_INTERVAL, "abc"), XS_PREF_WRONG);
  check_int("Interval \"<CFArray>\" is wrong", xs_settings_apply(&s, XS_SET_INTERVAL, "<CFArray>"), XS_PREF_WRONG);
  check_int("Interval \"0010\" is wrong", xs_settings_apply(&s, XS_SET_INTERVAL, "0010"), XS_PREF_WRONG);
  check_int("ShowCPU \"2\" is wrong", xs_settings_apply(&s, XS_SET_SHOW_CPU, "2"), XS_PREF_WRONG);
  check_int("ShowCPU wrong gives the default yes", xs_settings_is_shown(&s, XS_SET_SHOW_CPU), 1);
  check_int("ShowNetwork \"maybe\" is wrong", xs_settings_apply(&s, XS_SET_SHOW_NET, "maybe"), XS_PREF_WRONG);
  check_int("ShowNetwork wrong gives the default no", xs_settings_is_shown(&s, XS_SET_SHOW_NET), 0);
  xs_settings_apply(&s, XS_SET_INTERFACE, "en1");
  check_int("NetworkInterface \"en 0\" is wrong", xs_settings_apply(&s, XS_SET_INTERFACE, "en 0"), XS_PREF_WRONG);
  check_str("NetworkInterface wrong gives automatic", s.interface, "");
  check_int("NetworkInterface \"EN0\" is wrong", xs_settings_apply(&s, XS_SET_INTERFACE, "EN0"), XS_PREF_WRONG);
  check_int("NetworkInterface of 16 characters is wrong",
            xs_settings_apply(&s, XS_SET_INTERFACE, "abcdefghijklmno0"), XS_PREF_WRONG);
  check_int("NetworkInterface of 15 characters is set",
            xs_settings_apply(&s, XS_SET_INTERFACE, "abcdefghijklmn0"), XS_PREF_SET);
  check_int("NetworkInterface \"5\" (a number) is wrong", xs_settings_apply(&s, XS_SET_INTERFACE, "5"), XS_PREF_WRONG);
  check_int("NetworkInterface \"en\" (no unit) is wrong", xs_settings_apply(&s, XS_SET_INTERFACE, "en"), XS_PREF_WRONG);
  check_int("a missing key is the default", xs_settings_apply(&s, XS_SET_SHOW_TEMP, NULL), XS_PREF_DEFAULT);

  /* The report the text mode prints and the program logs. */
  xs_settings_default(&s);
  xs_settings_apply(&s, XS_SET_INTERVAL, "7");
  xs_settings_apply(&s, XS_SET_SHOW_CPU, "0");
  xs_settings_apply(&s, XS_SET_SHOW_MEM, NULL);
  xs_settings_apply(&s, XS_SET_SHOW_TEMP, NULL);
  xs_settings_apply(&s, XS_SET_SHOW_NET, "1");
  xs_settings_apply(&s, XS_SET_INTERFACE, "en 1");
  xs_settings_report(report, sizeof(report), &s);
  check_str("settings: report", report,
            "Interval 2 (wrong: \"7\"), ShowCPU no (set), ShowMemory yes (default), ShowTemperature yes (default), "
            "ShowNetwork yes (set), NetworkInterface automatic (wrong: \"en 1\")");
}

/* The values as the preferences give them (CoreFoundation types), as text. */
static void test_settings_values(void) {
  char        text[XS_PREF_TEXT];
  int         five = 5;
  int         minusTwo = -2;
  double      twoAndAHalf = 2.5;
  CFNumberRef number;
  CFArrayRef  array;
  CFDateRef   date;

  check_int("pref text: missing gives 0", xs_pref_text(NULL, text, sizeof(text)), 0);
  number = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &five);
  xs_pref_text(number, text, sizeof(text));
  check_str("pref text: the number 5", text, "5");
  CFRelease(number);
  number = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &minusTwo);
  xs_pref_text(number, text, sizeof(text));
  check_str("pref text: the number -2", text, "-2");
  CFRelease(number);
  number = CFNumberCreate(kCFAllocatorDefault, kCFNumberDoubleType, &twoAndAHalf);
  xs_pref_text(number, text, sizeof(text));
  check_str("pref text: the number 2.5", text, "2.5");
  CFRelease(number);
  xs_pref_text(kCFBooleanTrue, text, sizeof(text));
  check_str("pref text: the boolean yes", text, "1");
  xs_pref_text(kCFBooleanFalse, text, sizeof(text));
  check_str("pref text: the boolean no", text, "0");
  xs_pref_text(CFSTR("en3"), text, sizeof(text));
  check_str("pref text: a text", text, "en3");
  array = CFArrayCreate(kCFAllocatorDefault, NULL, 0, &kCFTypeArrayCallBacks);
  xs_pref_text(array, text, sizeof(text));
  check_str("pref text: an array", text, "<CFArray>");
  CFRelease(array);
  date = CFDateCreate(kCFAllocatorDefault, 0.0);
  xs_pref_text(date, text, sizeof(text));
  check_str("pref text: a date", text, "<CFDate>");
  CFRelease(date);
  xs_pref_text(CFSTR("an interface name far longer than any can be"), text, sizeof(text));
  check_str("pref text: a text too long", text, "<a text too long>");
}

/* The menu bar text with each switch. */
static void test_settings_title(void) {
  xs_all  a;
  char    title[64];
  char    buf[16];

  memset(&a, 0, sizeof(a));
  a.cpu.status = XS_OK;
  a.cpu.busy_permille = 123;
  a.mem.status = XS_OK;
  a.mem.used_mb = 96;
  a.net.status = XS_OK;
  a.net.in_bps = 1229;
  a.net.out_bps = 350;
  a.smc.status = XS_OK;
  a.smc.celsius[XS_SMC_CPU] = 65;

  xs_format_title(title, sizeof(title), &a, XS_SHOW_DEFAULT);
  check_str("title: default", title, "CPU 12%  MEM 96M  65\xC2\xB0");
  xs_format_title(title, sizeof(title), &a, XS_SHOW_CPU);
  check_str("title: CPU only", title, "CPU 12%");
  xs_format_title(title, sizeof(title), &a, XS_SHOW_MEM | XS_SHOW_NET);
  check_str("title: memory and network", title, "MEM 96M  NET 1.2K/350B");
  xs_format_title(title, sizeof(title), &a, XS_SHOW_CPU | XS_SHOW_MEM | XS_SHOW_TEMP | XS_SHOW_NET);
  check_str("title: all four", title, "CPU 12%  MEM 96M  NET 1.2K/350B  65\xC2\xB0");
  xs_format_title(title, sizeof(title), &a, 0);
  check_str("title: nothing switched on", title, "XenonStats");
  a.smc.status = XS_MISSING;
  xs_format_title(title, sizeof(title), &a, XS_SHOW_TEMP);
  check_str("title: only the temperature, and it is missing", title, "XenonStats");
  a.net.status = XS_WARMING;
  xs_format_title(title, sizeof(title), &a, XS_SHOW_NET);
  check_str("title: network measuring", title, "NET ..");
  a.net.status = XS_MISSING;
  xs_format_title(title, sizeof(title), &a, XS_SHOW_NET);
  check_str("title: network missing", title, "NET --");

  xs_format_rate_short(buf, sizeof(buf), 350u);       check_str("short rate 350", buf, "350B");
  xs_format_rate_short(buf, sizeof(buf), 1229u);      check_str("short rate 1229", buf, "1.2K");
  xs_format_rate_short(buf, sizeof(buf), 49152u);     check_str("short rate 49152", buf, "48K");
  xs_format_rate_short(buf, sizeof(buf), 3565158u);   check_str("short rate 3565158", buf, "3.4M");
  xs_format_rate_short(buf, sizeof(buf), 11534336u);  check_str("short rate 11534336", buf, "11M");
}

/* The settings part of the menu, and a choice in it. */
static void test_settings_menu(void) {
  xs_settings   s;
  xs_settings   before;
  xs_menu_entry e[XS_SETTING_ENTRIES];
  char          names[2][XS_IFNAME] = { "en0", "en1" };
  int           n;

  xs_settings_default(&s);
  n = xs_format_settings(e, XS_SETTING_ENTRIES, &s, names, 2, "en1");
  check_int("settings menu: 13 entries with two interfaces", n, 13);
  check_str("settings menu: interval item", e[0].title, "Update every 2 s");
  check_int("settings menu: interval item has a submenu", e[0].level, 0);
  check_int("settings menu: 2 s checked", e[1].checked, 1);
  check_int("settings menu: 5 s not checked", e[2].checked, 0);
  check_str("settings menu: 10 s", e[3].title, "10 s");
  check_str("settings menu: show item", e[4].title, "Show in the menu bar");
  check_int("settings menu: CPU checked", e[5].checked, 1);
  check_str("settings menu: temperature", e[7].title, "Temperature (while the sensors report)");
  check_int("settings menu: network not checked", e[8].checked, 0);
  check_str("settings menu: interface item", e[9].title, "Network interface: automatic (en1)");
  check_int("settings menu: automatic checked", e[10].checked, 1);
  check_str("settings menu: en0", e[11].title, "en0");
  check_int("settings menu: en1 not checked (automatic is)", e[12].checked, 0);

  /* Choices: each changes exactly its own setting. */
  before = s;
  check_int("choose 5 s changes the interval", xs_settings_choose(&s, &e[2]), XS_SET_INTERVAL);
  check_int("5 s in effect", s.interval, 5);
  check_int("5 s leaves the menu bar's figures", s.show, before.show);
  check_str("5 s leaves the interface", s.interface, before.interface);
  check_int("5 s is now set", s.state[XS_SET_INTERVAL], XS_PREF_SET);
  check_int("choose 5 s again changes nothing", xs_settings_choose(&s, &e[2]), -1);
  check_int("choose Network changes ShowNetwork", xs_settings_choose(&s, &e[8]), XS_SET_SHOW_NET);
  check_int("Network now shown", s.show, XS_SHOW_DEFAULT | XS_SHOW_NET);
  check_int("choose CPU changes ShowCPU", xs_settings_choose(&s, &e[5]), XS_SET_SHOW_CPU);
  check_int("CPU now not shown", s.show, XS_SHOW_MEM | XS_SHOW_TEMP | XS_SHOW_NET);
  check_int("choose en0 changes the interface", xs_settings_choose(&s, &e[11]), XS_SET_INTERFACE);
  check_str("en0 in effect", s.interface, "en0");
  check_int("en0 leaves the interval", s.interval, 5);
  check_int("choose automatic changes the interface", xs_settings_choose(&s, &e[10]), XS_SET_INTERFACE);
  check_str("automatic in effect", s.interface, "");
  check_int("automatic removes the key (default)", s.state[XS_SET_INTERFACE], XS_PREF_DEFAULT);
  check_int("an item with a submenu is no choice", xs_settings_choose(&s, &e[0]), -1);

  /* An interface set but not up: listed, checked, "not up". */
  xs_settings_apply(&s, XS_SET_INTERFACE, "en9");
  n = xs_format_settings(e, XS_SETTING_ENTRIES, &s, names, 2, "en9");
  check_int("settings menu: 14 entries with en9 not up", n, 14);
  check_str("settings menu: interface item names en9", e[9].title, "Network interface: en9");
  check_str("settings menu: en9 last", e[13].title, "en9 (not up)");
  check_int("settings menu: en9 checked", e[13].checked, 1);
  check_int("settings menu: automatic not checked", e[10].checked, 0);
  xs_settings_apply(&s, XS_SET_INTERFACE, NULL);
  n = xs_format_settings(e, XS_SETTING_ENTRIES, &s, names, 0, "");
  check_str("settings menu: automatic, none up", e[9].title, "Network interface: automatic (none up)");
}

/* Writing the preferences, through the same functions as the program, into a
   home of the test's own: `make test` sets CFFIXED_USER_HOME to build/test-home
   (CoreFoundation then keeps preferences there). Without it nothing is written
   and the case fails, so a run by hand never touches the real preferences. */
static void test_settings_write(void) {
  const char  *home = getenv("CFFIXED_USER_HOME");
  char        path[1024];
  struct stat info;
  xs_settings s;
  xs_settings back;
  int         which;
  int         written = 0;

  if ((home == NULL) || (strstr(home, "/build/test-home") == NULL)) {
    check_int("settings write: run by make test (CFFIXED_USER_HOME .../build/test-home)", 0, 1);
    return;
  }
  snprintf(path, sizeof(path), "%s/Library/Preferences/%s.plist", home, XS_APP_ID);

  xs_settings_default(&s);
  xs_settings_apply(&s, XS_SET_INTERVAL, "10");
  xs_settings_apply(&s, XS_SET_SHOW_CPU, "0");
  xs_settings_apply(&s, XS_SET_SHOW_TEMP, "0");
  xs_settings_apply(&s, XS_SET_SHOW_NET, "1");
  xs_settings_apply(&s, XS_SET_INTERFACE, "en3");
  for (which = 0; which < XS_SET_COUNT; which++) {
    written += (xs_settings_write(&s, which) == 0);
  }
  check_int("settings write: all six keys written", written, XS_SET_COUNT);
  check_int("settings write: the file is in the test's home", stat(path, &info) == 0, 1);

  xs_settings_read(&back);
  check_int("settings write: Interval 10 read back", back.interval, 10);
  check_int("settings write: the switches read back", back.show, XS_SHOW_MEM | XS_SHOW_NET);
  check_str("settings write: en3 read back", back.interface, "en3");
  check_int("settings write: every key set", back.state[0] + back.state[1] + back.state[2] + back.state[3] +
            back.state[4] + back.state[5], XS_SET_COUNT * XS_PREF_SET);

  s.interface[0] = '\0';   /* automatic: the key is removed */
  xs_settings_write(&s, XS_SET_INTERFACE);
  xs_settings_read(&back);
  check_int("settings write: automatic removes the key", back.state[XS_SET_INTERFACE], XS_PREF_DEFAULT);

  /* Leave nothing: every key removed, then the file. */
  for (which = 0; which < XS_SET_COUNT; which++) {
    CFStringRef key = CFStringCreateWithCString(kCFAllocatorDefault, xs_setting_key(which), kCFStringEncodingASCII);
    CFPreferencesSetAppValue(key, NULL, CFSTR(XS_APP_ID));
    CFRelease(key);
  }
  (void) CFPreferencesAppSynchronize(CFSTR(XS_APP_ID));
  (void) unlink(path);
  xs_settings_read(&back);
  check_int("settings write: all removed, all default", back.state[0] + back.state[1] + back.state[2] +
            back.state[3] + back.state[4] + back.state[5], XS_PREF_DEFAULT);
}

int main(void) {
  test_net();
  test_disk();
  test_smc();
  test_units();
  test_layout();
  test_settings_rules();
  test_settings_values();
  test_settings_title();
  test_settings_menu();
  test_settings_write();
  printf("%d cases, %d failed\n", cases, failures);
  return failures;
}
