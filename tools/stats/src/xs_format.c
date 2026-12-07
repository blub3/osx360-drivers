/*
 * XenonStats: text for the menu bar and the menu, from the readings.
 * See xs_format.h and DESIGN.md, 2.
 */

#include <stdio.h>
#include <string.h>

#include "xs_format.h"

#define XS_DEGREE "\xC2\xB0"   /* the degree sign in UTF-8 */

/* The menu's layout: these lines are separators. */
#define XS_MENU_SEPARATOR_1  8
#define XS_MENU_SEPARATOR_2  11

static unsigned int xs_percent(unsigned int permille) {
  return (permille + 5u) / 10u;
}

int xs_menu_separator_at(int line) {
  return (line == XS_MENU_SEPARATOR_1) || (line == XS_MENU_SEPARATOR_2);
}

void xs_format_rate(char *buf, size_t size, unsigned int bps) {
  unsigned int tenths;

  if (bps < 1024u) {
    snprintf(buf, size, "%u B/s", bps);
  } else if (bps < 1048576u) {
    tenths = (unsigned int) ((((double) bps * 10.0) / 1024.0) + 0.5);
    snprintf(buf, size, "%u.%u KB/s", tenths / 10u, tenths % 10u);
  } else {
    tenths = (unsigned int) ((((double) bps * 10.0) / 1048576.0) + 0.5);
    snprintf(buf, size, "%u.%u MB/s", tenths / 10u, tenths % 10u);
  }
}

void xs_format_size(char *buf, size_t size, unsigned int mb) {
  unsigned int tenths;

  if (mb < 1024u) {
    snprintf(buf, size, "%u MB", mb);
  } else {
    tenths = (unsigned int) ((((double) mb * 10.0) / 1024.0) + 0.5);
    snprintf(buf, size, "%u.%u GB", tenths / 10u, tenths % 10u);
  }
}

void xs_format_uptime(char *buf, size_t size, unsigned long seconds) {
  unsigned long minutes = seconds / 60ul;
  unsigned long hours   = minutes / 60ul;
  unsigned long days    = hours / 24ul;

  if (hours == 0) {
    snprintf(buf, size, "%lu min", minutes);
  } else if (days == 0) {
    snprintf(buf, size, "%lu h %02lu min", hours, minutes % 60ul);
  } else {
    snprintf(buf, size, "%lu d %lu h", days, hours % 24ul);
  }
}

void xs_format_rate_short(char *buf, size_t size, unsigned int bps) {
  unsigned int tenths;

  if (bps < 1024u) {
    snprintf(buf, size, "%uB", bps);
    return;
  }
  if (bps < 1048576u) {
    tenths = (unsigned int) ((((double) bps * 10.0) / 1024.0) + 0.5);
    if (tenths < 100u) {
      snprintf(buf, size, "%u.%uK", tenths / 10u, tenths % 10u);
    } else {
      snprintf(buf, size, "%uK", (tenths + 5u) / 10u);
    }
    return;
  }
  tenths = (unsigned int) ((((double) bps * 10.0) / 1048576.0) + 0.5);
  if (tenths < 100u) {
    snprintf(buf, size, "%u.%uM", tenths / 10u, tenths % 10u);
  } else {
    snprintf(buf, size, "%uM", (tenths + 5u) / 10u);
  }
}

/* One part of the menu bar text, after two spaces when it is not the first. */
static void xs_title_add(char *buf, size_t size, const char *part) {
  size_t used = strlen(buf);

  snprintf(buf + used, size - used, "%s%s", (used == 0) ? "" : "  ", part);
}

void xs_format_title(char *buf, size_t size, const xs_all *a, unsigned int show) {
  char part[40];
  char in[16];
  char out[16];

  buf[0] = '\0';

  if ((show & XS_SHOW_CPU) != 0) {
    switch (a->cpu.status) {
      case XS_OK:      snprintf(part, sizeof(part), "CPU %u%%", xs_percent(a->cpu.busy_permille)); break;
      case XS_STALE:   snprintf(part, sizeof(part), "CPU [%u%%]", xs_percent(a->cpu.busy_permille)); break;
      case XS_WARMING: snprintf(part, sizeof(part), "CPU .."); break;
      default:         snprintf(part, sizeof(part), "CPU --"); break;
    }
    xs_title_add(buf, size, part);
  }

  if ((show & XS_SHOW_MEM) != 0) {
    switch (a->mem.status) {
      case XS_OK:      snprintf(part, sizeof(part), "MEM %uM", a->mem.used_mb); break;
      case XS_WARMING: snprintf(part, sizeof(part), "MEM .."); break;
      default:         snprintf(part, sizeof(part), "MEM --"); break;
    }
    xs_title_add(buf, size, part);
  }

  if ((show & XS_SHOW_NET) != 0) {
    switch (a->net.status) {
      case XS_OK:
        xs_format_rate_short(in, sizeof(in), a->net.in_bps);
        xs_format_rate_short(out, sizeof(out), a->net.out_bps);
        snprintf(part, sizeof(part), "NET %s/%s", in, out);
        break;
      case XS_WARMING: snprintf(part, sizeof(part), "NET .."); break;
      default:         snprintf(part, sizeof(part), "NET --"); break;
    }
    xs_title_add(buf, size, part);
  }

  // The temperature only while it exists; nothing at all when it is missing.
  if ((show & XS_SHOW_TEMP) != 0) {
    if (a->smc.status == XS_OK) {
      snprintf(part, sizeof(part), "%d" XS_DEGREE, a->smc.celsius[XS_SMC_CPU]);
      xs_title_add(buf, size, part);
    } else if (a->smc.status == XS_STALE) {
      snprintf(part, sizeof(part), "[%d" XS_DEGREE "]", a->smc.celsius[XS_SMC_CPU]);
      xs_title_add(buf, size, part);
    }
  }

  if (buf[0] == '\0') {
    snprintf(buf, size, "%s", XS_TITLE_EMPTY);
  }
}

static void xs_line_cpu(char *buf, size_t size, const xs_cpu *cpu) {
  switch (cpu->status) {
    case XS_OK:
      snprintf(buf, size, "Processor: %u%% (user %u%%, system %u%%)", xs_percent(cpu->busy_permille),
               xs_percent(cpu->user_permille), xs_percent(cpu->system_permille));
      break;
    case XS_STALE:
      snprintf(buf, size, "Processor: %u%% (no new ticks in the last interval)", xs_percent(cpu->busy_permille));
      break;
    case XS_WARMING: snprintf(buf, size, "Processor: measuring"); break;
    case XS_MISSING: snprintf(buf, size, "Processor: not available"); break;
    default:         snprintf(buf, size, "Processor: error %d", cpu->error); break;
  }
}

static void xs_line_processors(char *buf, size_t size, const xs_cpu *cpu, const xs_load *load) {
  char counts[64];
  char loads[64];

  if (cpu->configured == 0) {
    snprintf(counts, sizeof(counts), "processors: number not known");
  } else {
    snprintf(counts, sizeof(counts), "%u of %u processor%s running", cpu->running, cpu->configured,
             (cpu->configured == 1) ? "" : "s");
  }
  if (load->status == XS_OK) {
    snprintf(loads, sizeof(loads), "load %u.%02u, %u.%02u, %u.%02u",
             load->load100[0] / 100u, load->load100[0] % 100u, load->load100[1] / 100u,
             load->load100[1] % 100u, load->load100[2] / 100u, load->load100[2] % 100u);
  } else {
    snprintf(loads, sizeof(loads), "load --");
  }
  snprintf(buf, size, "%s; %s", counts, loads);
}

static void xs_line_mem(char *buf, size_t size, const xs_mem *mem) {
  switch (mem->status) {
    case XS_OK:      snprintf(buf, size, "Memory: %u MB in use of %u MB", mem->used_mb, mem->total_mb); break;
    case XS_WARMING: snprintf(buf, size, "Memory: measuring"); break;
    case XS_MISSING: snprintf(buf, size, "Memory: not available"); break;
    default:         snprintf(buf, size, "Memory: error %d", mem->error); break;
  }
}

static void xs_line_mem_detail(char *buf, size_t size, const xs_mem *mem) {
  if (mem->status == XS_OK) {
    snprintf(buf, size, "wired %u, active %u, inactive %u, free %u (MB)",
             mem->wired_mb, mem->active_mb, mem->inactive_mb, mem->free_mb);
  } else {
    snprintf(buf, size, "wired, active, inactive, free: --");
  }
}

static void xs_line_net(char *buf, size_t size, const xs_net *net) {
  char in[24];
  char out[24];

  switch (net->status) {
    case XS_OK:
      xs_format_rate(in, sizeof(in), net->in_bps);
      xs_format_rate(out, sizeof(out), net->out_bps);
      snprintf(buf, size, "Network (%s): in %s, out %s", net->name, in, out);
      break;
    case XS_WARMING:
      snprintf(buf, size, "Network (%s): measuring", (net->name[0] != '\0') ? net->name : "..");
      break;
    case XS_MISSING:
      if (net->name[0] != '\0') {
        snprintf(buf, size, "Network (%s): not found, or down", net->name);
      } else {
        snprintf(buf, size, "Network: no interface up");
      }
      break;
    default:
      snprintf(buf, size, "Network: error %d", net->error);
      break;
  }
}

static void xs_line_disk_space(char *buf, size_t size, const xs_disk *disk) {
  char used[24];
  char total[24];
  char avail[24];

  switch (disk->status) {
    case XS_OK:
      xs_format_size(used, sizeof(used), disk->used_mb);
      xs_format_size(total, sizeof(total), disk->total_mb);
      xs_format_size(avail, sizeof(avail), disk->free_mb);
      snprintf(buf, size, "Disk (/): %s used of %s, %s free", used, total, avail);
      break;
    case XS_WARMING: snprintf(buf, size, "Disk (/): measuring"); break;
    case XS_MISSING: snprintf(buf, size, "Disk (/): not available"); break;
    default:         snprintf(buf, size, "Disk (/): error %d", disk->error); break;
  }
}

static void xs_line_disk_rate(char *buf, size_t size, const xs_disk *disk) {
  char        readRate[24];
  char        writeRate[24];
  const char  *device = (disk->device[0] != '\0') ? disk->device : "/";

  switch (disk->rate_status) {
    case XS_OK:
      xs_format_rate(readRate, sizeof(readRate), disk->read_bps);
      xs_format_rate(writeRate, sizeof(writeRate), disk->write_bps);
      snprintf(buf, size, "Disk %s: read %s, write %s", device, readRate, writeRate);
      break;
    case XS_WARMING:
      snprintf(buf, size, "Disk %s: throughput measuring", device);
      break;
    case XS_MISSING:
      snprintf(buf, size, "Disk %s: no throughput (its driver publishes no statistics)", device);
      break;
    default:
      snprintf(buf, size, "Disk %s: throughput error", device);
      break;
  }
}

static void xs_line_uptime(char *buf, size_t size, const xs_load *load) {
  char up[32];

  if (load->status == XS_OK) {
    xs_format_uptime(up, sizeof(up), load->uptime_s);
    snprintf(buf, size, "Up %s", up);
  } else {
    snprintf(buf, size, "Up: --");
  }
}

static void xs_line_temps(char *buf, size_t size, const xs_smc *smc) {
  switch (smc->status) {
    case XS_OK:
    case XS_STALE:
      snprintf(buf, size, "Temperatures (" XS_DEGREE "C): CPU %d, GPU %d, eDRAM %d, case %d%s",
               smc->celsius[XS_SMC_CPU], smc->celsius[XS_SMC_GPU], smc->celsius[XS_SMC_EDRAM],
               smc->celsius[XS_SMC_CHASSIS], (smc->status == XS_STALE) ? " (stale)" : "");
      break;
    case XS_MISSING:
      if (smc->reason == XS_SMC_REASON_NO_DRIVER) {
        snprintf(buf, size, "Temperatures: no sensor data (no XenonSMC driver on this machine)");
      } else if (smc->reason == XS_SMC_REASON_WAITING) {
        snprintf(buf, size, "Temperatures: no sensor data yet (XenonSMC's sensor poll is on, no reply so far)");
      } else {
        snprintf(buf, size, "Temperatures: no sensor data (XenonSMC's sensor poll is off)");
      }
      break;
    case XS_WARMING: snprintf(buf, size, "Temperatures: measuring"); break;
    default:         snprintf(buf, size, "Temperatures: error %d", smc->error); break;
  }
}

static void xs_line_fan(char *buf, size_t size, const xs_smc *smc) {
  if (((smc->status == XS_OK) || (smc->status == XS_STALE)) && (smc->fan_raw >= 0)) {
    snprintf(buf, size, "Fan target: %d of 100 (the controller's own value); last reply %u s ago, poll every %u s",
             smc->fan_raw, smc->reply_age, smc->poll_seconds);
  } else if ((smc->status == XS_OK) || (smc->status == XS_STALE)) {
    snprintf(buf, size, "Fan target: --; last reply %u s ago, poll every %u s", smc->reply_age, smc->poll_seconds);
  } else {
    snprintf(buf, size, "Fan target: --");
  }
}

static void xs_line_self(char *buf, size_t size, const xs_self *self) {
  if (self->status == XS_OK) {
    snprintf(buf, size, "XenonStats itself: %.2f%% of a processor (%.1f s in %.0f min; %lu samples, %lu text changes)",
             self->share_percent, self->used_s, self->elapsed_s / 60.0, self->samples, self->changes);
  } else {
    snprintf(buf, size, "XenonStats itself: measuring");
  }
}

void xs_format_menu(char lines[XS_MENU_LINES][XS_LINE], const xs_all *a) {
  xs_line_cpu(lines[0], XS_LINE, &a->cpu);
  xs_line_processors(lines[1], XS_LINE, &a->cpu, &a->load);
  xs_line_mem(lines[2], XS_LINE, &a->mem);
  xs_line_mem_detail(lines[3], XS_LINE, &a->mem);
  xs_line_net(lines[4], XS_LINE, &a->net);
  xs_line_disk_space(lines[5], XS_LINE, &a->disk);
  xs_line_disk_rate(lines[6], XS_LINE, &a->disk);
  xs_line_uptime(lines[7], XS_LINE, &a->load);
  snprintf(lines[XS_MENU_SEPARATOR_1], XS_LINE, "-");
  xs_line_temps(lines[9], XS_LINE, &a->smc);
  xs_line_fan(lines[10], XS_LINE, &a->smc);
  snprintf(lines[XS_MENU_SEPARATOR_2], XS_LINE, "-");
  xs_line_self(lines[12], XS_LINE, &a->self);
}

static const char *xs_status_name(xs_status status) {
  switch (status) {
    case XS_OK:      return "ok";
    case XS_WARMING: return "warming";
    case XS_MISSING: return "missing";
    case XS_STALE:   return "stale";
    default:         return "failed";
  }
}

void xs_format_sample_line(char *buf, size_t size, const xs_all *a) {
  char title[64];

  xs_format_title(title, sizeof(title), a, XS_SHOW_DEFAULT);
  snprintf(buf, size,
           "cpu %s %u.%u%% (user %u.%u%%, system %u.%u%%; %u ticks; %u of %u running); "
           "mem %s %u MB in use of %u MB (wired %u, active %u, inactive %u, free %u); "
           "load %s %u.%02u %u.%02u %u.%02u up %lu s; "
           "net %s %s in %u B/s out %u B/s (counters %u %u); "
           "disk %s %s free %u MB used %u MB of %u MB; rate %s read %u B/s write %u B/s (counters %llu %llu); "
           "smc %s reason %d centi %u %u %u %u fan %d replies %u age %u every %u; title \"%s\"",
           xs_status_name(a->cpu.status), a->cpu.busy_permille / 10u, a->cpu.busy_permille % 10u,
           a->cpu.user_permille / 10u, a->cpu.user_permille % 10u,
           a->cpu.system_permille / 10u, a->cpu.system_permille % 10u,
           a->cpu.ticks, a->cpu.running, a->cpu.configured,
           xs_status_name(a->mem.status), a->mem.used_mb, a->mem.total_mb, a->mem.wired_mb,
           a->mem.active_mb, a->mem.inactive_mb, a->mem.free_mb,
           xs_status_name(a->load.status), a->load.load100[0] / 100u, a->load.load100[0] % 100u,
           a->load.load100[1] / 100u, a->load.load100[1] % 100u,
           a->load.load100[2] / 100u, a->load.load100[2] % 100u, a->load.uptime_s,
           xs_status_name(a->net.status), a->net.name, a->net.in_bps, a->net.out_bps,
           a->net.in_total, a->net.out_total,
           xs_status_name(a->disk.status), a->disk.device, a->disk.free_mb, a->disk.used_mb, a->disk.total_mb,
           xs_status_name(a->disk.rate_status), a->disk.read_bps, a->disk.write_bps,
           a->disk.read_total, a->disk.write_total,
           xs_status_name(a->smc.status), a->smc.reason,
           a->smc.centi[XS_SMC_CPU], a->smc.centi[XS_SMC_GPU], a->smc.centi[XS_SMC_EDRAM], a->smc.centi[XS_SMC_CHASSIS],
           a->smc.fan_raw, a->smc.have_replies ? a->smc.last_replies : 0u, a->smc.reply_age, a->smc.poll_seconds, title);
}
