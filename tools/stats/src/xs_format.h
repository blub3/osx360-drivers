/*
 * XenonStats: text for the menu bar and the menu, from the readings.
 *
 * Plain C into the caller's buffers, no allocation, so it can be tested with
 * fixed readings. UTF-8 (only the degree sign is not ASCII). The menu and
 * the text mode (`XenonStats --menu`) both take their lines from
 * xs_format_menu, so the text mode shows exactly what the menu shows.
 * See DESIGN.md, 2.
 */

#ifndef XS_FORMAT_H
#define XS_FORMAT_H

#include <stddef.h>

#include "xs_sources.h"
#include "xs_settings.h"

#define XS_LINE         160
#define XS_MENU_LINES   13
#define XS_MENU_QUIT    "Quit XenonStats"   /* the last item, after a separator */

/* The menu bar, the figures that show (XS_SHOW_ bits) in this order:
   "CPU 12%  MEM 96M  NET 1.2K/350B  65°". The temperature only while it
   exists; "XenonStats" when nothing is left to show, so the item stays
   there to be clicked. */
#define XS_TITLE_EMPTY  "XenonStats"
void xs_format_title(char *buf, size_t size, const xs_all *a, unsigned int show);

/* The menu's lines, top to bottom; xs_menu_separator_at(i) marks the separators
   (their text is "-"). The layout never changes. */
void xs_format_menu(char lines[XS_MENU_LINES][XS_LINE], const xs_all *a);
int  xs_menu_separator_at(int line);

/* Units. */
void xs_format_rate(char *buf, size_t size, unsigned int bytes_per_second);  /* "512 B/s", "1.2 KB/s", "3.4 MB/s" */
void xs_format_rate_short(char *buf, size_t size, unsigned int bytes_per_second);  /* "350B", "1.2K", "48K", "3.4M", "11M" */
void xs_format_size(char *buf, size_t size, unsigned int mb);                /* "512 MB", "18.2 GB" */
void xs_format_uptime(char *buf, size_t size, unsigned long seconds);        /* "33 min", "2 h 07 min", "3 d 4 h" */

/* One line of --sample: every figure and the raw counters, for comparisons. */
void xs_format_sample_line(char *buf, size_t size, const xs_all *a);

#endif /* XS_FORMAT_H */
