/*
 * XenonStats: the preferences, through CoreFoundation (CFPreferences of the
 * program's own domain, XS_APP_ID). Used by the program and by the text
 * mode alike; the rules are in xs_settings.c. See xs_settings.h.
 *
 * Only CFPreferencesCopyAppValue, CFPreferencesSetAppValue and
 * CFPreferencesAppSynchronize, all on XS_APP_ID: the program reads and
 * writes no other domain.
 */

#include <CoreFoundation/CoreFoundation.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "xs_settings.h"

int xs_pref_text(const void *value, char *buf, size_t size) {
  CFTypeRef   v = (CFTypeRef) value;
  CFTypeID    type;
  CFStringRef description;
  char        name[24];
  double      number = 0.0;

  buf[0] = '\0';
  if (v == NULL) {
    return 0;
  }

  type = CFGetTypeID(v);
  if (type == CFBooleanGetTypeID()) {
    snprintf(buf, size, "%s", CFBooleanGetValue((CFBooleanRef) v) ? "1" : "0");
  } else if (type == CFNumberGetTypeID()) {
    (void) CFNumberGetValue((CFNumberRef) v, kCFNumberDoubleType, &number);
    if ((number == floor(number)) && (fabs(number) < 1.0e9)) {
      snprintf(buf, size, "%ld", (long) number);
    } else {
      snprintf(buf, size, "%g", number);
    }
  } else if (type == CFStringGetTypeID()) {
    if (!CFStringGetCString((CFStringRef) v, buf, (CFIndex) size, kCFStringEncodingUTF8)) {
      snprintf(buf, size, "<a text too long>");
    }
  } else {
    // An array, a dictionary, a date, data: never a value of ours.
    snprintf(name, sizeof(name), "?");
    description = CFCopyTypeIDDescription(type);
    if (description != NULL) {
      (void) CFStringGetCString(description, name, (CFIndex) sizeof(name), kCFStringEncodingASCII);
      CFRelease(description);
    }
    snprintf(buf, size, "<%s>", name);
  }
  return 1;
}

static CFStringRef xs_key_string(int which) {
  const char *key = xs_setting_key(which);

  return (key != NULL) ? CFStringCreateWithCString(kCFAllocatorDefault, key, kCFStringEncodingASCII) : NULL;
}

void xs_settings_read(xs_settings *s) {
  CFStringRef       key;
  CFPropertyListRef value;
  char              text[XS_PREF_TEXT];
  int               which;

  xs_settings_default(s);
  for (which = 0; which < XS_SET_COUNT; which++) {
    key   = xs_key_string(which);
    value = (key != NULL) ? CFPreferencesCopyAppValue(key, CFSTR(XS_APP_ID)) : NULL;
    xs_settings_apply(s, which, xs_pref_text(value, text, sizeof(text)) ? text : NULL);
    if (value != NULL) {
      CFRelease(value);
    }
    if (key != NULL) {
      CFRelease(key);
    }
  }
}

int xs_settings_write(const xs_settings *s, int which) {
  CFStringRef       key = xs_key_string(which);
  CFPropertyListRef value = NULL;
  int               number;
  Boolean           written;

  if (key == NULL) {
    return -1;
  }
  if (which == XS_SET_INTERVAL) {
    number = (int) s->interval;
    value  = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &number);
  } else if (which == XS_SET_INTERFACE) {
    if (s->interface[0] != '\0') {
      value = CFStringCreateWithCString(kCFAllocatorDefault, s->interface, kCFStringEncodingASCII);
    }
  } else {
    value = CFRetain(xs_settings_is_shown(s, which) ? kCFBooleanTrue : kCFBooleanFalse);
  }

  CFPreferencesSetAppValue(key, value, CFSTR(XS_APP_ID));   // NULL removes the key
  written = CFPreferencesAppSynchronize(CFSTR(XS_APP_ID));
  if (value != NULL) {
    CFRelease(value);
  }
  CFRelease(key);
  return written ? 0 : -1;
}
