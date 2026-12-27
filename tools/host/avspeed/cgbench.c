/*
 * cgbench: the same CoreGraphics work on avoff and avcold (platform, 2026-12-07). Draws into a
 * bitmap context, so it needs no window and no user at the console, and times each kind with the
 * timebase. CoreGraphics picks its vector routines (vecCGS*) when Tiger reports AltiVec (avcold:
 * the 22 trap and are emulated) and scalar ones when it does not (avoff): the same work both ways.
 *
 *   cgbench [ROUNDS]   each kind ROUNDS times (default 5); prints ms per kind and round
 *
 * Build on the G5 (since 2026-12-27; a plain gcc build is ppc7400, which Tiger refuses on the Xbox:
 * "Bad CPU type in executable"):
 *   gcc-4.0 -arch ppc -isysroot /Developer/SDKs/MacOSX10.4u.sdk -mmacosx-version-min=10.4 -force_cpusubtype_ALL -static-libgcc \
 *     -O1 -o cgbench cgbench.c -framework ApplicationServices
 */
#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/sysctl.h>
#include <ApplicationServices/ApplicationServices.h>

#define W 1024
#define H 768

static unsigned long long tb(void)
{
    unsigned int hi, lo, hi2;
    do {
        __asm__ volatile ("mftbu %0" : "=r" (hi));
        __asm__ volatile ("mftb %0"  : "=r" (lo));
        __asm__ volatile ("mftbu %0" : "=r" (hi2));
    } while (hi != hi2);
    return ((unsigned long long) hi << 32) | lo;
}

static void fills(CGContextRef c)          /* opaque and translucent rectangles */
{
    int i;
    for (i = 0; i < 400; i++) {
        CGContextSetRGBFillColor(c, (i % 7) / 7.0, (i % 5) / 5.0, (i % 3) / 3.0, (i & 1) ? 1.0 : 0.5);
        CGContextFillRect(c, CGRectMake((i * 37) % (W - 200), (i * 53) % (H - 150), 200, 150));
    }
}

static void strokes(CGContextRef c)        /* antialiased lines */
{
    int i;
    CGContextSetLineWidth(c, 2.0);
    for (i = 0; i < 2000; i++) {
        CGContextSetRGBStrokeColor(c, (i % 3) / 3.0, (i % 7) / 7.0, 0.5, 0.8);
        CGContextBeginPath(c);
        CGContextMoveToPoint(c, (i * 13) % W, (i * 7) % H);
        CGContextAddLineToPoint(c, (i * 29) % W, (i * 31) % H);
        CGContextStrokePath(c);
    }
}

static void images(CGContextRef c, CGImageRef img)   /* scaled and blended image draws */
{
    int i;
    for (i = 0; i < 40; i++) {
        CGContextSetAlpha(c, (i & 1) ? 1.0 : 0.6);
        CGContextDrawImage(c, CGRectMake((i * 41) % 400, (i * 23) % 300, 300 + i * 5, 220 + i * 3), img);
    }
    CGContextSetAlpha(c, 1.0);
}

static void text(CGContextRef c)           /* glyphs, antialiased */
{
    int i;
    CGContextSelectFont(c, "Helvetica", 14.0, kCGEncodingMacRoman);
    CGContextSetTextDrawingMode(c, kCGTextFill);
    CGContextSetRGBFillColor(c, 0, 0, 0, 1);
    for (i = 0; i < 300; i++)
        CGContextShowTextAtPoint(c, 10 + (i % 5) * 150, (i * 17) % (H - 20), "The quick brown fox jumps over", 30);
}

/* hw.tbfrequency is 8 bytes (sysctl -b, on Tiger and on Leopard); a 4-byte read works on the G5's Leopard but
 * failed on the Xbox's Tiger (2026-12-27): read 8, and take 4 where the kernel gives 4 (big-endian: first). */
static unsigned int tbfreq(void)
{
    unsigned long long q = 0;
    size_t len = sizeof q;

    if (sysctlbyname("hw.tbfrequency", &q, &len, 0, 0) != 0)
        return 0;
    return (len == 4) ? *(unsigned int *) &q : (unsigned int) q;
}

int main(int argc, char **argv)
{
    int rounds = (argc > 1) ? atoi(argv[1]) : 5, r, k;
    unsigned int freq = tbfreq();
    const char *name[4] = { "fills", "strokes", "images", "text" };
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    void *pix = calloc(W * H, 4), *src = calloc(256 * 256, 4);
    CGContextRef c, s;
    CGImageRef img;

    if (rounds < 1 || !pix || !src || freq == 0) {
        fprintf(stderr, "cgbench: setup failed\n");
        return 2;
    }
    c = CGBitmapContextCreate(pix, W, H, 8, W * 4, cs, kCGImageAlphaPremultipliedFirst);
    s = CGBitmapContextCreate(src, 256, 256, 8, 256 * 4, cs, kCGImageAlphaPremultipliedFirst);
    if (!c || !s) {
        fprintf(stderr, "cgbench: no bitmap context\n");
        return 2;
    }
    for (k = 0; k < 64; k++) {                  /* a source image with colour and alpha */
        CGContextSetRGBFillColor(s, (k % 4) / 4.0, (k % 3) / 3.0, (k % 5) / 5.0, 0.4 + (k % 6) / 10.0);
        CGContextFillEllipseInRect(s, CGRectMake((k * 19) % 200, (k * 11) % 200, 60, 60));
    }
    img = CGBitmapContextCreateImage(s);
    printf("cgbench: %dx%d ARGB, timebase %u Hz, %d rounds; ms per round\n", W, H, freq, rounds);
    for (k = 0; k < 4; k++) {
        printf("cgbench: %-8s", name[k]);
        for (r = 0; r < rounds; r++) {
            unsigned long long t0 = tb();
            if (k == 0) fills(c); else if (k == 1) strokes(c); else if (k == 2) images(c, img); else text(c);
            CGContextFlush(c);
            printf(" %8.1f", (double) (tb() - t0) * 1e3 / freq);
        }
        printf("\n");
    }
    return 0;
}
