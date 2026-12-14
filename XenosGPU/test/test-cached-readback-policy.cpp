// The cached-readback permission (GPU plan step 4.3, h5): XenosCachedReadbackPolicy.h on its own.
#include "../src/XenosCachedReadbackPolicy.h"
#include <stdio.h>

static unsigned checks, failures;
static void expect(bool ok, const char *what) {
  checks++;
  if (!ok) { failures++; printf("FAIL %s\n", what); }
}

static XenosCachedReadbackPolicy policy(bool admin, bool adminKey, uint32_t server, bool serverKey) {
  XenosCachedReadbackPolicy p;
  p.administrator = admin; p.administratorKey = adminKey; p.windowServerPID = server; p.windowServerKey = serverKey;
  return p;
}

int main() {
  const uint32_t server = 1269, other = 1270;
  expect(!policy(false, false, 0, false).allowed(other), "nothing set: refused");
  expect(!policy(true, false, 0, false).allowed(other), "an administrator without a key: refused");
  expect(!policy(true, false, 0, true).allowed(other), "an administrator with only the WindowServer key: refused");
  expect(policy(true, true, 0, false).allowed(other), "an administrator with the G4b key: allowed (G4b unchanged)");
  expect(!policy(false, true, 0, false).allowed(other), "the G4b key without an administrator: refused");
  expect(!policy(false, false, server, false).allowed(server), "WindowServer without its key: refused");
  expect(!policy(false, true, server, false).allowed(server), "WindowServer with only the G4b key: refused");
  expect(policy(false, false, server, true).allowed(server), "WindowServer with its key, from its PID: allowed");
  expect(!policy(false, false, server, true).allowed(other), "WindowServer's client used from another PID: refused");
  expect(!policy(false, false, 0, true).allowed(other), "another program with the WindowServer key: refused");
  expect(!policy(false, false, 0, true).allowed(0), "no recorded PID, caller PID 0: refused");
  expect(policy(true, true, server, true).allowed(other), "both ways set: the administrator way allows any caller");
  printf("test-cached-readback-policy: %s (%u checks, %u failures)\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures != 0;
}
