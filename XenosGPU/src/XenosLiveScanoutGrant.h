#ifndef XenosLiveScanoutGrant_h
#define XenosLiveScanoutGrant_h

#include <stdint.h>

/* Accessed on the GPU work loop. A repeat is available only after the first timed restoration. */
struct XenosLiveScanoutGrant {
  enum Phase { Unused, FirstPending, FirstSpent, FirstRestored, SecondPending, Done };
  Phase phase;
  uint32_t pid, start;

  void reset() {
    phase = Unused;
    pid = start = 0;
  }

  bool arm(uint32_t target, uint32_t now, bool repeat) {
    if (target == 0) return false;
    if (phase == Unused) {
      phase = FirstPending;
      pid = target;
    } else if (repeat && phase == FirstRestored && target == pid) {
      phase = SecondPending;
    } else {
      return false;
    }
    start = now;
    return true;
  }

  void expire(uint32_t now, uint32_t duration) {
    if ((phase == FirstPending || phase == SecondPending) && now - start >= duration) phase = Done;
  }

  bool secondArmed(uint32_t caller) const { return phase == SecondPending && caller == pid; }

  bool consume(uint32_t caller) {
    if (caller != pid) return false;
    if (phase == FirstPending) phase = FirstSpent;
    else if (phase == SecondPending) phase = Done;
    else return false;
    return true;
  }

  void restored() {
    if (phase == FirstSpent) phase = FirstRestored;
  }
};

#endif
