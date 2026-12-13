// uuid_test.c: host test of xenon_uuid.h (the key XenonPlatformUUID). Expected values from Python's hashlib/uuid.
//   cc -I../src/PE -o /tmp/uuid_test uuid_test.c && /tmp/uuid_test
#include <stdio.h>
#include <string.h>
#include "xenon_uuid.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static void hex20(const unsigned char d[20], char out[41]) {
  static const char h[] = "0123456789abcdef";
  for (int i = 0; i < 20; i++) { out[2 * i] = h[d[i] >> 4]; out[2 * i + 1] = h[d[i] & 15]; }
  out[40] = 0;
}

static int sha1is(const char *msg, unsigned int len, unsigned int split, const char *want) {
  unsigned char d[20]; char got[41];
  xenonSHA1Two((const unsigned char *) msg, split, (const unsigned char *) msg + split, len - split, d);
  hex20(d, got);
  if (strcmp(got, want)) { printf("  sha1 len %u split %u: %s, want %s\n", len, split, got, want); return 0; }
  return 1;
}

int main(void) {
  static char a[1000];
  memset(a, 'a', sizeof a);
  struct { unsigned int len; const char *want; } v[] = {
    { 55, "c1c8bbdc22796e28c0e15163d20899b65621d65a" }, { 56, "c2db330f6083854c99d4b5bfb6e8f29f201be699" },
    { 64, "0098ba824b5c16427bd7a1122a5a442a25ec644d" }, { 119, "ee971065aaa017e0632a8ca6c77bb3bf8b1dfc56" },
    { 1000, "291e9a6c66994949b57ba5e650361e98fc36b1ba" },
  };
  CHECK(sha1is("", 0, 0, "da39a3ee5e6b4b0d3255bfef95601890afd80709"));
  CHECK(sha1is("abc", 3, 0, "a9993e364706816aba3e25717850c26c9cd0d89d"));
  CHECK(sha1is("abc", 3, 1, "a9993e364706816aba3e25717850c26c9cd0d89d"));
  CHECK(sha1is("abc", 3, 3, "a9993e364706816aba3e25717850c26c9cd0d89d"));
  for (unsigned int i = 0; i < sizeof v / sizeof v[0]; i++) {
    CHECK(sha1is(a, v[i].len, 0, v[i].want));
    CHECK(sha1is(a, v[i].len, v[i].len / 3, v[i].want));
    CHECK(sha1is(a, v[i].len, v[i].len, v[i].want));
  }

  // Version 5 UUIDs in the project's namespace, for two made-up addresses.
  const unsigned char m1[6] = { 0x02, 0x00, 0x5E, 0x10, 0x20, 0x30 }, m2[6] = { 0x00, 0x1D, 0xD8, 0xAA, 0xBB, 0xCC };
  unsigned char u[16]; char text[37];
  xenonUUIDv5(kXenonUUIDNamespace, m1, 6, u); xenonUUIDFormat(u, text);
  CHECK(strcmp(text, "B4078843-9301-5F84-97BE-B286503F5C7F") == 0);
  xenonUUIDv5(kXenonUUIDNamespace, m2, 6, u); xenonUUIDFormat(u, text);
  CHECK(strcmp(text, "6E93653D-A2F0-5821-82A9-8BD92758E551") == 0);
  CHECK(strlen(text) == 36 && text[14] == '5');

  // Addresses the firmware may leave.
  const unsigned char z[6] = { 0 }, f[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF }, g[6] = { 0x01, 0, 0x5E, 0, 0, 1 };
  CHECK(xenonMACUsable(m1) && xenonMACUsable(m2));
  CHECK(!xenonMACUsable(z) && !xenonMACUsable(f) && !xenonMACUsable(g));

  printf("%s (%d failures)\n", fails ? "FAIL" : "PASS", fails);
  return fails != 0;
}
