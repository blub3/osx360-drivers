/*
 * XenonStats: the system controller source.
 *
 * Reads only what the XenonSMC driver publishes on its registry node while
 * its sensor poll is on (platform/sc1-sensors): SMCTempCPU, SMCTempGPU,
 * SMCTempEDRAM, SMCTempChassis (hundredths of a degree Celsius),
 * SMCFanTargetRaw, SMCSensorSeconds, SMCSensorReplies. It never sends a
 * message to the controller, never opens a connection to the driver, never
 * sets a property: IOServiceGetMatchingService once, then
 * IORegistryEntryCreateCFProperty per key.
 *
 * Four paths: no XenonSMC driver (every machine but the Xbox); the driver
 * without the keys (the poll is off, every default boot today); the poll on
 * (SMCSensorSeconds is there) but no reply published yet; the values.
 * Shown in whole degrees: the scale of the reply's fraction byte has no
 * source yet. Stale when SMCSensorReplies has not moved for 3 polls.
 * See DESIGN.md, 3.
 */

#include <string.h>

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>

#include "xs_sources.h"

int xs_smc_open(xs_smc *s) {
  memset(s, 0, sizeof(*s));
  s->status       = XS_WARMING;
  s->fan_raw      = -1;
  s->poll_seconds = XS_SMC_SECONDS_DEFAULT;
  s->service      = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("XenonSMC"));
  return 0;
}

static int xs_smc_number(io_service_t service, CFStringRef key, unsigned int *value) {
  CFTypeRef number = IORegistryEntryCreateCFProperty(service, key, kCFAllocatorDefault, 0);
  SInt64    n = 0;
  int       ok = 0;

  if (number != NULL) {
    if ((CFGetTypeID(number) == CFNumberGetTypeID()) &&
        CFNumberGetValue((CFNumberRef) number, kCFNumberSInt64Type, &n) && (n >= 0)) {
      *value = (unsigned int) n;
      ok = 1;
    }
    CFRelease(number);
  }
  return ok;
}

xs_status xs_smc_sample(xs_smc *s) {
  xs_smc_raw  raw;
  CFStringRef keys[XS_SMC_TEMPS];
  int         i;

  memset(&raw, 0, sizeof(raw));
  raw.driver = (s->service != 0);
  if (raw.driver) {
    keys[XS_SMC_CPU]     = CFSTR("SMCTempCPU");
    keys[XS_SMC_GPU]     = CFSTR("SMCTempGPU");
    keys[XS_SMC_EDRAM]   = CFSTR("SMCTempEDRAM");
    keys[XS_SMC_CHASSIS] = CFSTR("SMCTempChassis");
    raw.temps = 1;
    for (i = 0; i < XS_SMC_TEMPS; i++) {
      if (!xs_smc_number(s->service, keys[i], &raw.centi[i])) {
        raw.temps = 0;
      }
    }
    raw.have_fan     = xs_smc_number(s->service, CFSTR("SMCFanTargetRaw"), &raw.fan_raw);
    raw.have_seconds = xs_smc_number(s->service, CFSTR("SMCSensorSeconds"), &raw.seconds);
    raw.have_replies = xs_smc_number(s->service, CFSTR("SMCSensorReplies"), &raw.replies);
  }
  return xs_smc_update(s, &raw, xs_now());
}

xs_status xs_smc_update(xs_smc *s, const xs_smc_raw *raw, double now) {
  double  age;
  int     i;

  if (!raw->driver) {
    s->status       = XS_MISSING;
    s->reason       = XS_SMC_REASON_NO_DRIVER;
    s->fan_raw      = -1;
    s->have_replies = 0;
    return s->status;
  }

  s->poll_seconds = (raw->have_seconds && (raw->seconds > 0)) ? raw->seconds : XS_SMC_SECONDS_DEFAULT;
  s->fan_raw      = raw->have_fan ? (int) raw->fan_raw : -1;

  if (!raw->temps) {
    // The driver publishes SMCSensorSeconds when its poll starts, the temperatures at the first reply.
    s->status       = XS_MISSING;
    s->reason       = raw->have_seconds ? XS_SMC_REASON_WAITING : XS_SMC_REASON_POLL_OFF;
    s->have_replies = 0;
    memset(s->centi, 0, sizeof(s->centi));
    return s->status;
  }

  for (i = 0; i < XS_SMC_TEMPS; i++) {
    s->centi[i]   = raw->centi[i];
    s->celsius[i] = (int) ((raw->centi[i] + 50u) / 100u);
  }
  s->reason = XS_SMC_REASON_NONE;
  s->error  = 0;

  if (!raw->have_replies) {
    // No reply counter: staleness cannot be judged.
    s->reply_age = 0;
    s->status    = XS_OK;
    return s->status;
  }

  if (!s->have_replies || (raw->replies != s->last_replies)) {
    s->last_replies = raw->replies;
    s->have_replies = 1;
    s->replies_time = now;
  }
  age = now - s->replies_time;
  s->reply_age = (age > 0.0) ? (unsigned int) (age + 0.5) : 0;
  s->status    = (age > (double) (s->poll_seconds * XS_SMC_STALE_FACTOR)) ? XS_STALE : XS_OK;
  return s->status;
}

void xs_smc_close(xs_smc *s) {
  if (s->service != 0) {
    IOObjectRelease(s->service);
    s->service = 0;
  }
}
