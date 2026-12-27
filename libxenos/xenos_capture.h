/*
 * xenos_capture.h
 * libxenos: saving one batch with its memory and running it again (GPU plan step 2.3). Portable C99.
 *
 * A capture holds one allocation's memory at the submit (commands included) and after the fence, the
 * GPU address it had, and where the commands lie in it. Relocation rewrites the command words for another
 * address; the memory contents hold no GPU addresses.
 */

#ifndef xenos_capture_h
#define xenos_capture_h

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { XENOS_CAPTURE_HEADER_WORDS = 20, XENOS_CAPTURE_MAX_BYTES = 16 * 1024 * 1024, XENOS_CAPTURE_ALIGN = 8192 };

typedef enum {
  XENOS_CAPTURE_OK = 0,
  XENOS_CAPTURE_SHORT,               /* the file is shorter than its header says, or longer */
  XENOS_CAPTURE_MAGIC,               /* not a capture, or another version */
  XENOS_CAPTURE_HEADER,              /* sizes or offsets that do not fit together */
  XENOS_CAPTURE_CHECKSUM,
  XENOS_CAPTURE_COMMANDS             /* relocation: malformed packets or an address outside the capture */
} XenosCaptureResult;

typedef struct {
  char name[32];                     /* the test, zero terminated */
  uint32_t seed, gpu, bytes;         /* GPU address and size of the memory (a multiple of 4096) */
  uint32_t commandOffset, commandWords;   /* bytes into the memory, words */
  uint32_t ignoreOffset, ignoreBytes;     /* an area whose contents after the batch depend on the past (the tests
                                             resolve the old eDRAM contents into their first page); 0 bytes: none */
} XenosCaptureInfo;

/* Size of a file with this much memory. */
uint32_t xenos_capture_file_bytes(uint32_t memoryBytes);
/* Writes the file; the memories are bytes/4 words in host order. Returns the number of bytes, 0 if the info is bad. */
uint32_t xenos_capture_write(uint8_t *out, const XenosCaptureInfo *info, const uint32_t *before, const uint32_t *after);
/* Checks a file and reads its info. */
XenosCaptureResult xenos_capture_check(const uint8_t *file, uint32_t length, XenosCaptureInfo *info);
/* Word i of the memory before (0) or after (1) the batch, of a checked file. */
uint32_t xenos_capture_word(const uint8_t *file, const XenosCaptureInfo *info, int after, uint32_t i);
/* Rewrites command words that address [from, from + bytes) to the same place from to. The two addresses must
   differ by a multiple of XENOS_CAPTURE_ALIGN (cache syncs cover 8 KiB). *bad gets the word index of an error. */
XenosCaptureResult xenos_capture_relocate(uint32_t *words, uint32_t count, uint32_t from, uint32_t bytes, uint32_t to,
                                          uint32_t *bad);
const char *xenos_capture_result_name(XenosCaptureResult result);

#ifdef __cplusplus
}
#endif

#endif
