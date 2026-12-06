/*
 * XenonStats: text for the menu bar and the menu, from the readings.
 * See xs_format.h and DESIGN.md, 2.
 */

#include <stdio.h>

#include "xs_format.h"

static unsigned int xs_percent(unsigned int permille) {
  return (permille + 5u) / 10u;
}

void xs_format_title(char *buf, size_t size, const xs_cpu *cpu, const xs_mem *mem) {
  char cpu_part[16];
  char mem_part[16];

  switch (cpu->status) {
    case XS_OK:
      snprintf(cpu_part, sizeof(cpu_part), "%u%%", xs_percent(cpu->busy_permille));
      break;
    case XS_STALE:
      snprintf(cpu_part, sizeof(cpu_part), "[%u%%]", xs_percent(cpu->busy_permille));
      break;
    case XS_WARMING:
      snprintf(cpu_part, sizeof(cpu_part), "..");
      break;
    default:
      snprintf(cpu_part, sizeof(cpu_part), "--");
      break;
  }

  switch (mem->status) {
    case XS_OK:
      snprintf(mem_part, sizeof(mem_part), "%uM", mem->used_mb);
      break;
    case XS_WARMING:
      snprintf(mem_part, sizeof(mem_part), "..");
      break;
    default:
      snprintf(mem_part, sizeof(mem_part), "--");
      break;
  }

  snprintf(buf, size, "CPU %s  MEM %s", cpu_part, mem_part);
}

void xs_format_cpu_line(char *buf, size_t size, const xs_cpu *cpu) {
  switch (cpu->status) {
    case XS_OK:
      snprintf(buf, size, "Processor: %u%% (user %u%%, system %u%%)",
               xs_percent(cpu->busy_permille), xs_percent(cpu->user_permille),
               xs_percent(cpu->system_permille));
      break;
    case XS_STALE:
      snprintf(buf, size, "Processor: %u%% (no new ticks in the last interval)",
               xs_percent(cpu->busy_permille));
      break;
    case XS_WARMING:
      snprintf(buf, size, "Processor: measuring");
      break;
    case XS_MISSING:
      snprintf(buf, size, "Processor: not available");
      break;
    default:
      snprintf(buf, size, "Processor: error %d", cpu->error);
      break;
  }
}

void xs_format_cpu_count_line(char *buf, size_t size, const xs_cpu *cpu) {
  if (cpu->configured == 0) {
    snprintf(buf, size, "Processors: number not known");
  } else {
    snprintf(buf, size, "%u of %u processor%s running", cpu->running, cpu->configured,
             (cpu->configured == 1) ? "" : "s");
  }
}

void xs_format_mem_line(char *buf, size_t size, const xs_mem *mem) {
  switch (mem->status) {
    case XS_OK:
      snprintf(buf, size, "Memory: %u MB in use of %u MB", mem->used_mb, mem->total_mb);
      break;
    case XS_WARMING:
      snprintf(buf, size, "Memory: measuring");
      break;
    case XS_MISSING:
      snprintf(buf, size, "Memory: not available");
      break;
    default:
      snprintf(buf, size, "Memory: error %d", mem->error);
      break;
  }
}

void xs_format_mem_detail_line(char *buf, size_t size, const xs_mem *mem) {
  if (mem->status == XS_OK) {
    snprintf(buf, size, "wired %u, active %u, inactive %u, free %u (MB)",
             mem->wired_mb, mem->active_mb, mem->inactive_mb, mem->free_mb);
  } else {
    snprintf(buf, size, "wired, active, inactive, free: --");
  }
}

void xs_format_sample_line(char *buf, size_t size, const xs_cpu *cpu, const xs_mem *mem) {
  char title[64];
  char cpu_part[128];
  char mem_part[128];

  xs_format_title(title, sizeof(title), cpu, mem);

  if (cpu->status == XS_OK) {
    snprintf(cpu_part, sizeof(cpu_part), "cpu %u.%u%% (user %u.%u%%, system %u.%u%%; %u ticks; %u of %u running)",
             cpu->busy_permille / 10u, cpu->busy_permille % 10u,
             cpu->user_permille / 10u, cpu->user_permille % 10u,
             cpu->system_permille / 10u, cpu->system_permille % 10u,
             cpu->ticks, cpu->running, cpu->configured);
  } else {
    xs_format_cpu_line(cpu_part, sizeof(cpu_part), cpu);
  }

  if (mem->status == XS_OK) {
    snprintf(mem_part, sizeof(mem_part), "mem %u MB in use of %u MB (wired %u, active %u, inactive %u, free %u)",
             mem->used_mb, mem->total_mb, mem->wired_mb, mem->active_mb, mem->inactive_mb, mem->free_mb);
  } else {
    xs_format_mem_line(mem_part, sizeof(mem_part), mem);
  }

  snprintf(buf, size, "%s; %s; title \"%s\"", cpu_part, mem_part, title);
}
