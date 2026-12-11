/*
 * XenonStats: the settings (DESIGN.md, 5).
 *
 * Six keys in the program's own preferences domain, changed from the menu.
 * A missing key means its default; a value that is not one the menu offers
 * (a wrong type, a number out of the list, a name that cannot be an
 * interface) also means the default, and is remembered as "wrong" so the
 * text mode and the program's start can name it.
 *
 * The rules are plain C on text (xs_settings_apply), so the unit test checks
 * them with fixed values. xs_prefs.c reads and writes the real preferences
 * through CoreFoundation and turns each value into that text first
 * (xs_pref_text), so the program and the text mode use the same rules.
 */

#ifndef XS_SETTINGS_H
#define XS_SETTINGS_H

#include <stddef.h>

#include "xs_sources.h"

#define XS_APP_ID  "io.github.blub3.osx360.XenonStats"

/* The keys, in this order everywhere. */
enum {
  XS_SET_INTERVAL = 0,   /* "Interval": 2, 5 or 10 seconds; default 2 */
  XS_SET_SHOW_CPU,       /* "ShowCPU": yes/no; default yes */
  XS_SET_SHOW_MEM,       /* "ShowMemory": yes/no; default yes */
  XS_SET_SHOW_TEMP,      /* "ShowTemperature": yes/no; default yes (shown only while the values exist) */
  XS_SET_SHOW_NET,       /* "ShowNetwork": yes/no; default no */
  XS_SET_INTERFACE,      /* "NetworkInterface": a BSD name, or empty for automatic; default automatic */
  XS_SET_COUNT
};

/* What the menu bar shows: one bit per Show key (bit = 1 << (key - XS_SET_SHOW_CPU)). */
#define XS_SHOW_CPU      1u
#define XS_SHOW_MEM      2u
#define XS_SHOW_TEMP     4u
#define XS_SHOW_NET      8u
#define XS_SHOW_DEFAULT  (XS_SHOW_CPU | XS_SHOW_MEM | XS_SHOW_TEMP)

#define XS_INTERVAL_DEFAULT  2u

/* Where a value came from. */
typedef enum {
  XS_PREF_DEFAULT = 0,   /* the key is missing */
  XS_PREF_SET,           /* the key's value is used */
  XS_PREF_WRONG          /* the key has a value the program does not take: the default is used */
} xs_pref_state;

#define XS_PREF_TEXT  32   /* a value as text, for the rules and the report */

typedef struct {
  unsigned int   interval;                /* seconds: 2, 5 or 10 */
  unsigned int   show;                    /* XS_SHOW_ bits */
  char           interface[XS_IFNAME];    /* "" = automatic (the first one up) */
  xs_pref_state  state[XS_SET_COUNT];
  char           wrong[XS_SET_COUNT][XS_PREF_TEXT];  /* a wrong value as read */
} xs_settings;

const char   *xs_setting_key(int which);    /* "Interval", "ShowCPU", ...; NULL out of range */
void          xs_settings_default(xs_settings *s);

/* One key's value as text (NULL: the key is missing). Returns the state it ends in. */
xs_pref_state xs_settings_apply(xs_settings *s, int which, const char *text);

/* "Interval 2 (default), ShowCPU yes (default), ..., NetworkInterface automatic (wrong: "en 0")". */
void          xs_settings_report(char *buf, size_t size, const xs_settings *s);

/* 1 when a Show key's figure is switched on, else 0. */
unsigned int  xs_settings_is_shown(const xs_settings *s, int which);

/* The real preferences (xs_prefs.c, CoreFoundation). Read: every key of
   XS_APP_ID through xs_pref_text and xs_settings_apply. Write: one key after
   a choice in the menu, the interval as a number, a Show key as a boolean,
   the interface as text (automatic removes the key); 0 when written. */
void          xs_settings_read(xs_settings *s);
int           xs_settings_write(const xs_settings *s, int which);
/* A preference value (a CFTypeRef, or NULL) as the text the rules take:
   a number in decimal ("5", "2.5"), a boolean as "1" or "0", a text as it is,
   any other type as "<CFArray>" and so on. Returns 0 for NULL (missing), else 1. */
int           xs_pref_text(const void *value, char *buf, size_t size);

/* The settings part of the menu: three items, each with a submenu of choices.
   The program builds its NSMenuItems from these entries and the text mode
   prints them, so both show the same. */
#define XS_NET_LIST_MAX      8
#define XS_ENTRY_TITLE       64
#define XS_SETTING_ENTRIES   (1 + 3 + 1 + 4 + 1 + 1 + XS_NET_LIST_MAX + 1)

typedef struct {
  int           level;        /* 0: an item of the menu, with a submenu; 1: a choice in that submenu */
  int           checked;      /* a choice that is in effect now */
  int           setting;      /* XS_SET_... */
  unsigned int  value;        /* the interval's seconds for an interval choice */
  char          name[XS_IFNAME];  /* the interface of an interface choice; "" = automatic */
  char          title[XS_ENTRY_TITLE];
} xs_menu_entry;

/* names: the interfaces that are up (xs_net_list); now_name: the one the
   network line shows now ("" if none). Returns the number of entries. */
int  xs_format_settings(xs_menu_entry *e, int max, const xs_settings *s,
                        char names[][XS_IFNAME], int count, const char *now_name);

/* A choice from the menu: change the setting it names. Returns the key that
   changed (XS_SET_...), or -1 when nothing changed. */
int  xs_settings_choose(xs_settings *s, const xs_menu_entry *e);

/* The interfaces that are up and not loopback, by their link entry (xs_net.c). */
int  xs_net_list(char names[][XS_IFNAME], int max);

#endif /* XS_SETTINGS_H */
