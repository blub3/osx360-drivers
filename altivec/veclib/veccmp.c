/*
 * veccmp: Apple's own vector libraries on fixed inputs, for AV-6's third
 * part (OSX360, altivec/LOG.md "veccmp"). The same binary runs on the G5
 * (the reference) and on Tiger 10.4.11 on the Xbox (10.4u SDK, deployment
 * target 10.4, ppc, cpusubtype ALL, -mcpu=750: this file itself compiles to
 * no vector instruction; every vector word runs inside Accelerate).
 *
 * Each case fills its inputs from a fixed generator (lcg() below, seed per
 * case), prints the inputs' FNV-1a hash (so both machines can be shown to
 * have computed on the same bytes), calls one library entry point, and
 * prints the output: its FNV-1a hash and every byte in hex. Float outputs
 * are printed as raw bits, so the comparison on the PC can apply a
 * tolerance where one is allowed (LOG.md, criteria V1 to V5).
 *
 * Which entry points hold which of the 22 emulated words is counted per
 * symbol in the G5's (Leopard's) libraries (LOG.md, "veccmp"); Tiger's
 * copies on the Xbox are not read. The cases marked "control" have none
 * of the 22 in Leopard's copy.
 *
 * Output lines: "# ..." comments (differ between machines), then per case
 *   case NAME lib=... in=FNV err=N bytes=B out=FNV
 *   d NAME +OFFSET HEX...   (64 bytes per line)
 * and "end cases=N errs=E".
 */
#include <Accelerate/Accelerate.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/sysctl.h>

#define W   61                      /* odd widths: vector bodies and scalar edges both run */
#define H   29
#define RB4 256                     /* ARGB8888 rowBytes (16-byte aligned rows) */
#define RB1 64                      /* Planar8 rowBytes */
#define W2  47                      /* scale target */
#define H2  41

static unsigned int lcg_state;
static void lcg_seed(unsigned int s) { lcg_state = s; }
static unsigned int lcg(void)        /* Numerical Recipes' LCG; the top byte is used */
{
    lcg_state = lcg_state * 1664525u + 1013904223u;
    return lcg_state;
}

static unsigned int fnv(const void *p, size_t n)
{
    const unsigned char *b = p;
    unsigned int h = 2166136261u;
    size_t i;
    for (i = 0; i < n; i++) {
        h ^= b[i];
        h *= 16777619u;
    }
    return h;
}

static int ncases, nerrs;

static void put(const char *name, const char *lib, unsigned int in, long err, const void *out, size_t n)
{
    const unsigned char *b = out;
    size_t i;
    ncases++;
    if (err)
        nerrs++;
    printf("case %s lib=%s in=%08x err=%ld bytes=%lu out=%08x\n", name, lib, in, err, (unsigned long) n, fnv(out, n));
    for (i = 0; i < n; i++) {
        if (i % 64 == 0)
            printf("d %s +%lu ", name, (unsigned long) i);
        printf("%02x", b[i]);
        if (i % 64 == 63 || i == n - 1)
            printf("\n");
    }
}

/* Buffers, 16-byte aligned (the libraries' vector loads ignore the low four address bits). */
static unsigned char a4[H * RB4] __attribute__((aligned(16)));
static unsigned char b4[H * RB4] __attribute__((aligned(16)));
static unsigned char o4[H2 * RB4 > H * RB4 ? H2 * RB4 : H * RB4] __attribute__((aligned(16)));
static unsigned char a1[H * RB1] __attribute__((aligned(16)));
static unsigned char o1[H * RB1] __attribute__((aligned(16)));
static unsigned char c1[H * RB1] __attribute__((aligned(16)));

/* Fill: random bytes, with row 0 all 0x00 and row 1 all 0xFF (saturation edges), padding 0. */
static void fill(unsigned char *p, int rb, int bpp, int w, int h, unsigned int seed)
{
    int x, y;
    lcg_seed(seed);
    memset(p, 0, (size_t) rb * h);
    for (y = 0; y < h; y++)
        for (x = 0; x < w * bpp; x++)
            p[y * rb + x] = y == 0 ? 0x00 : y == 1 ? 0xFF : (unsigned char) (lcg() >> 24);
}

static vImage_Buffer vb(void *p, int w, int h, int rb)
{
    vImage_Buffer v;
    v.data = p;
    v.width = w;
    v.height = h;
    v.rowBytes = rb;
    return v;
}

/* The ARGB output's significant bytes only (rows of w*4), so row padding never counts. */
static unsigned char pk[H2 * W2 * 4 > H * W * 4 ? H2 * W2 * 4 : H * W * 4];
static size_t pack(const unsigned char *p, int rb, int bytes_per_row, int h)
{
    int y;
    for (y = 0; y < h; y++)
        memcpy(pk + (size_t) y * bytes_per_row, p + (size_t) y * rb, bytes_per_row);
    return (size_t) bytes_per_row * h;
}

/* Formula checks for the five conversions, from the 10.4u SDK's Conversion.h comments (read on
 * the G5, 2026-12-08): independent of the library's version. Each counts the pixels of the packed
 * output (pk) that equal the formula. 16-bit pixels are big-endian in memory; ARGB8888 is A,R,G,B. */
static void conv_check(const char *name, int kind)
{
    int x, y, ok = 0;
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x++) {
            const unsigned char *s4 = a4 + y * RB4 + x * 4;          /* ARGB8888 source */
            const unsigned char *s2 = b4 + y * RB4 + x * 2;          /* 16-bit source */
            const unsigned char *s3 = b4 + y * RB4 + x * 3;          /* RGB888 source */
            unsigned int v = (unsigned int) s2[0] << 8 | s2[1], e16 = 0, r5, g, b5;
            unsigned char e8[4];
            int eq;
            if (kind == 0) {                       /* ARGB8888 -> ARGB1555 */
                e16 = ((s4[0] + 127u) / 255u) << 15 | ((s4[1] * 31u + 127u) / 255u) << 10 |
                      ((s4[2] * 31u + 127u) / 255u) << 5 | ((s4[3] * 31u + 127u) / 255u);
            } else if (kind == 1) {                /* ARGB8888 -> RGB565 */
                e16 = ((s4[1] * 31u + 127u) / 255u) << 11 | ((s4[2] * 63u + 127u) / 255u) << 5 |
                      ((s4[3] * 31u + 127u) / 255u);
            } else if (kind == 2) {                /* ARGB1555 -> ARGB8888 */
                r5 = v >> 10 & 31; g = v >> 5 & 31; b5 = v & 31;
                e8[0] = (unsigned char) ((v >> 15) * 255u);
                e8[1] = (unsigned char) ((r5 * 255u + 15u) / 31u);
                e8[2] = (unsigned char) ((g * 255u + 15u) / 31u);
                e8[3] = (unsigned char) ((b5 * 255u + 15u) / 31u);
            } else if (kind == 3) {                /* RGB565 -> ARGB8888, alpha 200 */
                r5 = v >> 11 & 31; g = v >> 5 & 63; b5 = v & 31;
                e8[0] = 200;
                e8[1] = (unsigned char) ((r5 * 255u + 15u) / 31u);
                e8[2] = (unsigned char) ((g * 255u + 31u) / 63u);
                e8[3] = (unsigned char) ((b5 * 255u + 15u) / 31u);
            } else {                               /* RGB888 + alpha plane -> premultiplied ARGB8888 */
                unsigned int a = c1[y * RB1 + x];
                e8[0] = (unsigned char) a;
                e8[1] = (unsigned char) ((a * s3[0] + 127u) / 255u);
                e8[2] = (unsigned char) ((a * s3[1] + 127u) / 255u);
                e8[3] = (unsigned char) ((a * s3[2] + 127u) / 255u);
            }
            if (kind < 2)
                eq = pk[(y * W + x) * 2] == (e16 >> 8) && pk[(y * W + x) * 2 + 1] == (e16 & 0xFF);
            else
                eq = memcmp(pk + (y * W + x) * 4, e8, 4) == 0;
            ok += eq;
        }
    printf("check %s formula equal=%d of %d\n", name, ok, W * H);
}

static void image_cases(void)
{
    static const int16_t k3[9] = { 1, 2, 1, 2, 4, 2, 1, 2, 1 };
    static const int16_t k5[25] = { -1, 0, 2, 0, -1, 0, 3, -2, 3, 0, 2, -2, 9, -2, 2,
                                    0, 3, -2, 3, 0, -1, 0, 2, 0, -1 };
    static const int16_t mm[16] = { 256, -30, 40, 0, 10, 200, -20, 5, -15, 25, 180, 30, 0, 12, -8, 240 };
    static const int16_t pre[4] = { -3, 7, -11, 13 };
    static const int32_t post[4] = { 128, -500, 1000, 64 };
    vImage_Buffer s4, t4, d4, s1, d1, d2, sr, sa;
    unsigned int in;
    long e;
    size_t n;

    s4 = vb(a4, W, H, RB4);
    t4 = vb(b4, W, H, RB4);
    d4 = vb(o4, W, H, RB4);
    s1 = vb(a1, W, H, RB1);
    d1 = vb(o1, W, H, RB1);

    /* Convolution, Planar8 (Leopard: _vConvolve_Planar8, _vConvPlanar8, _conv4_8_*: vmsum*) */
    fill(a1, RB1, 1, W, H, 101);
    in = fnv(a1, sizeof a1);
    memset(o1, 0, sizeof o1);
    e = vImageConvolve_Planar8(&s1, &d1, NULL, 0, 0, k3, 3, 3, 16, 0, kvImageEdgeExtend);
    n = pack(o1, RB1, W, H); put("conv_p8_3x3", "vImage", in, e, pk, n);
    memset(o1, 0, sizeof o1);
    e = vImageConvolve_Planar8(&s1, &d1, NULL, 0, 0, k5, 5, 5, 7, 0, kvImageEdgeExtend);
    n = pack(o1, RB1, W, H); put("conv_p8_5x5neg", "vImage", in, e, pk, n);
    memset(o1, 0, sizeof o1);
    e = vImageConvolve_Planar8(&s1, &d1, NULL, 0, 0, k3, 3, 3, 16, 77, kvImageBackgroundColorFill);
    n = pack(o1, RB1, W, H); put("conv_p8_3x3bg", "vImage", in, e, pk, n);

    /* Box and tent, Planar8 (10.4; Leopard: _vTentConvolve has vmsum*) */
    memset(o1, 0, sizeof o1);
    e = vImageBoxConvolve_Planar8(&s1, &d1, NULL, 0, 0, 5, 5, 0, kvImageEdgeExtend);
    n = pack(o1, RB1, W, H); put("box_p8_5x5", "vImage", in, e, pk, n);
    memset(o1, 0, sizeof o1);
    e = vImageTentConvolve_Planar8(&s1, &d1, NULL, 0, 0, 5, 5, 0, kvImageEdgeExtend);
    n = pack(o1, RB1, W, H); put("tent_p8_5x5", "vImage", in, e, pk, n);

    /* Convolution, ARGB8888 (Leopard: _vConvolve_ARGB8888, _conv4_8888_*) */
    fill(a4, RB4, 4, W, H, 202);
    in = fnv(a4, sizeof a4);
    {
        Pixel_8888 bg = { 255, 10, 20, 30 };
        memset(o4, 0, sizeof o4);
        e = vImageConvolve_ARGB8888(&s4, &d4, NULL, 0, 0, k3, 3, 3, 16, bg, kvImageEdgeExtend);
        n = pack(o4, RB4, W * 4, H); put("conv_argb_3x3", "vImage", in, e, pk, n);
        memset(o4, 0, sizeof o4);
        e = vImageConvolve_ARGB8888(&s4, &d4, NULL, 0, 0, k5, 5, 5, 7, bg, kvImageEdgeExtend | kvImageLeaveAlphaUnchanged);
        n = pack(o4, RB4, W * 4, H); put("conv_argb_5x5neg", "vImage", in, e, pk, n);
    }

    /* Matrix multiply (10.4; Leopard: _vMatrixMultiply_ARGB8888) */
    memset(o4, 0, sizeof o4);
    e = vImageMatrixMultiply_ARGB8888(&s4, &d4, mm, 256, pre, post, kvImageNoFlags);
    n = pack(o4, RB4, W * 4, H); put("matmul_argb", "vImage", in, e, pk, n);

    /* Alpha (Leopard: _vAlpha_Blend_*, _vPremultiplyData_*, _vUnpremultiplyData_*) */
    fill(b4, RB4, 4, W, H, 303);
    in = fnv(a4, sizeof a4) ^ fnv(b4, sizeof b4);
    memset(o4, 0, sizeof o4);
    e = vImageAlphaBlend_ARGB8888(&s4, &t4, &d4, kvImageNoFlags);
    n = pack(o4, RB4, W * 4, H); put("blend_argb", "vImage", in, e, pk, n);
    memset(o4, 0, sizeof o4);
    e = vImagePremultipliedAlphaBlend_ARGB8888(&s4, &t4, &d4, kvImageNoFlags);
    n = pack(o4, RB4, W * 4, H); put("preblend_argb", "vImage", in, e, pk, n);
    in = fnv(a4, sizeof a4);
    memset(o4, 0, sizeof o4);
    e = vImagePremultiplyData_ARGB8888(&s4, &d4, kvImageNoFlags);
    n = pack(o4, RB4, W * 4, H); put("premul_argb", "vImage", in, e, pk, n);
    memcpy(b4, o4, sizeof b4);                       /* premultiplied data back the other way */
    in = fnv(b4, sizeof b4);
    memset(o4, 0, sizeof o4);
    e = vImageUnpremultiplyData_ARGB8888(&t4, &d4, kvImageNoFlags);
    n = pack(o4, RB4, W * 4, H); put("unpremul_argb", "vImage", in, e, pk, n);

    /* Geometry (Leopard: shears hold vmsum*; scale and rotate are expected to use them, not read) */
    fill(a4, RB4, 4, W, H, 404);
    in = fnv(a4, sizeof a4);
    d2 = vb(o4, W2, H2, RB4);
    memset(o4, 0, sizeof o4);
    e = vImageScale_ARGB8888(&s4, &d2, NULL, kvImageNoFlags);
    n = pack(o4, RB4, W2 * 4, H2); put("scale_argb", "vImage", in, e, pk, n);
    {
        Pixel_8888 bg = { 255, 0, 128, 255 };
        memset(o4, 0, sizeof o4);
        e = vImageRotate_ARGB8888(&s4, &d4, NULL, 0.3f, bg, kvImageBackgroundColorFill);
        n = pack(o4, RB4, W * 4, H); put("rotate_argb", "vImage", in, e, pk, n);
    }

    /* Conversions (10.4; Leopard: _vARGB1555toARGB8888, _vRGB565toARGB8888, ... hold vmul*) */
    fill(a4, RB4, 4, W, H, 505);
    in = fnv(a4, sizeof a4);
    memset(o4, 0, sizeof o4);
    e = vImageConvert_ARGB8888toARGB1555(&s4, &d4, kvImageNoFlags);
    n = pack(o4, RB4, W * 2, H); put("argb8888_to_1555", "vImage", in, e, pk, n);
    conv_check("argb8888_to_1555", 0);
    memset(o4, 0, sizeof o4);
    e = vImageConvert_ARGB8888toRGB565(&s4, &d4, kvImageNoFlags);
    n = pack(o4, RB4, W * 2, H); put("argb8888_to_565", "vImage", in, e, pk, n);
    conv_check("argb8888_to_565", 1);
    fill(b4, RB4, 2, W, H, 606);                     /* 16-bit pixels from random bytes */
    in = fnv(b4, sizeof b4);
    memset(o4, 0, sizeof o4);
    e = vImageConvert_ARGB1555toARGB8888(&t4, &d4, kvImageNoFlags);
    n = pack(o4, RB4, W * 4, H); put("argb1555_to_8888", "vImage", in, e, pk, n);
    conv_check("argb1555_to_8888", 2);
    memset(o4, 0, sizeof o4);
    e = vImageConvert_RGB565toARGB8888(200, &t4, &d4, kvImageNoFlags);
    n = pack(o4, RB4, W * 4, H); put("rgb565_to_8888", "vImage", in, e, pk, n);
    conv_check("rgb565_to_8888", 3);
    fill(b4, RB4, 3, W, H, 707);                     /* RGB888 */
    fill(c1, RB1, 1, W, H, 808);                     /* its alpha plane */
    in = fnv(b4, sizeof b4) ^ fnv(c1, sizeof c1);
    sr = vb(b4, W, H, RB4);
    sa = vb(c1, W, H, RB1);
    memset(o4, 0, sizeof o4);
    e = vImageConvert_RGB888toARGB8888(&sr, &sa, 0, &d4, 1, kvImageNoFlags);
    n = pack(o4, RB4, W * 4, H); put("rgb888_to_argb_pre", "vImage", in, e, pk, n);
    conv_check("rgb888_to_argb_pre", 4);
    {
        Pixel_8888 bg = { 255, 40, 80, 120 };
        in = fnv(a4, sizeof a4);
        memset(b4, 0, sizeof b4);
        e = vImageFlatten_ARGB8888ToRGB888(&s4, &sr, bg, 0, kvImageNoFlags);
        n = pack(b4, RB4, W * 3, H); put("flatten_argb_to_rgb", "vImage", in, e, pk, n);
    }
}

/* vBigNum (Leopard: vU*Multiply hold vmsumuhm, vmulouh, vmuleuh). 32 operand pairs each.
 * The 10.4u SDK's vBigNum.h declares these only with __VEC__ on ppc (vBigNum.h:118), and this
 * file is built without AltiVec. The prototypes are the SDK's (three pointers, no return value)
 * with the vU128/vU256/vU512 union pointers written as void pointers: the same calling convention.
 * Each operand is 16-byte aligned, as the unions are with __VEC__. */
extern void vU128FullMultiply(const void *a, const void *b, void *result);
extern void vU256FullMultiply(const void *a, const void *b, void *result);
extern void vU512HalfMultiply(const void *a, const void *b, void *result);

static unsigned int bn_a[32][16] __attribute__((aligned(16)));   /* up to 512 bits */
static unsigned int bn_b[32][16] __attribute__((aligned(16)));
static unsigned int bn_r[32][32] __attribute__((aligned(16)));   /* up to 1024 bits */

/* The same products in plain C, independent of any library version: n-limb operands, most
 * significant limb first (vBigNum.h's layout: s.MSW at the lowest address), full 2n-limb
 * product. The "Half" functions are checked against the low n limbs of it; that reading of
 * "Half" is mine (the header's comments do not say), and the G5's run confirms or refutes it. */
static void cmul(const unsigned int *a, const unsigned int *b, int n, unsigned int *p)
{
    int i, j;
    unsigned long long t;
    for (i = 0; i < 2 * n; i++)
        p[i] = 0;
    for (i = n - 1; i >= 0; i--) {
        unsigned int carry = 0;
        for (j = n - 1; j >= 0; j--) {
            t = (unsigned long long) a[i] * b[j] + p[i + j + 1] + carry;
            p[i + j + 1] = (unsigned int) t;
            carry = (unsigned int) (t >> 32);
        }
        p[i] = carry;
    }
}

static void bn_check(const char *name, int n, int half)
{
    static unsigned int p[32];
    int i, ok = 0;
    for (i = 0; i < 32; i++) {
        cmul(bn_a[i], bn_b[i], n, p);
        if (memcmp(bn_r[i], half ? p + n : p, (half ? n : 2 * n) * sizeof(unsigned int)) == 0)
            ok++;
    }
    printf("check %s c-product equal=%d of 32\n", name, ok);
}

static void bignum_cases(void)
{
    int i, j;
    unsigned int in;
    lcg_seed(909);
    for (i = 0; i < 32; i++)
        for (j = 0; j < 16; j++) {
            bn_a[i][j] = i == 0 ? 0xFFFFFFFFu : lcg();   /* pair 0: all ones times all ones */
            bn_b[i][j] = i == 0 ? 0xFFFFFFFFu : lcg();
        }
    in = fnv(bn_a, sizeof bn_a) ^ fnv(bn_b, sizeof bn_b);
    memset(bn_r, 0, sizeof bn_r);
    for (i = 0; i < 32; i++)
        vU128FullMultiply(bn_a[i], bn_b[i], bn_r[i]);
    put("vU128FullMultiply", "vecLib", in, 0, bn_r, sizeof bn_r);
    bn_check("vU128FullMultiply", 4, 0);
    memset(bn_r, 0, sizeof bn_r);
    for (i = 0; i < 32; i++)
        vU256FullMultiply(bn_a[i], bn_b[i], bn_r[i]);
    put("vU256FullMultiply", "vecLib", in, 0, bn_r, sizeof bn_r);
    bn_check("vU256FullMultiply", 8, 0);
    memset(bn_r, 0, sizeof bn_r);
    for (i = 0; i < 32; i++)
        vU512HalfMultiply(bn_a[i], bn_b[i], bn_r[i]);
    put("vU512HalfMultiply", "vecLib", in, 0, bn_r, sizeof bn_r);
    bn_check("vU512HalfMultiply", 16, 1);
}

/* vDSP and BLAS, float. vclipc holds vsumsws in Leopard's copy; the others are controls. */
#define NF 1000
static float fa[NF + 16] __attribute__((aligned(16)));
static float fb[NF + 16] __attribute__((aligned(16)));
static float fc[NF + 16] __attribute__((aligned(16)));

static float frand(void)                             /* exact: a 24-bit integer over 2^23, minus 1 */
{
    return (float) (lcg() >> 8) / 8388608.0f - 1.0f;
}

static void float_cases(void)
{
    int i;
    unsigned int in;
    float lo = -0.5f, hi = 0.25f, r;
    vDSP_Length nlo = 0, nhi = 0;
    unsigned int cnt[2];

    lcg_seed(1001);
    for (i = 0; i < NF + 16; i++) {
        fa[i] = frand();
        fb[i] = frand();
    }
    in = fnv(fa, sizeof fa) ^ fnv(fb, sizeof fb);

    memset(fc, 0, sizeof fc);
    vDSP_vclipc(fa, 1, &lo, &hi, fc, 1, NF, &nlo, &nhi);
    put("vDSP_vclipc", "vDSP", in, 0, fc, NF * sizeof(float));
    cnt[0] = (unsigned int) nlo;
    cnt[1] = (unsigned int) nhi;
    put("vDSP_vclipc_counts", "vDSP", in, 0, cnt, sizeof cnt);

    r = 0;
    vDSP_dotpr(fa, 1, fb, 1, &r, NF);                /* control */
    put("vDSP_dotpr", "vDSP", in, 0, &r, sizeof r);
    memset(fc, 0, sizeof fc);
    vDSP_conv(fa, 1, fb, 1, fc, 1, NF - 16, 16);     /* control: 984 outputs of a 16-tap filter */
    put("vDSP_conv", "vDSP", in, 0, fc, (NF - 16) * sizeof(float));
    memset(fc, 0, sizeof fc);
    cblas_sgemm(CblasRowMajor, CblasNoTrans, CblasNoTrans, 20, 20, 25, 1.0f, fa, 25, fb, 20, 0.0f, fc, 20);
    put("cblas_sgemm", "BLAS", in, 0, fc, 400 * sizeof(float));   /* control */
}

int main(void)
{
    int v = -1;
    size_t len = sizeof v;
    unsigned int caps = *(volatile unsigned int *) 0xffff8020;   /* commpage _cpu_capabilities (as in AV-1 and b2b) */

    if (sysctlbyname("hw.optional.altivec", &v, &len, NULL, 0) != 0)
        v = -1;
    printf("# veccmp: Apple's vector libraries on fixed inputs (OSX360, altivec/LOG.md \"veccmp\")\n");
    printf("# machine altivec=%d commpage capabilities=0x%08x\n", v, caps);
    image_cases();
    bignum_cases();
    float_cases();
    printf("end cases=%d errs=%d\n", ncases, nerrs);
    return 0;
}
