/*
 * xenos_gld_limits.h
 * XenosGLD in WindowServer (GPU plan step 4.3, G3): the limits file. One line: MODE UPDATES PIXELS STARTS, MODE refuse, check
 * or show. Read once when WindowServer's GLD starts; one start is used up by writing the file anew with STARTS - 1 before
 * anything is taken, so that a WindowServer started again after a crash finds 0 and takes nothing. Pure C99 and POSIX files.
 */
#ifndef xenos_gld_limits_h
#define xenos_gld_limits_h
#include <stdint.h>

/* B-09 (b05): "direct UPDATES PIXELS STARTS paced" sets paced (the screen compose waits for the scanout, xenos_gpu_exec.h);
   only after direct. */
typedef struct { int mode; uint32_t updates, pixels, starts; int paced; } XenosLimits;     /* mode as XenosDisplayMode */
typedef enum { XL_OK = 0, XL_NO_FILE, XL_FORM, XL_NO_STARTS, XL_WRITE, XL_REASONS } XenosLimitsReason;
const char *xenos_limits_name(XenosLimitsReason reason);
/* Parses a line; 1 if it is right (a mode, three numbers, nothing else, numbers below 2^31). */
int xenos_limits_parse(const char *text, XenosLimits *limits);
/* Reads the file, uses one start and writes the rest back (a new file, renamed over the old one). XL_OK: *limits may be used. */
XenosLimitsReason xenos_limits_take(const char *path, XenosLimits *limits);
#endif
