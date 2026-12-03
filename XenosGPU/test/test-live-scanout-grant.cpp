#include "../src/XenosLiveScanoutGrant.h"
#include <assert.h>
#include <stdio.h>

int main() {
  const uint32_t server = 624, other = 625, duration = 500000000;
  XenosLiveScanoutGrant grant;

  grant.reset();
  assert(!grant.consume(server) && !grant.secondArmed(server));
  assert(!grant.arm(0, 0, true));
  assert(grant.arm(server, 0, true));
  assert(!grant.arm(server, 1, true) && !grant.consume(other));
  assert(grant.consume(server) && !grant.consume(server));
  assert(!grant.arm(server, 1, true));   // failed or unfinished first frame
  grant.restored();                     // only after timer and display checks in the driver
  assert(!grant.arm(server, 1, false));  // existing G4e/G4f personality
  assert(!grant.arm(other, 1, true));
  assert(grant.arm(server, 1, true));
  assert(!grant.secondArmed(other) && !grant.consume(other));
  assert(grant.secondArmed(server) && grant.secondArmed(server));
  assert(!grant.arm(server, 1, true));
  assert(grant.consume(server) && !grant.secondArmed(server));
  grant.restored();
  assert(!grant.arm(server, 2, true) && !grant.consume(server));

  grant.reset();
  const uint32_t start = 0xff000000u;
  assert(grant.arm(server, start, true));
  grant.expire(start + duration - 1, duration);
  assert(grant.consume(server));
  grant.restored();
  assert(grant.arm(server, start, true));
  grant.expire(start + duration, duration);
  assert(!grant.secondArmed(server) && !grant.consume(server) && !grant.arm(server, 0, true));

  grant.reset();
  assert(grant.arm(server, 0, true));
  grant.expire(duration, duration);
  grant.restored();
  assert(!grant.consume(server) && !grant.arm(server, duration, true));

  puts("test-live-scanout-grant: PASS");
  return 0;
}
