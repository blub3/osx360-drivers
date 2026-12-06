/*
 * XenonStats: the unit test (`make test`). A separate program, never linked
 * into XenonStats: it feeds fixed raw values to the pure parts of the sources
 * (xs_net_update, xs_disk_update_rate, xs_smc_update) and to the formatter,
 * and checks the results. The fixed values exist only here; the program
 * itself never shows a value it did not read.
 *
 * Exit status: the number of failed cases.
 */

#include <stdio.h>
#include <string.h>

#include "../src/xs_sources.h"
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
  xs_format_title(title, sizeof(title), &a);
  check_str("smc: no driver line", lines[9], "Temperatures: no sensor data (no XenonSMC driver on this machine)");
  check_str("smc: no driver fan line", lines[10], "Fan target: --");
  check_str("smc: no driver title (no temperature)", title, "CPU 12%  MEM 96M");

  /* Path 2: the driver without the keys (poll off). */
  raw.driver = 1;
  check_int("smc: poll off is missing", xs_smc_update(&s, &raw, 0.0), XS_MISSING);
  a.smc = s;
  xs_format_menu(lines, &a);
  xs_format_title(title, sizeof(title), &a);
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
  xs_format_title(title, sizeof(title), &a);
  check_str("smc: stale line", lines[9], "Temperatures (\xC2\xB0" "C): CPU 65, GPU 61, eDRAM 56, case 38 (stale)");
  check_str("smc: stale fan line", lines[10],
            "Fan target: 27 of 100 (the controller's own value); last reply 31 s ago, poll every 10 s");
  check_str("smc: stale title", title, "CPU 12%  MEM 96M  [65\xC2\xB0]");
  raw.replies = 32;
  check_int("smc: a new reply is ok again", xs_smc_update(&s, &raw, 132.0), XS_OK);
  a.smc = s;
  xs_format_menu(lines, &a);
  xs_format_title(title, sizeof(title), &a);
  check_str("smc: ok line", lines[9], "Temperatures (\xC2\xB0" "C): CPU 65, GPU 61, eDRAM 56, case 38");
  check_str("smc: ok title", title, "CPU 12%  MEM 96M  65\xC2\xB0");
  raw.have_seconds = 0;
  xs_smc_update(&s, &raw, 133.0);
  check_int("smc: no SMCSensorSeconds means 10 s", s.poll_seconds, 10);
  raw.temps = 0;
  check_int("smc: keys gone again is missing", xs_smc_update(&s, &raw, 134.0), XS_MISSING);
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

int main(void) {
  test_net();
  test_disk();
  test_smc();
  test_units();
  test_layout();
  printf("%d cases, %d failed\n", cases, failures);
  return failures;
}
