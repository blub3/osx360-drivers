/*
 * xenos_gld_app_gpu.h
 * XenosGLD, G-07: the app variant's hooks (2026-12-12, work-ahead, host and G5 only; docs/gpu-app-frames.md). What
 * xenos_gld_app.c needs from the GPU and from GLEngine in a GLD bundle (GLDriverXenosApp):
 *   - memory: GLEngine's memory is the GLD's own (the address itself);
 *   - the drawable: an off-screen drawable (gldAttachDrawable type 0x35: width, height, row bytes, address) remembered per
 *     context; a window (0x50, r23, 2026-12-14): its colour buffer looked up at each frame from GLEngine's context (where
 *     queue 109 found it; xenos_gld_app_gpu.c); any other kind of drawable gives no GPU frame;
 *   - submit and move: the frame built with xenos_raster_build_part, each part submitted through XenosGPU's client and waited
 *     for, then the resolved picture copied into the drawable's memory (uncached reads: U3);
 *   - the configuration /Library/OSX360/XenosGLDApp.conf (root's, not writable by group or others, not a link). Without it, or
 *     for a program it does not name, nothing is set up and the GLD is Apple's renderer with the logging GLD around it.
 *
 * The configuration, one item per line, '#' starts a comment:
 *   program /absolute/path      a program whose contexts may draw on the GPU (one line each, at least one)
 *   rows top|bottom             where the drawable's first row is (U1: not measured; required, no default)
 *   enter N, backoff N, forgive N   xenos_app_policy's settings (defaults 2, 256, 64)
 *   depth off|shadow            off: a drawing with the depth test on is refused (its frame moves to Apple's); shadow (r20,
 *                               U2 read in queue 88): such drawings go to the GPU, and those that write depth, and depth
 *                               clears, also to Apple's renderer with its colour writes masked (xenos_gld_app.h)
 *   textures on|off             A1b (2026-12-13): unit 0's 2D or rectangle texture handed to G-03's recorder and converted
 *                               into texture memory at build (default off: a textured frame stays Apple's, as before)
 *   nearest N                   N/65536 texel added to s and t of NEAREST triangles (-65536 to 65536; default 0)
 *   census N                    r29: frame N's calls counted by their stencil and depth state (default none)
 *   homogeneous on|off          r28: a textured vertex's q equal to its 1/w divided out of s and t (default off)
 *   depthfree on|off            r53e: a depth test no stored depth can fail (writes off; ALWAYS, or LEQUAL at window depth 0)
 *                               dropped where the frame has no depth clear for it, instead of refusing the frame (default off)
 *   times on|off                r40: per frame an "app times" line (wall, glue, calls) and per GPU frame an "app gpu times"
 *                                line (build with the texture conversion, submit and wait, copy back; microseconds)
 *   border cpu|gpu|gpu-opaque   r42: GL_CLAMP with linear filtering on the GPU (the fetch constant's clamp mode 4) when GL's
 *                                border colour is white or the hardware's black, taken as (0, 0, 0, 0) by "gpu" and as
 *                                (0, 0, 0, 1) by "gpu-opaque" (Xenia does not name its alpha); default cpu: refused
 *   mipmaps gpu|cpu             r39: where one level is not GL's choice over a whole triangle (perspective), the texture as
 *                                the GPU's mip chain and the level chosen per pixel by the GPU (default cpu: refused)
 *   background on|off           r36: a frame whose first drawing comes without a colour clear starts from the window's
 *                                present picture, and a clear after drawings or of a part becomes a drawing in its
 *                                scissor (default off: such frames stay Apple's, XR_NO_CLEAR or XR_CLEAR)
 *   zscale N                    r25: a vertex's z divided by N (1 to 4294967295; default 1): the generic renderer's window z
 *                               may be in depth-buffer units (queue 111 refused 12 of 14 frames for z outside 0 to 1)
 */
#ifndef xenos_gld_app_gpu_h
#define xenos_gld_app_gpu_h
#include <stdint.h>
#include "xenos_bands.h"

typedef enum {
  XAC_OK = 0, XAC_NO_FILE, XAC_UNSAFE, XAC_BAD_LINE, XAC_NO_ROWS, XAC_NOT_NAMED, XAC_DEPTH, XAC_REASONS
} XenosAppConfReason;
const char *xenos_app_conf_name(XenosAppConfReason reason);

typedef struct {
  int rowsTop;
  uint32_t enter, backoff, forgive;
  int textures;                      /* A1b: "textures on" */
  int32_t nearest;                   /* A1b: "nearest N", N/65536 texel added to NEAREST coordinates (signed; default 0) */
  uint32_t zscale;                   /* r25: "zscale N" (default 1) */
  int homogeneous;                   /* r28: "homogeneous on|off" (default off) */
  int depthFree;                     /* r53e: "depthfree on|off" (default off) */
  int mipmaps;                       /* r39: "mipmaps gpu|cpu" (default cpu, 0) */
  int lodGpu;                        /* r46y (decision 61): "lod gpu|cpu" (default cpu, 0): the GPU chooses every mipmapped level */
  int border;                        /* r42: "border cpu|gpu|gpu-opaque" (0, 1, 2; default cpu) */
  int keepConstants;                 /* r45: "constants send|keep" (0, 1; default send) */
  int rgbShared;                     /* r45: "programs rgb|shared" (0, 1; default rgb): RGB batches on the RGBA program */
  int uploadsOnce;                   /* r46: "uploads again|once" (0, 1; default again): a frame built again with more bands does
                                        not convert its textures and write its vertices again */
  uint32_t margin;                   /* r46: "margin N" (2 to 64; default 64): the words C adds to each strip's count
                                        (xenos_raster_strip_margin) */
  uint32_t cacheMiB;                 /* r46: "cache N" (1 to 96; default 0, none): the texture area kept between frames, N MiB
                                        (xenos_texture_place: a level already converted there is not converted again) */
  uint32_t capture[4], captures;     /* r46: "capture N" (up to 4 lines): the drawable written to /var/tmp at frame N's end */
  int copyBlock;                     /* r46: "copy pixel|block" (0, 1; default pixel): xenos_app_copy_picture_blocks */
  int submitKernel;                  /* r46p (A2): "submit kernel|fixed" (default fixed): one submission's words from the kernel's
                                        XenosGPUSubmitWords (xenos_submit_words: 4,096 to 7,680; 4,096 without it), C's limit
                                        the same (not under count on); fixed: 4,096 */
  int count;                         /* r46n: "count on|off" (default off): C refuses no frame as too long; each GPU frame's
                                        bands counted to its end ("app count"); a frame with a band over XR_PART_WORDS is not
                                        drawn (the drawable keeps the last picture for that frame) */
  uint32_t copiers;                  /* r46k: "copiers N" (1 to 3; default 1): with copy block, the block rows shared by the
                                        frame's thread and N - 1 copy threads, all done before the frame end returns */
  int convertTile;                   /* r46: "convert texel|tile" (0, 1; default texel): textures converted a 32x32 tile at a time
                                        in cached memory, then stored in order */
  int times;                         /* r40: "times on|off" (default off) */
  int background;                    /* r36: "background on|off|last" (default off) */
  int backgroundLast;                /* r46: "background last": the background read from the last GPU picture when the drawable
                                        still holds it (xenos_app_picture_matches), else converted as "on" */
  uint32_t census;                   /* r29: "census N" (1 to 1000000; default 0, none) */
  uint32_t record;                   /* r46s: "record N": frame N's raster calls written to /var/tmp (default 0, none) */
  int fullScreen;                    /* r46v: "fullscreen on" or "fullscreen N" (attach at the N-th GPU frame; on = 1): GPU frames shown on the whole screen through XenosGPU's full-screen
                                        attach (an administrator client, the test keys on); default off */
  int beginDraw;                     /* r49: "begin draw|clear" (default clear): with background, a frame begins at its first drawing too */
  uint32_t acceleratedBit;           /* r50e: "accelerated 0x2|0x100|0x2000|off" (default off): AGL_ACCELERATED (73) dropped from the
                                        chooser's list and this bit ORed into the renderer's and the formats' flags (the bit search) */
  int fsDrop;                        /* r53: "fsdrop on|off|N" (default off): dropped frames count toward `fullscreen N` and the attach
                                        may come on one; N (1000 to 15360) also caps the words at N while not attached (a test aid) */
  uint32_t fsDropCap;                /* r53: that N, 0 for none */
  uint32_t fsHoldMs;                 /* r54 (decision 114, row 270): "fshold off|N" (default off; N 250 to 2500 ms): attached, the
                                        presenter shows the last presented picture again when nothing was presented for N ms */
  uint32_t fsHoldMost;               /* r54: "fsholdmax T" (1 to 60 s, default 20): a hold presents again for at most T s in a row */
  uint32_t fsFormatBit;              /* r50i: "fsformat 0xBIT|off" (default off; one bit, 0x1 to 0x80000000): AGL_FULLSCREEN (54) dropped
                                        from the chooser's list (Apple's renderer finds no format with it, row 220) and this bit ORed
                                        into the renderer's and the formats' flags (the full-screen bit search, row 227) */
  uint32_t splitWords;               /* r50f: "split N|off" (default off; N at least 500): a band whose words pass N (or one submission)
                                        is cut between two batches; the next submission sets the band again and draws on in the EDRAM
                                        the first left (rows 216/221: kept on 0.0.6d8 under the full screen), then resolves */
  int sharedStreams;                 /* r50d: "streams shared|own" (default own): one stream group per band, VGT_INDX_OFFSET per batch */
  int depthPart;                     /* r49: "depth part on|off" (default off): a frame's first depth clear may be of a part (xenos_raster_depth_part) */
  int hideWindow;                    /* r47a: "hide window" (default off): the program's windows ordered out while shown on the whole screen */
  int queueSame;                     /* r51a: "queue same" (1; default off, "queue full"): a drawing with the last queued one's
                                        state goes without it (xenos_raster_queue_same) */
  int rasterThread;                  /* r48 (decisions 63 (3b), 64): "raster thread" (1; default off): the drawings' raster on a thread
                                        of its own (xenos_raster_queue); a refusal found late skips the frame (counted, logged);
                                        r48c "raster pipeline" (2): the frame's begin, end, build and capture on it too;
                                        r48f "raster pair" (3): two such threads on alternate frames, built in order */
  int presentThread;                 /* r46z (decision 61 (iii)): "present thread" (default off): copy and Present on a helper thread */
  int depthShadow;                   /* r20: "depth shadow" */
  int depthGpu;                      /* r46: "depth gpu": depth frames on the GPU without Apple's shadow (XgaHooks.depthGpu) */
  uint32_t badLine;                  /* the line number of XAC_BAD_LINE */
} XenosAppConf;

/* Pure: the configuration's text for this program. */
XenosAppConfReason xenos_app_conf_parse(const char *text, const char *program, XenosAppConf *out);
/* Pure: the resolved picture (as xenos_bands plans it) into a drawable of rowBytes per row, its first row at the top or the
   bottom. Words are copied as they are (U1: the alpha byte and the byte order not measured). */
void xenos_app_copy_picture(const XenosBands *plan, const volatile uint32_t *picture, uint8_t *drawable, uint32_t rowBytes,
                            int rowsTop);
/* r46 (conf `copy block`): the same, the picture read a 32 x 32 block at a time in address order (picture 8-byte aligned) */
void xenos_app_copy_picture_blocks(const XenosBands *plan, const volatile uint32_t *picture, uint8_t *drawable, uint32_t rowBytes,
                                   int rowsTop);
/* r46k (conf `copiers`): the block rows part, part + parts, ... of the same copy; the parts together write what
   xenos_app_copy_picture_blocks writes. xenos_app_copy_blocks_prepare once before any part (not thread-safe itself). */
void xenos_app_copy_blocks_prepare(void);
/* r46k (conf `copiers N`): starts N - 1 copy threads once (at most 2; fewer if a start fails); the threads in all, the caller
   counted. Later calls start nothing and return the same. Not thread-safe itself: one caller. */
uint32_t xenos_app_copiers_start(uint32_t copiers);
/* r46k: xenos_app_copy_picture_blocks shared by block rows between the caller and the started threads (all of it by the caller
   if none); returns when every part is written. One caller at a time. */
void xenos_app_copy_picture_shared(const XenosBands *plan, const volatile uint32_t *picture, uint8_t *drawable, uint32_t rowBytes,
                                   int rowsTop);
void xenos_app_copy_picture_blocks_part(const XenosBands *plan, const volatile uint32_t *picture, uint8_t *drawable, uint32_t rowBytes,
                                        int rowsTop, uint32_t part, uint32_t parts);
/* r46 (conf `background last`): 1 if the drawable holds the picture at samples places (the four corners, then spread by a
   fixed sequence), as xenos_app_copy_picture would have left it; 0 at the first that differs */
int xenos_app_picture_matches(const XenosBands *plan, const volatile uint32_t *picture, const uint8_t *drawable, uint32_t rowBytes,
                              int rowsTop, uint32_t samples);

/* The bundle's side (XENOS_GLD_APP only). setup: reads the configuration for this program; 1 if the app glue is set up. */
int xenos_gld_app_gpu_setup(const char *program, void (*line)(char kind, const char *name, const uint32_t *words, unsigned count));
uint32_t xenos_gld_app_gpu_accelerated(void);   /* r50e: the bits to OR in: the conf's `accelerated` and `fsformat` bits (0: off) */
/* r50k (row 227): the off-screen drawable (kind 0x35: width, height, row bytes, address) that stands in for the full-screen
   drawable (kind 0x36), which Apple's renderer refuses (X1b, 0x2715): the main display's own framebuffer, as the display
   reports it after AGL's capture (and any mode switch). 1 and out[] filled if the display can be one (32 bits a pixel, at
   most 2048 square, row bytes at least width times 4, an address); 0 otherwise. Pure: host-tested. */
int xenos_app_fs_drawable(uint32_t width, uint32_t height, uint32_t rowBytes, uint32_t bitsPerPixel, uint32_t address,
                          uint32_t out[4]);
uint32_t xenos_gld_app_gpu_fsformat(void);      /* r50i: the conf's `fsformat` bit (0: off; AGL_FULLSCREEN dropped when set) */
void xenos_gld_app_gpu_attach(uint32_t context, uint32_t type, uint32_t words);
void xenos_gld_app_gpu_forget(uint32_t context);
void xenos_gld_app_gpu_created(uint32_t where);   /* r34: gldCreateContext's first argument, after it returned 0 */
#endif
