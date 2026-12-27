#ifndef XenosCachedReadbackPolicy_h
#define XenosCachedReadbackPolicy_h

#include <stdint.h>

/* Who may allocate cached-readback memory (GPU plan step 4.3: G4b, h5). Pure, so that it can be tested on its own.
 * G4b: an administrator client while the personality key XenosGPUCachedReadback is set.
 * h5: also the client that the WindowServer process opened (its PID recorded when the client was made), while the
 * personality key XenosGPUCachedReadbackWindowServer is set; the call must come from that same PID. Both keys are off in
 * the stock Info.plist; an opt-in plist sets them for a test boot. What such an allocation is (read-only cacheable for the
 * client, a GPU destination, never a command stream) does not depend on who asked for it. */
struct XenosCachedReadbackPolicy {
  bool administrator, administratorKey;   /* the G4b way */
  uint32_t windowServerPID;               /* 0 unless the client was opened by a process named WindowServer */
  bool windowServerKey;                   /* the h5 way */

  bool allowed(uint32_t callerPID) const {
    if (administrator && administratorKey) return true;
    return windowServerKey && windowServerPID != 0 && callerPID == windowServerPID;
  }
};

#endif
