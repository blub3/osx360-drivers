#!/bin/bash
# test-refresh-copy.sh: host test of XenonPE's refresh copy (XenonPlatform/src/PE/XenonPE_GPU.cpp, the part between
# "refresh-copy begin" and "refresh-copy end"). Compiles that source text with the host's C++ compiler and checks,
# for several screen sizes, row pitches and bands:
#   1. the fast loop (XenonFBRefreshFastLoop) writes the same word to the same place as the original loop;
#   2. the original loop's places equal libxenon's formula as it stood in the file before the change (kept below);
#   3. a screen copied band by band equals the screen copied at once; nothing is written outside the 8 MiB buffer.
# A host result, not proof for the hardware. Exit 0 and "PASS" on success.
set -eu
here=$(cd "$(dirname "$0")/../.." && pwd)
src=$here/XenonPlatform/src/PE/XenonPE_GPU.cpp
work=$(mktemp -d); trap 'rm -rf "$work"' EXIT
sed -n '/^\/\/ refresh-copy begin/,/^\/\/ refresh-copy end/p' "$src" > "$work/copy.inc"
[ "$(wc -l < "$work/copy.inc")" -gt 20 ] || { echo "FAIL: copy part not found in $src"; exit 1; }
cat > "$work/test.cpp" <<'EOF'
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdint.h>
typedef uint32_t UInt32;
static inline UInt32 OSSwapHostToLittleInt32(UInt32 v) { return __builtin_bswap32(v); }  // the Xbox is big-endian
#include "copy.inc"

static const UInt32 kWords = 0x800000 / 4;   // kXenosFramebufferLength

// libxenon's formula as it stood in refreshFramebuffer before the candidates (2026-12-06).
static void original(const UInt32 *srcFB, UInt32 *destFB, unsigned long w, unsigned long h, unsigned long rowBytes) {
  for (unsigned long y = 0; y < h; y++) {
    for (unsigned long x = 0; x < w; x++) {
      UInt32 index = (((y >> 5) * 32 * w
        + ((x >> 5) << 10) + (x & 3) + ((y & 1) << 2) + (((x & 31) >> 2) << 3) + (((y & 31) >> 1) << 6)) ^ ((y & 8) << 2));
      destFB[index] = OSSwapHostToLittleInt32(srcFB[x + (y * (rowBytes / sizeof (*srcFB)))]);
    }
  }
}

int main() {
  static const UInt32 sizes[][3] = {   // width, height, extra bytes per row
    {1920, 1080, 0}, {1280, 720, 0}, {640, 480, 0}, {640, 576, 0}, {1366, 768, 0}, {1282, 33, 64}, {1920, 1080, 128},
  };
  static const UInt32 bands[] = {32, 16, 8, 7};
  UInt32 *src = (UInt32 *)malloc(0x1000000);
  UInt32 *a = (UInt32 *)malloc((kWords + 64) * 4), *b = (UInt32 *)malloc((kWords + 64) * 4);
  UInt32 *c = (UInt32 *)malloc((kWords + 64) * 4);
  if (!src || !a || !b || !c) return 2;
  srand(360);
  for (UInt32 i = 0; i < 0x1000000 / 4; i++) src[i] = ((UInt32)rand() << 16) ^ (UInt32)rand();
  int failures = 0, checks = 0;
  for (unsigned s = 0; s < sizeof(sizes) / sizeof(sizes[0]); s++) {
    UInt32 w = sizes[s][0], h = sizes[s][1], rowBytes = w * 4 + sizes[s][2];
    for (int fast = 0; fast < 2; fast++) {
      memset(a, 0xA5, (kWords + 64) * 4); memset(b, 0xA5, (kWords + 64) * 4);
      original(src, a, w, h, rowBytes);
      refreshCopyRows(src, b, w, rowBytes, 0, h, fast != 0);
      checks++;
      if (memcmp(a, b, (kWords + 64) * 4) != 0) { printf("FAIL: %ux%u pitch %u fast %d differs from the original\n", w, h, rowBytes, fast); failures++; }
      for (UInt32 i = kWords; i < kWords + 64; i++) if (b[i] != 0xA5A5A5A5u) { printf("FAIL: %ux%u wrote beyond 8 MiB\n", w, h); failures++; break; }
      for (unsigned k = 0; k < sizeof(bands) / sizeof(bands[0]); k++) {
        memset(c, 0xA5, (kWords + 64) * 4);
        for (UInt32 first = 0; first < h; first += bands[k]) {
          UInt32 end = (h - first > bands[k]) ? first + bands[k] : h;   // as handleFramebufferTimer
          refreshCopyRows(src, c, w, rowBytes, first, end, fast != 0);
        }
        checks++;
        if (memcmp(a, c, (kWords + 64) * 4) != 0) { printf("FAIL: %ux%u band %u fast %d differs\n", w, h, bands[k], fast); failures++; }
      }
    }
  }
  printf("%s: %d checks, %d failures\n", failures ? "FAIL" : "PASS", checks, failures);
  return failures ? 1 : 0;
}
EOF
c++ -O1 -Wall -Wno-unused-function -o "$work/test" "$work/test.cpp"
"$work/test"
