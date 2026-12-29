/*
 * xenos_app_flight.c: see xenos_app_flight.h (r56b). Pure C99.
 */
#include "xenos_app_flight.h"
#include <string.h>

void xaf_init(XenosAppFlight *f) {
  memset(f, 0, sizeof *f);
  f->lastSet = -1;
}

int xaf_begin(const XenosAppFlight *f, int wanted, int *set, int *limit) {
  if (wanted && f->lastSet >= 0) {
    *set = f->lastSet ^ 1;
    *limit = 1;
    return 1;
  }
  *set = 0;
  *limit = 0;
  return 0;
}

void xaf_hand(XenosAppFlight *f, uint32_t sequence, uint32_t picture, uint32_t width, uint32_t height, int set) {
  XafSlot *s = &f->slot[f->put & 1];
  s->sequence = sequence; s->picture = picture; s->width = width; s->height = height; s->set = set;
  f->put++;
  f->busy++;
  f->lastSet = set;
}

void xaf_not_handed(XenosAppFlight *f) { f->lastSet = -1; }

XafSlot xaf_oldest(const XenosAppFlight *f) { return f->slot[f->take & 1]; }

void xaf_done(XenosAppFlight *f) {
  f->busy--;
  f->take++;
}
