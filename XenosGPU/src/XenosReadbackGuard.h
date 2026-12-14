#ifndef XenosReadbackGuard_h
#define XenosReadbackGuard_h

#include <stdint.h>

typedef struct {
  uint32_t count, firstWord, lastWord, firstValue;
} XenosReadbackGuardScan;

/* Both mappings use volatile word reads to inspect the same zero-filled page. */
static inline XenosReadbackGuardScan xenos_scan_readback_guard(const volatile uint32_t *words, uint32_t wordCount) {
  XenosReadbackGuardScan scan = {0, 0, 0, 0};
  uint32_t i;
  for (i = 0; i < wordCount; i++) {
    const uint32_t value = words[i];
    if (value == 0) continue;
    if (scan.count == 0) {
      scan.firstWord = i;
      scan.firstValue = value;
    }
    scan.lastWord = i;
    scan.count++;
  }
  return scan;
}

#endif
