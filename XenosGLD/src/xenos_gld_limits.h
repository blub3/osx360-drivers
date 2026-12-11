/*
 * xenos_gld_limits.h
 * XenosGLD in WindowServer (GPU plan step 4.3, G3): the limits file. One line: MODE UPDATES PIXELS STARTS, MODE refuse, check
 * or show. Read once when WindowServer's GLD starts; one start is used up by writing the file anew with STARTS - 1 before
 * anything is taken, so that a WindowServer started again after a crash finds 0 and takes nothing. Pure C99 and POSIX files.
 */
#ifndef xenos_gld_limits_h
#define xenos_gld_limits_h
#include <stdint.h>

/* After direct, optional words, each at most once, in this order: "paced" (B-09, b05: the screen compose waits for the
   scanout), "cache" (B-06: GPU copies of the copy sources kept between updates) and "lazy" (B-03's next form, b06: no CPU
   picture for updates the GPU draws once XenosGPU agrees; the pointer drawn by XenosGPU), then "private" (b14: each update
   drawn into a private surface, then copied to the screen after the paced wait); xenos_gpu_exec.h. Last, after check,
   show or direct: "shrink" (B-04: nearest stretched copies that shrink are taken, xenos_compose_shrink_nearest), then
   "pictures" (B-05: drawings not understood become copies of the CPU picture, xenos_display_picture_layers), then "alphazero"
   (decision 16, route 1: linear one-to-one alpha-tested premultiplied copies without the test, xenos_compose_alpha_zero), then
   "texlog" (decision 16, route 3, logging only: the hash against GLEngine's texture revision, xenos_gpu_exec_texlog), then "doubles" (decision 16, route 2: rows into GPU memory through the floating-point registers,
   xtc_copy_doubles; direct only), then "stagetime" (measurement only: staging's parts per paced update,
   xenos_gpu_exec_stagetime; direct only, needs cache), then "reuse" (decision 21: evicted GPU storage kept in a pool and
   reused, xenos_gpu_exec_reuse; direct only, needs cache), then "quick" (decision 24: a new slow region's next update is
   its try, XenosDisplay.slowQuick; direct only, needs lazy), then "part" (2026-12-11: only the texture cache tiles an
   update draws from are staged, xenos_gpu_exec_part; direct only, needs cache). */
typedef struct { int mode; uint32_t updates, pixels, starts; int paced, cache, lazy, priv, shrink, pictures, alphazero, texlog, doubles, stagetime, reuse, quick, part; } XenosLimits;     /* mode as XenosDisplayMode */
typedef enum { XL_OK = 0, XL_NO_FILE, XL_FORM, XL_NO_STARTS, XL_WRITE, XL_REASONS } XenosLimitsReason;
const char *xenos_limits_name(XenosLimitsReason reason);
/* Parses a line; 1 if it is right (a mode, three numbers, nothing else, numbers below 2^31). */
int xenos_limits_parse(const char *text, XenosLimits *limits);
/* Reads the file, uses one start and writes the rest back (a new file, renamed over the old one). XL_OK: *limits may be used. */
XenosLimitsReason xenos_limits_take(const char *path, XenosLimits *limits);
#endif
