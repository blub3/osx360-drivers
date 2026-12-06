/*
 * XenonStats: text for the menu bar and the menu, from the readings.
 *
 * Plain C into the caller's buffer, no allocation, so it can be tested with
 * fixed readings. ASCII only. See DESIGN.md, 2.
 */

#ifndef XS_FORMAT_H
#define XS_FORMAT_H

#include <stddef.h>

#include "xs_sources.h"

/* The menu bar: "CPU 12%  MEM 96M". */
void xs_format_title(char *buf, size_t size, const xs_cpu *cpu, const xs_mem *mem);

/* The menu's lines. */
void xs_format_cpu_line(char *buf, size_t size, const xs_cpu *cpu);
void xs_format_cpu_count_line(char *buf, size_t size, const xs_cpu *cpu);
void xs_format_mem_line(char *buf, size_t size, const xs_mem *mem);
void xs_format_mem_detail_line(char *buf, size_t size, const xs_mem *mem);

/* One line of --sample: every figure, with one decimal where there is one. */
void xs_format_sample_line(char *buf, size_t size, const xs_cpu *cpu, const xs_mem *mem);

#endif /* XS_FORMAT_H */
