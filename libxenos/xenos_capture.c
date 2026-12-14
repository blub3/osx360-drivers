/*
 * xenos_capture.c
 * libxenos: captures of one batch. See xenos_capture.h. The file is big-endian words: magic, version, checksum,
 * then 17 words of info, the memory before, the memory after.
 */

#include "xenos_capture.h"

static const uint32_t kMagic = 0x58434150;     /* "XCAP" */
enum { kVersion = 1 };
/* Header words. */
enum { kWMagic = 0, kWVersion, kWChecksum, kWSeed, kWGpu, kWBytes, kWCommandOffset, kWCommandWords, kWName /* 8 words */,
       kWIgnoreOffset = kWName + 8, kWIgnoreBytes };
enum { kRegCopyDestBase = 0x2319, kRegCoherBaseHost = 0x0a30, kRegSetBase = 0x2000 };
enum { kOpDrawIndx = 34, kOpSetConstant = 45, kOpImLoadImmediate = 43 };

static uint32_t get(const uint8_t *p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void put(uint8_t *p, uint32_t value) {
  p[0] = (uint8_t)(value >> 24);
  p[1] = (uint8_t)(value >> 16);
  p[2] = (uint8_t)(value >> 8);
  p[3] = (uint8_t)value;
}

uint32_t xenos_capture_file_bytes(uint32_t memoryBytes) {
  return XENOS_CAPTURE_HEADER_WORDS * 4 + 2 * memoryBytes;
}

static int infoValid(const XenosCaptureInfo *info) {
  if (info->bytes == 0 || (info->bytes & 4095) != 0 || info->bytes > XENOS_CAPTURE_MAX_BYTES) return 0;
  if ((info->gpu & 4095) != 0 || info->gpu > 0xFFFFFFFFU - info->bytes) return 0;
  if ((info->commandOffset & 3) != 0 || info->commandOffset >= info->bytes || info->commandWords == 0) return 0;
  if (((info->ignoreOffset | info->ignoreBytes) & 3) != 0 || info->ignoreOffset > info->bytes) return 0;
  if (info->ignoreBytes > info->bytes - info->ignoreOffset) return 0;
  return info->commandWords <= (info->bytes - info->commandOffset) / 4;
}

/* FNV-1a over the file without the checksum word. */
static uint32_t checksum(const uint8_t *file, uint32_t length) {
  uint32_t hash = 2166136261u;
  for (uint32_t i = 0; i < length; i++) {
    if (i >= kWChecksum * 4 && i < kWChecksum * 4 + 4) continue;
    hash = (hash ^ file[i]) * 16777619u;
  }
  return hash;
}

uint32_t xenos_capture_write(uint8_t *out, const XenosCaptureInfo *info, const uint32_t *before, const uint32_t *after) {
  if (!infoValid(info)) return 0;
  uint32_t length = xenos_capture_file_bytes(info->bytes), words = info->bytes / 4;
  for (uint32_t i = 0; i < XENOS_CAPTURE_HEADER_WORDS; i++) put(out + 4 * i, 0);
  put(out + 4 * kWMagic, kMagic);
  put(out + 4 * kWVersion, kVersion);
  put(out + 4 * kWSeed, info->seed);
  put(out + 4 * kWGpu, info->gpu);
  put(out + 4 * kWBytes, info->bytes);
  put(out + 4 * kWCommandOffset, info->commandOffset);
  put(out + 4 * kWCommandWords, info->commandWords);
  put(out + 4 * kWIgnoreOffset, info->ignoreOffset);
  put(out + 4 * kWIgnoreBytes, info->ignoreBytes);
  for (uint32_t i = 0; i < 31; i++) {
    if (info->name[i] == 0) break;
    out[4 * kWName + i] = (uint8_t)info->name[i];
  }
  uint8_t *p = out + 4 * XENOS_CAPTURE_HEADER_WORDS;
  for (uint32_t i = 0; i < words; i++, p += 4) put(p, before[i]);
  for (uint32_t i = 0; i < words; i++, p += 4) put(p, after[i]);
  put(out + 4 * kWChecksum, checksum(out, length));
  return length;
}

XenosCaptureResult xenos_capture_check(const uint8_t *file, uint32_t length, XenosCaptureInfo *info) {
  if (length < 4 * XENOS_CAPTURE_HEADER_WORDS) return XENOS_CAPTURE_SHORT;
  if (get(file) != kMagic || get(file + 4 * kWVersion) != kVersion) return XENOS_CAPTURE_MAGIC;
  info->seed = get(file + 4 * kWSeed);
  info->gpu = get(file + 4 * kWGpu);
  info->bytes = get(file + 4 * kWBytes);
  info->commandOffset = get(file + 4 * kWCommandOffset);
  info->commandWords = get(file + 4 * kWCommandWords);
  info->ignoreOffset = get(file + 4 * kWIgnoreOffset);
  info->ignoreBytes = get(file + 4 * kWIgnoreBytes);
  for (uint32_t i = 0; i < 32; i++) info->name[i] = (char)file[4 * kWName + i];
  if (info->name[31] != 0 || !infoValid(info)) return XENOS_CAPTURE_HEADER;
  if (length != xenos_capture_file_bytes(info->bytes)) return XENOS_CAPTURE_SHORT;
  return get(file + 4 * kWChecksum) == checksum(file, length) ? XENOS_CAPTURE_OK : XENOS_CAPTURE_CHECKSUM;
}

uint32_t xenos_capture_word(const uint8_t *file, const XenosCaptureInfo *info, int after, uint32_t i) {
  return get(file + 4 * XENOS_CAPTURE_HEADER_WORDS + (after ? info->bytes : 0) + 4 * i);
}

typedef struct {
  uint32_t from, bytes, to, delta;
} Move;

/* Adds the shift to an address inside the capture; 0 if it is outside. */
static int shift(const Move *m, uint32_t *word, uint32_t address, uint32_t start) {
  if (address < start || address - m->from >= m->bytes) return 0;
  *word += m->delta;
  return 1;
}

/* One fetch constant of six words, vertex pairs or a texture. */
static int moveFetch(const Move *m, uint32_t *w) {
  if ((w[0] | w[1] | w[2] | w[3] | w[4] | w[5]) == 0) return 1;
  if ((w[0] & 3) == 3) {
    for (uint32_t pair = 0; pair < 3; pair++) {
      if (w[2 * pair] == 0 && w[2 * pair + 1] == 0) continue;
      if (!shift(m, &w[2 * pair], w[2 * pair] & ~3U, m->from)) return 0;
    }
    return 1;
  }
  if (!shift(m, &w[1], w[1] & 0xFFFFF000U, m->from)) return 0;
  return (w[5] & 0xFFFFF000U) == 0 || shift(m, &w[5], w[5] & 0xFFFFF000U, m->from);
}

static int moveRegister(const Move *m, uint32_t reg, uint32_t *word) {
  if (reg == kRegCopyDestBase) return shift(m, word, *word, m->from);
  if (reg == kRegCoherBaseHost) return shift(m, word, *word, m->from & ~(uint32_t)(XENOS_CAPTURE_ALIGN - 1));
  return 1;
}

XenosCaptureResult xenos_capture_relocate(uint32_t *words, uint32_t count, uint32_t from, uint32_t bytes, uint32_t to,
                                          uint32_t *bad) {
  const Move m = { from, bytes, to, to - from };
  uint32_t i = 0;
  *bad = 0;
  if ((to - from) % XENOS_CAPTURE_ALIGN != 0) return XENOS_CAPTURE_HEADER;
  while (i < count) {
    uint32_t header = words[i], type = header >> 30, n = ((header >> 16) & 0x3FFF) + 1;
    uint32_t *body = &words[i + 1];
    *bad = i;
    if (type == 2) {
      i++;
      continue;
    }
    if (type == 1 || n > count - i - 1) return XENOS_CAPTURE_COMMANDS;
    if (type == 0) {
      for (uint32_t k = 0; k < n; k++) {
        uint32_t reg = (header & 0x7FFF) + ((header & 0x8000) ? 0 : k);
        if (!moveRegister(&m, reg, &body[k])) return XENOS_CAPTURE_COMMANDS;
      }
    } else {
      uint32_t opcode = (header >> 8) & 0xFF;
      if (opcode == kOpSetConstant) {
        uint32_t space, offset;
        if (n < 2) return XENOS_CAPTURE_COMMANDS;
        space = body[0] >> 16;
        offset = body[0] & 0xFFFF;
        if (space == 1) {                              /* fetch constants, whole groups of six */
          if (offset % 6 != 0 || (n - 1) % 6 != 0) return XENOS_CAPTURE_COMMANDS;
          for (uint32_t k = 1; k < n; k += 6)
            if (!moveFetch(&m, &body[k])) return XENOS_CAPTURE_COMMANDS;
        } else if (space == 4) {                       /* registers */
          for (uint32_t k = 1; k < n; k++)
            if (!moveRegister(&m, kRegSetBase + offset + k - 1, &body[k])) return XENOS_CAPTURE_COMMANDS;
        }
      } else if (opcode == kOpDrawIndx && n == 4) {    /* index buffer */
        if (!shift(&m, &body[2], body[2], m.from)) return XENOS_CAPTURE_COMMANDS;
      }
    }
    i += 1 + n;
  }
  return XENOS_CAPTURE_OK;
}

const char *xenos_capture_result_name(XenosCaptureResult result) {
  static const char *names[] = { "ok", "wrong length", "not a capture", "bad header", "checksum", "bad commands" };
  return (unsigned)result < sizeof names / sizeof names[0] ? names[result] : "?";
}
