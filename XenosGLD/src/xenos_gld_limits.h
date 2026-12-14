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
   its try, XenosDisplay.slowQuick; direct only, needs lazy), then "filter" (r11: linear stretched copies through C3's filter
   shader, xenos_compose_shader_filter and xenos_2d_shader_filter; direct only; C3 was closed by the owner, D-03, so it is off
   unless the line says it), then "frac" (r11: axis-aligned rectangles at fractional positions as stretched copies over the
   pixels whose centres they cover, xenos_compose_fractional; direct only; linear ones need "filter"), then "warp" (r12: quads with w other than 1, the Dock's
   genie, drawn by the GPU as the CPU path draws them, xenos_compose_warp; direct only; needs "filter"), then "layers" (r14: up to XC_MAX_LAYERS layers per update in place of XC_DEFAULT_LAYERS,
   xenos_compose_max_layers; direct only), then "whole" (r15, decision 36: whole-texture keys, xenos_compose_whole_textures;
   direct only), then "shear" (r16: sheared or off-pixel textured quads of w 1 as warps, xenos_compose_shear; needs "warp"). */
typedef struct { int mode; uint32_t updates, pixels, starts; int paced, cache, lazy, priv, shrink, pictures, alphazero, texlog, doubles, stagetime, reuse, quick, filter, frac, warp, layers, whole, shear; } XenosLimits;     /* mode as XenosDisplayMode */
enum { XL_SAME_BOOT = 60 };
typedef enum { XL_OK = 0, XL_NO_FILE, XL_FORM, XL_NO_STARTS, XL_WRITE, XL_OFF, XL_UNSAFE, XL_REASONS } XenosLimitsReason;
const char *xenos_limits_name(XenosLimitsReason reason);
/* Parses a line; 1 if it is right (a mode, three numbers, nothing else, numbers below 2^31). */
int xenos_limits_parse(const char *text, XenosLimits *limits);
/* Reads the file, uses one start and writes the rest back (a new file, renamed over the old one). XL_OK: *limits may be used. */
XenosLimitsReason xenos_limits_take(const char *path, XenosLimits *limits);

/* C-05 (level 2, docs/gpu-c05-boot-plan.md, section 2.3): the permanent configuration. In this order:
   - offPath exists (any kind of file): XL_OFF, the off switch; nothing is read or written.
   - confPath does not exist: XL_NO_FILE (the caller then takes the one-start file as before).
   - confPath is not a plain file owned by owner, or is writable by group or others: XL_UNSAFE. Its line is read, never
     written; a wrong line is XL_FORM. Its STARTS is the number of WindowServer starts per boot (at least 1).
   - countPath holds "BOOT COUNT": the boot (seconds of kern.boottime) and the starts used in it. A missing or unreadable
     file, or another boot, counts as 0. r11: a BOOT within XL_SAME_BOOT seconds of boot is the same boot (kern.boottime
     moved by 1 s after WindowServer's first start on 2026-12-12), and the file keeps its BOOT. COUNT >= STARTS: XL_NO_STARTS (the crash guard). Otherwise COUNT + 1 is written
     anew (a new file renamed over the old one) before anything is taken; XL_WRITE if that fails.
   XL_OK: *limits is the line with starts = the starts left in this boot after this one. */
XenosLimitsReason xenos_limits_take_conf(const char *confPath, const char *offPath, const char *countPath, unsigned owner,
                                         unsigned long boot, XenosLimits *limits);
#endif
