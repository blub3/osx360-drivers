/*
 * xenon_devirq.c: d25 (I1), see xenon_devirq.h. No library calls, no 64-bit arithmetic.
 */
#include "xenon_devirq.h"

unsigned int xdi_bridge_word(unsigned int vector, unsigned int pir)
{
    return XDI_ENABLED | ((1u << pir) << XDI_TARGET_SHIFT) | XDI_LEVEL | (vector >> XDI_IRQ_SHIFT);
}

unsigned int xdi_retarget(unsigned int word, unsigned int pir)
{
    if ((word & XDI_ENABLED) == 0) {
        return word;
    }
    return (word & ~XDI_TARGET_MASK) | ((1u << pir) << XDI_TARGET_SHIFT);
}

const char *xdi_move_check(unsigned int want, unsigned int permitted, unsigned int current,
                           unsigned int in_tiger, unsigned int observer, int gpu_routing, int gpu_driver)
{
    if (permitted == 0) {
        return "refused: no XenonDeviceInterruptMove in the personality";
    }
    if (want >= XDI_MAX_PIR) {
        return "refused: no such PIR";
    }
    if (want == current) {
        return "no change: the devices are there already";
    }
    if (want == 0) {
        return 0;   /* the way back is always allowed */
    }
    if (want != permitted) {
        return "refused: the personality permits another PIR";
    }
    if (want == observer) {
        return "refused: that PIR is the hang watch's observer";
    }
    if ((in_tiger & (1u << want)) == 0) {
        return "refused: that PIR does not run Tiger";
    }
    if (!gpu_routing) {
        return "refused: XenonGPUInterrupt is off (vector 0x58 would panic on that PIR)";
    }
    if (gpu_driver) {
        return "refused: a driver handles vector 0x58 (not tested on another PIR)";
    }
    return 0;
}

static unsigned int put(char *b, unsigned int n, unsigned int max, const char *s)
{
    while (*s != 0 && n + 1 < max) {
        b[n++] = *s++;
    }
    if (n < max) {
        b[n] = 0;
    }
    return n;
}

static unsigned int putdec(char *b, unsigned int n, unsigned int max, unsigned int v)
{
    /* By repeated subtraction of powers of ten, as xenon_hw.c: no division. */
    static const unsigned int p[10] = { 1000000000u, 100000000u, 10000000u, 1000000u, 100000u,
                                        10000u, 1000u, 100u, 10u, 1u };
    unsigned int i, d;
    int started = 0;

    for (i = 0; i < 10; i++) {
        for (d = 0; v >= p[i]; d++) {
            v -= p[i];
        }
        if (d != 0 || started || i == 9) {
            started = 1;
            if (n + 1 < max) {
                b[n++] = (char) ('0' + d);
            }
        }
    }
    if (n < max) {
        b[n] = 0;
    }
    return n;
}

static unsigned int puthex8(char *b, unsigned int n, unsigned int max, unsigned int v)
{
    static const char h[] = "0123456789abcdef";
    int s;

    for (s = 28; s >= 0 && n + 1 < max; s -= 4) {
        b[n++] = h[(v >> s) & 15];
    }
    if (n < max) {
        b[n] = 0;
    }
    return n;
}

static unsigned int putlist(char *b, unsigned int n, unsigned int max, const char *name,
                            const unsigned int *v, unsigned int count)
{
    unsigned int i;

    n = put(b, n, max, name);
    for (i = 0; i < count; i++) {
        n = put(b, n, max, i == 0 ? " " : ",");
        n = putdec(b, n, max, v[i]);
    }
    return n;
}

static unsigned int putwords(char *b, unsigned int n, unsigned int max, const char *name,
                             const unsigned int *w)
{
    unsigned int i;

    n = put(b, n, max, name);
    for (i = 0; i < XDI_BRIDGE_COUNT; i++) {
        n = put(b, n, max, " ");
        n = puthex8(b, n, max, w[i]);
    }
    return n;
}

unsigned int xdi_format(char *b, unsigned int max, const struct xdi_state *s, const unsigned int *hw)
{
    unsigned int n = 0;

    if (max == 0) {
        return 0;
    }
    b[0] = 0;
    n = put(b, n, max, "devirq: device PIR ");
    n = putdec(b, n, max, s->device_pir);
    n = put(b, n, max, "; permitted ");
    n = putdec(b, n, max, s->permitted);
    n = put(b, n, max, "; open want ");
    n = putdec(b, n, max, s->open_want);
    n = putlist(b, n, max, "; open", s->open, XDI_MAX_PIR);
    n = put(b, n, max, "; moves ");
    n = putdec(b, n, max, s->moves);
    n = put(b, n, max, ", refused ");
    n = putdec(b, n, max, s->refusals);
    n = put(b, n, max, "; open took ");
    n = putdec(b, n, max, s->open_wait_tb);
    n = put(b, n, max, " tb; masked 0x");
    n = puthex8(b, n, max, s->masked);
    n = put(b, n, max, "; last: ");
    n = put(b, n, max, s->last != 0 ? s->last : "none");
    n = putlist(b, n, max, "\nhandled", s->handled, XDI_MAX_PIR);
    n = putlist(b, n, max, "; of them 0x58", s->gpu, XDI_MAX_PIR);
    n = putwords(b, n, max, "\nshadow", s->shadow);
    if (hw != 0) {
        n = putwords(b, n, max, "\nread  ", hw);
    }
    n = put(b, n, max, "\n");
    return n;
}
