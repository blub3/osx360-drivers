//
// xenon_uuid.h: a name-based UUID (RFC 4122 version 5, SHA-1) for the key XenonPlatformUUID.
//
// Plain C, 32-bit arithmetic, no division and no kernel calls, so test/uuid_test.c runs this code on the host.
// SHA-1 here because Tiger's kernel exports none that our kexts already import.
//
#ifndef XENON_UUID_H
#define XENON_UUID_H

// The project's namespace for these UUIDs (a random UUID, made once on 2026-12-13): c7e19887-91e8-4e60-bcb7-98ca517e357f.
static const unsigned char kXenonUUIDNamespace[16] = {
  0xC7, 0xE1, 0x98, 0x87, 0x91, 0xE8, 0x4E, 0x60, 0xBC, 0xB7, 0x98, 0xCA, 0x51, 0x7E, 0x35, 0x7F
};

static inline unsigned int xenonRol32(unsigned int x, unsigned int n) {
  return (x << n) | (x >> (32 - n));
}

static inline void xenonSHA1Block(unsigned int h[5], const unsigned char *p) {
  unsigned int w[80], a, b, c, d, e, f, k, t, i;

  for (i = 0; i < 16; i++) {
    w[i] = ((unsigned int) p[4 * i] << 24) | ((unsigned int) p[4 * i + 1] << 16) |
           ((unsigned int) p[4 * i + 2] << 8) | (unsigned int) p[4 * i + 3];
  }
  for (i = 16; i < 80; i++) {
    w[i] = xenonRol32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
  }
  a = h[0]; b = h[1]; c = h[2]; d = h[3]; e = h[4];
  for (i = 0; i < 80; i++) {
    if (i < 20)      { f = (b & c) | (~b & d);          k = 0x5A827999; }
    else if (i < 40) { f = b ^ c ^ d;                   k = 0x6ED9EBA1; }
    else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
    else             { f = b ^ c ^ d;                   k = 0xCA62C1D6; }
    t = xenonRol32(a, 5) + f + e + k + w[i];
    e = d; d = c; c = xenonRol32(b, 30); b = a; a = t;
  }
  h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}

// SHA-1 of the concatenation of two byte strings (the namespace and the name), any lengths below 2^29 bytes.
static inline void xenonSHA1Two(const unsigned char *x, unsigned int xlen, const unsigned char *y, unsigned int ylen,
                                unsigned char out[20]) {
  unsigned int h[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
  unsigned char block[64];
  unsigned int total = xlen + ylen, used = 0, n = 0, i;

  for (i = 0; i < total; i++) {
    block[used++] = (i < xlen) ? x[i] : y[i - xlen];
    if (used == 64) { xenonSHA1Block(h, block); used = 0; }
  }
  block[used++] = 0x80;
  if (used > 56) {
    while (used < 64) block[used++] = 0;
    xenonSHA1Block(h, block); used = 0;
  }
  while (used < 56) block[used++] = 0;
  // The length in bits, as 64 bits big-endian; below 2^32 bits the top word is 0.
  block[56] = 0; block[57] = 0; block[58] = 0; block[59] = (unsigned char) (total >> 29);
  block[60] = (unsigned char) (total >> 21); block[61] = (unsigned char) (total >> 13);
  block[62] = (unsigned char) (total >> 5);  block[63] = (unsigned char) (total << 3);
  xenonSHA1Block(h, block);
  for (i = 0; i < 5; i++) {
    out[n++] = (unsigned char) (h[i] >> 24); out[n++] = (unsigned char) (h[i] >> 16);
    out[n++] = (unsigned char) (h[i] >> 8);  out[n++] = (unsigned char) h[i];
  }
}

// RFC 4122 version 5: SHA-1 of namespace and name, the first 16 bytes, the version and variant bits set.
static inline void xenonUUIDv5(const unsigned char ns[16], const unsigned char *name, unsigned int len,
                               unsigned char uuid[16]) {
  unsigned char digest[20];
  unsigned int i;

  xenonSHA1Two(ns, 16, name, len, digest);
  for (i = 0; i < 16; i++) uuid[i] = digest[i];
  uuid[6] = (unsigned char) ((uuid[6] & 0x0F) | 0x50);
  uuid[8] = (unsigned char) ((uuid[8] & 0x3F) | 0x80);
}

// "XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX", upper case as Darwin's uuid_unparse writes it.
static inline void xenonUUIDFormat(const unsigned char uuid[16], char out[37]) {
  static const char hex[] = "0123456789ABCDEF";
  unsigned int i, n = 0;

  for (i = 0; i < 16; i++) {
    if (i == 4 || i == 6 || i == 8 || i == 10) out[n++] = '-';
    out[n++] = hex[uuid[i] >> 4];
    out[n++] = hex[uuid[i] & 15];
  }
  out[n] = 0;
}

// An address the firmware left: not all zero, not all ones, not a group address.
static inline int xenonMACUsable(const unsigned char mac[6]) {
  unsigned int i, zeros = 0, ones = 0;

  for (i = 0; i < 6; i++) {
    if (mac[i] == 0x00) zeros++;
    if (mac[i] == 0xFF) ones++;
  }
  return (zeros != 6) && (ones != 6) && ((mac[0] & 1) == 0);
}

#endif
