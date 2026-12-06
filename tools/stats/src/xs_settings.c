/*
 * XenonStats: the settings' rules, the report and the menu's settings part.
 * Plain C on text; see xs_settings.h and DESIGN.md, 5.
 */

#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "xs_settings.h"

static const char *const xs_keys[XS_SET_COUNT] = {
  "Interval", "ShowCPU", "ShowMemory", "ShowTemperature", "ShowNetwork", "NetworkInterface"
};

/* The choices the menu offers for the interval. */
static const unsigned int xs_intervals[3] = { 2u, 5u, 10u };

/* The Show keys' titles in the menu, in key order. */
static const char *const xs_show_titles[4] = {
  "CPU", "Memory", "Temperature (while the sensors report)", "Network"
};

const char *xs_setting_key(int which) {
  return ((which >= 0) && (which < XS_SET_COUNT)) ? xs_keys[which] : NULL;
}

static unsigned int xs_show_bit(int which) {
  return 1u << (unsigned int) (which - XS_SET_SHOW_CPU);
}

static int xs_is_show(int which) {
  return (which >= XS_SET_SHOW_CPU) && (which <= XS_SET_SHOW_NET);
}

void xs_settings_default(xs_settings *s) {
  memset(s, 0, sizeof(*s));
  s->interval = XS_INTERVAL_DEFAULT;
  s->show     = XS_SHOW_DEFAULT;
}

unsigned int xs_settings_is_shown(const xs_settings *s, int which) {
  return (xs_is_show(which) && ((s->show & xs_show_bit(which)) != 0)) ? 1u : 0u;
}

/* 2, 5 or 10, written as digits only ("5"; a number from the preferences
   arrives as "5", a fraction as "2.5"). Returns 0 for anything else. */
static unsigned int xs_parse_interval(const char *text) {
  unsigned int  value = 0;
  size_t        i;
  size_t        length = strlen(text);

  if ((length == 0) || (length > 3)) {
    return 0;
  }
  for (i = 0; i < length; i++) {
    if (!isdigit((unsigned char) text[i])) {
      return 0;
    }
    value = (value * 10u) + (unsigned int) (text[i] - '0');
  }
  for (i = 0; i < sizeof(xs_intervals) / sizeof(xs_intervals[0]); i++) {
    if (value == xs_intervals[i]) {
      return value;
    }
  }
  return 0;
}

/* yes/no as a boolean ("1", "0"), or as text: YES, NO, true, false (any case).
   Returns 1 or 0, or -1 for anything else. */
static int xs_parse_yes_no(const char *text) {
  if ((strcmp(text, "1") == 0) || (strcasecmp(text, "yes") == 0) || (strcasecmp(text, "true") == 0)) {
    return 1;
  }
  if ((strcmp(text, "0") == 0) || (strcasecmp(text, "no") == 0) || (strcasecmp(text, "false") == 0)) {
    return 0;
  }
  return -1;
}

/* A BSD interface name: lower-case letters, then digits, 2 to 15 characters
   ("en0", "fw0", "bridge0"). "" is automatic. Returns 1 when it can be one. */
static int xs_valid_interface(const char *text) {
  size_t  length = strlen(text);
  size_t  i = 0;

  if ((length < 2) || (length >= XS_IFNAME)) {
    return 0;
  }
  while ((i < length) && (text[i] >= 'a') && (text[i] <= 'z')) {
    i++;
  }
  if ((i == 0) || (i == length)) {
    return 0;
  }
  while ((i < length) && (text[i] >= '0') && (text[i] <= '9')) {
    i++;
  }
  return i == length;
}

xs_pref_state xs_settings_apply(xs_settings *s, int which, const char *text) {
  unsigned int  interval;
  int           yes;
  int           good = 0;

  if ((which < 0) || (which >= XS_SET_COUNT)) {
    return XS_PREF_DEFAULT;
  }
  s->wrong[which][0] = '\0';

  // First the default; a right value then replaces it.
  if (which == XS_SET_INTERVAL) {
    s->interval = XS_INTERVAL_DEFAULT;
  } else if (which == XS_SET_INTERFACE) {
    s->interface[0] = '\0';
  } else {
    s->show = (s->show & ~xs_show_bit(which)) | (XS_SHOW_DEFAULT & xs_show_bit(which));
  }

  if (text == NULL) {
    s->state[which] = XS_PREF_DEFAULT;
    return s->state[which];
  }

  if (which == XS_SET_INTERVAL) {
    interval = xs_parse_interval(text);
    if (interval != 0) {
      s->interval = interval;
      good = 1;
    }
  } else if (which == XS_SET_INTERFACE) {
    if ((text[0] == '\0') || xs_valid_interface(text)) {
      strlcpy(s->interface, text, sizeof(s->interface));
      good = 1;
    }
  } else {
    yes = xs_parse_yes_no(text);
    if (yes >= 0) {
      s->show = yes ? (s->show | xs_show_bit(which)) : (s->show & ~xs_show_bit(which));
      good = 1;
    }
  }

  if (good) {
    s->state[which] = XS_PREF_SET;
  } else {
    s->state[which] = XS_PREF_WRONG;
    strlcpy(s->wrong[which], text, sizeof(s->wrong[which]));
  }
  return s->state[which];
}

void xs_settings_report(char *buf, size_t size, const xs_settings *s) {
  char    value[XS_IFNAME + 16];
  char    part[XS_PREF_TEXT + 64];
  size_t  used;
  int     which;

  buf[0] = '\0';
  for (which = 0; which < XS_SET_COUNT; which++) {
    if (which == XS_SET_INTERVAL) {
      snprintf(value, sizeof(value), "%u", s->interval);
    } else if (which == XS_SET_INTERFACE) {
      snprintf(value, sizeof(value), "%s", (s->interface[0] != '\0') ? s->interface : "automatic");
    } else {
      snprintf(value, sizeof(value), "%s", xs_settings_is_shown(s, which) ? "yes" : "no");
    }
    switch (s->state[which]) {
      case XS_PREF_SET:
        snprintf(part, sizeof(part), "%s %s (set)", xs_keys[which], value);
        break;
      case XS_PREF_WRONG:
        snprintf(part, sizeof(part), "%s %s (wrong: \"%s\")", xs_keys[which], value, s->wrong[which]);
        break;
      default:
        snprintf(part, sizeof(part), "%s %s (default)", xs_keys[which], value);
        break;
    }
    used = strlen(buf);
    snprintf(buf + used, size - used, "%s%s", (which == 0) ? "" : ", ", part);
  }
}

static xs_menu_entry *xs_entry(xs_menu_entry *e, int max, int *n, int level, int setting) {
  xs_menu_entry *entry;

  if (*n >= max) {
    return NULL;
  }
  entry = &e[*n];
  memset(entry, 0, sizeof(*entry));
  entry->level   = level;
  entry->setting = setting;
  (*n)++;
  return entry;
}

int xs_format_settings(xs_menu_entry *e, int max, const xs_settings *s,
                       char names[][XS_IFNAME], int count, const char *now_name) {
  xs_menu_entry *entry;
  int           n = 0;
  int           listed = 0;
  int           which;
  int           i;
  size_t        k;

  // Update every ... s: 2 s, 5 s, 10 s.
  if ((entry = xs_entry(e, max, &n, 0, XS_SET_INTERVAL)) != NULL) {
    snprintf(entry->title, sizeof(entry->title), "Update every %u s", s->interval);
  }
  for (k = 0; k < sizeof(xs_intervals) / sizeof(xs_intervals[0]); k++) {
    if ((entry = xs_entry(e, max, &n, 1, XS_SET_INTERVAL)) != NULL) {
      entry->value   = xs_intervals[k];
      entry->checked = (s->interval == xs_intervals[k]);
      snprintf(entry->title, sizeof(entry->title), "%u s", xs_intervals[k]);
    }
  }

  // Show in the menu bar: CPU, Memory, Temperature, Network.
  if ((entry = xs_entry(e, max, &n, 0, XS_SET_SHOW_CPU)) != NULL) {
    snprintf(entry->title, sizeof(entry->title), "Show in the menu bar");
  }
  for (which = XS_SET_SHOW_CPU; which <= XS_SET_SHOW_NET; which++) {
    if ((entry = xs_entry(e, max, &n, 1, which)) != NULL) {
      entry->checked = (int) xs_settings_is_shown(s, which);
      snprintf(entry->title, sizeof(entry->title), "%s", xs_show_titles[which - XS_SET_SHOW_CPU]);
    }
  }

  // Network interface: automatic, then each one that is up, then the chosen one if it is not.
  if ((entry = xs_entry(e, max, &n, 0, XS_SET_INTERFACE)) != NULL) {
    if (s->interface[0] != '\0') {
      snprintf(entry->title, sizeof(entry->title), "Network interface: %s", s->interface);
    } else if ((now_name != NULL) && (now_name[0] != '\0')) {
      snprintf(entry->title, sizeof(entry->title), "Network interface: automatic (%s)", now_name);
    } else {
      snprintf(entry->title, sizeof(entry->title), "Network interface: automatic (none up)");
    }
  }
  if ((entry = xs_entry(e, max, &n, 1, XS_SET_INTERFACE)) != NULL) {
    entry->checked = (s->interface[0] == '\0');
    snprintf(entry->title, sizeof(entry->title), "Automatic (the first one up)");
  }
  for (i = 0; (i < count) && (i < XS_NET_LIST_MAX); i++) {
    if ((entry = xs_entry(e, max, &n, 1, XS_SET_INTERFACE)) != NULL) {
      strlcpy(entry->name, names[i], sizeof(entry->name));
      entry->checked = (strcmp(s->interface, names[i]) == 0);
      listed |= entry->checked;
      snprintf(entry->title, sizeof(entry->title), "%s", names[i]);
    }
  }
  if ((s->interface[0] != '\0') && !listed) {
    if ((entry = xs_entry(e, max, &n, 1, XS_SET_INTERFACE)) != NULL) {
      strlcpy(entry->name, s->interface, sizeof(entry->name));
      entry->checked = 1;
      snprintf(entry->title, sizeof(entry->title), "%s (not up)", s->interface);
    }
  }
  return n;
}

int xs_settings_choose(xs_settings *s, const xs_menu_entry *e) {
  size_t  k;
  int     offered = 0;

  if ((e == NULL) || (e->level != 1)) {
    return -1;
  }

  if (e->setting == XS_SET_INTERVAL) {
    for (k = 0; k < sizeof(xs_intervals) / sizeof(xs_intervals[0]); k++) {
      offered |= (e->value == xs_intervals[k]);
    }
    if (!offered || (e->value == s->interval)) {
      return -1;
    }
    s->interval = e->value;
  } else if (xs_is_show(e->setting)) {
    s->show ^= xs_show_bit(e->setting);   // a switch: each choice turns it over
  } else if (e->setting == XS_SET_INTERFACE) {
    if ((strcmp(e->name, s->interface) == 0) || ((e->name[0] != '\0') && !xs_valid_interface(e->name))) {
      return -1;
    }
    strlcpy(s->interface, e->name, sizeof(s->interface));
  } else {
    return -1;
  }

  // As the preferences will hold it: automatic removes the interface's key.
  s->state[e->setting] = ((e->setting == XS_SET_INTERFACE) && (e->name[0] == '\0')) ? XS_PREF_DEFAULT : XS_PREF_SET;
  s->wrong[e->setting][0] = '\0';
  return e->setting;
}
