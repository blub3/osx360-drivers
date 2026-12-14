/*
 * devirq_test.c: host test of d25's device-interrupt move (src/Interrupts/xenon_devirq.c).
 *   cc -std=c99 -Wall -W -I src/Interrupts -o /tmp/devirq_test test/devirq_test.c \
 *      src/Interrupts/xenon_devirq.c && /tmp/devirq_test
 * What it checks:
 *   1. for target 0 the word is d24's enableVector word, for every vector 0 to 127;
 *   2. for targets 0 to 5 the word is Linux 7.3's connect_pci_irq word (patch-7.3-xenon0.30.diff),
 *      for every vector a multiple of 4;
 *   3. the target field alone changes with the target, and stays inside 0x3F00;
 *   4. a retarget keeps every other bit, leaves a word without the enable bit as it is, and a
 *      retarget back to 0 gives d24's word again;
 *   5. the checks: no key, a PIR out of range, no change, the way back, another PIR than the key's,
 *      the observer, a PIR not in Tiger, the GPU vector's routing off, a GPU driver; else allowed;
 *   6. the text: the fields, the read-back line only when asked, never past a short buffer, always
 *      terminated;
 *   7. d26: the word sequence (xdi_retarget_all) on a model bridge: every enabled source masked first,
 *      one drain, then reconnected to the new thread; a source Tiger disables during the drain stays
 *      off, one Tiger enables during it is left alone; a move and the way back give d24's words again;
 *   8. d26: the proof's wait (xdi_prove_wait) on a model time base: a vector after 1 ms, none (the
 *      full 5 s, then XDI_PROVE_NONE), a time base that wraps, a vector at the very end, limit 0;
 *   9. d26: the text's new fields, the "no proof yet" before any, the longest text with them.
 */
#include <stdio.h>
#include <string.h>
#include "xenon_devirq.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
                                         printf(__VA_ARGS__); printf("\n"); } } while (0)

/* d24's enableVector: kXenonPCIBridgeRegIntEnabled (BIT23) | (1 << 8) | 0x80 | (vector >> 2) */
static unsigned int d24_word(unsigned int v) { return (1u << 23) | (1u << 8) | 0x80u | (v >> 2); }

/* Linux 7.3, connect_pci_irq(prio, target_cpu) */
static unsigned int linux_word(int prio, int target_cpu)
{
    unsigned int bits = 0x00800080;
    bits |= ((1 << target_cpu) & 0xFF) << 8;
    bits |= (prio >> 2) & 0x3F;
    return bits;
}

/* d26: a model bridge for xdi_retarget_all */
struct model {
    unsigned int hw[XDI_BRIDGE_COUNT];
    unsigned int log_irq[64], log_word[64], nlog, drains, drain_at;
    volatile unsigned int *shadow;
    int tiger_off, tiger_on;            /* during the drain: Tiger disables this IRQ / enables this one */
    unsigned int tiger_word;
};
static void m_write(void *ctx, unsigned int irq, unsigned int word)
{
    struct model *m = (struct model *) ctx;
    m->hw[irq] = word;
    if (m->nlog < 64) { m->log_irq[m->nlog] = irq; m->log_word[m->nlog] = word; m->nlog++; }
}
static void m_drain(void *ctx)
{
    struct model *m = (struct model *) ctx;
    m->drains++;
    m->drain_at = m->nlog;
    if (m->tiger_off >= 0) { m->shadow[m->tiger_off] = 0; m->hw[m->tiger_off] = 0; }
    if (m->tiger_on >= 0) { m->shadow[m->tiger_on] = m->tiger_word; m->hw[m->tiger_on] = m->tiger_word; }
}

/* d26: a model time base and count for xdi_prove_wait */
struct clock {
    unsigned int t, step, change_at, calls, started;
    unsigned int start;
};
static unsigned int c_tb(void *ctx)
{
    struct clock *c = (struct clock *) ctx;
    unsigned int now = c->t;
    if (!c->started) { c->started = 1; c->start = now; }
    c->t += c->step;
    c->calls++;
    return now;
}
static unsigned int c_count(void *ctx)
{
    struct clock *c = (struct clock *) ctx;
    return (c->started && (c->t - c->start) >= c->change_at) ? 8 : 7;   /* base 7; one vector makes 8 */
}

int main(void)
{
    unsigned int v, p, w, i;
    const char *r;
    char b[1024];

    /* 1, 2, 3 */
    for (v = 0; v < 128; v++) {
        CHECK(xdi_bridge_word(v, 0) == d24_word(v), "vector 0x%x: %08x, d24 %08x", v, xdi_bridge_word(v, 0), d24_word(v));
        for (p = 0; p < XDI_MAX_PIR; p++) {
            w = xdi_bridge_word(v, p);
            if ((v & 3) == 0) {
                CHECK(w == linux_word((int) v, (int) p), "vector 0x%x PIR %u: %08x, Linux %08x", v, p, w, linux_word((int) v, (int) p));
            }
            CHECK((w & ~XDI_TARGET_MASK) == (d24_word(v) & ~XDI_TARGET_MASK), "vector 0x%x PIR %u: other bits", v, p);
            CHECK((w & XDI_TARGET_MASK) == ((1u << p) << 8), "vector 0x%x PIR %u: target %08x", v, p, w & XDI_TARGET_MASK);
        }
    }
    /* 4 */
    for (v = 0; v < 128; v += 4) {
        for (p = 0; p < XDI_MAX_PIR; p++) {
            w = xdi_retarget(d24_word(v) | 0x00200000u, p);   /* with the latched bit set as well */
            CHECK(w == (xdi_bridge_word(v, p) | 0x00200000u), "retarget 0x%x to %u: %08x", v, p, w);
            CHECK(xdi_retarget(w, 0) == (d24_word(v) | 0x00200000u), "retarget 0x%x back", v);
        }
    }
    CHECK(xdi_retarget(0, 3) == 0, "a masked word stays 0");
    CHECK(xdi_retarget(0x0000017Fu, 3) == 0x0000017Fu, "a word without the enable bit stays as it is");

    /* 5: want, permitted, current, in_tiger, observer, gpu_routing, gpu_driver */
    r = xdi_move_check(3, 0, 0, 0x2F, 4, 1, 0);
    CHECK(r != 0 && strstr(r, "no XenonDeviceInterruptMove") != 0, "no key: %s", r ? r : "allowed");
    CHECK(xdi_move_check(0, 0, 0, 0x2F, 4, 1, 0) != 0, "no key, to 0: refused (no change)");
    r = xdi_move_check(6, 3, 0, 0x2F, 4, 1, 0);
    CHECK(r != 0 && strstr(r, "no such PIR") != 0, "PIR 6: %s", r ? r : "allowed");
    r = xdi_move_check(3, 3, 3, 0x2F, 4, 1, 0);
    CHECK(r != 0 && strstr(r, "no change") != 0, "3 to 3: %s", r ? r : "allowed");
    CHECK(xdi_move_check(0, 3, 3, 0x01, 4, 0, 1) == 0, "the way back is allowed whatever else holds");
    r = xdi_move_check(2, 3, 0, 0x2F, 4, 1, 0);
    CHECK(r != 0 && strstr(r, "another PIR") != 0, "2 with key 3: %s", r ? r : "allowed");
    r = xdi_move_check(4, 4, 0, 0x3F, 4, 1, 0);
    CHECK(r != 0 && strstr(r, "observer") != 0, "the observer: %s", r ? r : "allowed");
    r = xdi_move_check(3, 3, 0, 0x27, 4, 1, 0);
    CHECK(r != 0 && strstr(r, "does not run Tiger") != 0, "PIR 3 not in Tiger: %s", r ? r : "allowed");
    r = xdi_move_check(3, 3, 0, 0x2F, 4, 0, 0);
    CHECK(r != 0 && strstr(r, "XenonGPUInterrupt is off") != 0, "GPU routing off: %s", r ? r : "allowed");
    r = xdi_move_check(3, 3, 0, 0x2F, 4, 1, 1);
    CHECK(r != 0 && strstr(r, "driver handles vector 0x58") != 0, "GPU driver: %s", r ? r : "allowed");
    CHECK(xdi_move_check(3, 3, 0, 0x2F, 4, 1, 0) == 0, "0 to 3, the five with the observer on 4: allowed");
    CHECK(xdi_move_check(2, 2, 0, 0x2F, 4, 1, 0) == 0, "0 to 2: allowed");

    /* 6 */
    {
        struct xdi_state s;
        unsigned int hw[XDI_BRIDGE_COUNT];
        memset(&s, 0, sizeof(s));
        s.device_pir = 3; s.permitted = 3; s.open_want = 3; s.open[0] = 1; s.open[3] = 1;
        s.moves = 1; s.open_wait_tb = 1234; s.masked = 0x1CF6; s.last = "moved";
        s.handled[0] = 4000000000u; s.handled[3] = 77; s.gpu[3] = 1;
        for (i = 0; i < XDI_BRIDGE_COUNT; i++) {
            s.shadow[i] = (i == 10) ? xdi_bridge_word(0x4C, 3) : 0;
            hw[i] = s.shadow[i];
        }
        xdi_format(b, sizeof(b), &s, 0);
        printf("%s", b);
        CHECK(strstr(b, "device PIR 3; permitted 3; open want 3; open 1,0,0,1,0,0; moves 1, refused 0") != 0, "fields");
        CHECK(strstr(b, "open took 1234 tb; masked 0x00001cf6; last: moved") != 0, "fields 2");
        CHECK(strstr(b, "handled 4000000000,0,0,77,0,0; of them 0x58 0,0,0,1,0,0") != 0, "counts");
        CHECK(strstr(b, " 00800893 ") != 0, "the Ethernet word to PIR 3 (bridge IRQ 10): 00800893, as Linux's");
        CHECK(strstr(b, "read") == 0, "no read-back line unless asked");
        xdi_format(b, sizeof(b), &s, hw);
        CHECK(strstr(b, "\nread   00000000") != 0, "the read-back line");
        {   /* the longest text: every number 10 digits, the longest result */
            struct xdi_state m = s;
            for (i = 0; i < XDI_MAX_PIR; i++) { m.open[i] = 1; m.handled[i] = 4294967295u; m.gpu[i] = 4294967295u; }
            m.device_pir = 5; m.moves = m.refusals = m.open_wait_tb = 4294967295u; m.masked = 0xFFFF;
            m.last = "refused: Tiger's cpu_signal was not found (the hang watch resolves it)";
            xdi_format(b, sizeof(b), &m, hw);
            CHECK(strlen(b) + 1 < 960, "the longest text fits XenonPE's 1024 with room (d26: 960 with its fields): %u", (unsigned) strlen(b));
            printf("longest text: %u characters\n", (unsigned) strlen(b));
        }
        for (i = 0; i < 40; i++) {
            memset(b, 'x', sizeof(b));
            xdi_format(b, i, &s, hw);
            CHECK(i == 0 || strlen(b) < i, "max %u: terminated inside", i);
            CHECK(b[i] == 'x', "max %u: nothing written past the end", i);
        }
    }

    /* 7 */
    {
        static const unsigned int vec[XDI_BRIDGE_COUNT] = { 0, 0x74, 0x78, 0, 0x6C, 0x7C, 0x3C, 0x4C,
                                                            0, 0, 0x5C, 0x64, 0x50, 0, 0, 0 };
        volatile unsigned int shadow[XDI_BRIDGE_COUNT];
        unsigned int orig[XDI_BRIDGE_COUNT], en = 0, masked, k, nmask;
        struct model m;
        int pass;

        for (pass = 0; pass < 3; pass++) {
            memset(&m, 0, sizeof(m));
            m.shadow = shadow; m.tiger_off = -1; m.tiger_on = -1;
            en = 0;
            for (i = 0; i < XDI_BRIDGE_COUNT; i++) {
                shadow[i] = vec[i] ? d24_word(vec[i]) : 0;
                orig[i] = shadow[i];
                m.hw[i] = shadow[i];
                if (vec[i]) en |= 1u << i;
            }
            if (pass == 1) m.tiger_off = 5;
            if (pass == 2) { m.tiger_on = 3; m.tiger_word = xdi_bridge_word(0x40, 3); }
            masked = xdi_retarget_all(shadow, 3, m_write, m_drain, &m);
            CHECK(masked == en, "pass %d: masked 0x%04x, enabled 0x%04x", pass, masked, en);
            CHECK(m.drains == 1, "pass %d: one drain (%u)", pass, m.drains);
            for (k = 0, nmask = 0; k < XDI_BRIDGE_COUNT; k++) nmask += (en >> k) & 1;
            CHECK(m.drain_at == nmask, "pass %d: the drain after the %u masks (at %u)", pass, nmask, m.drain_at);
            for (k = 0; k < m.drain_at; k++) {
                CHECK(m.log_word[k] == 0 && ((en >> m.log_irq[k]) & 1), "pass %d: write %u before the drain masks", pass, k);
            }
            for (k = m.drain_at; k < m.nlog; k++) {
                CHECK(m.log_word[k] == xdi_bridge_word(vec[m.log_irq[k]], 3), "pass %d: write %u connects IRQ %u to PIR 3: %08x",
                      pass, k, m.log_irq[k], m.log_word[k]);
            }
            for (i = 0; i < XDI_BRIDGE_COUNT; i++) {
                unsigned int want = (pass == 1 && i == 5) ? 0 : (pass == 2 && i == 3) ? xdi_bridge_word(0x40, 3) :
                                    vec[i] ? xdi_bridge_word(vec[i], 3) : 0;
                CHECK(shadow[i] == want, "pass %d: IRQ %u shadow %08x, want %08x", pass, i, shadow[i], want);
                CHECK(m.hw[i] == shadow[i], "pass %d: IRQ %u bridge %08x, shadow %08x", pass, i, m.hw[i], shadow[i]);
            }
            /* the way back */
            m.tiger_off = -1; m.tiger_on = -1; m.nlog = 0; m.drains = 0;
            masked = xdi_retarget_all(shadow, 0, m_write, m_drain, &m);
            for (i = 0; i < XDI_BRIDGE_COUNT; i++) {
                unsigned int want = (pass == 1 && i == 5) ? 0 : (pass == 2 && i == 3) ? xdi_bridge_word(0x40, 0) : orig[i];
                CHECK(shadow[i] == want && m.hw[i] == want, "pass %d back: IRQ %u shadow %08x bridge %08x, want %08x",
                      pass, i, shadow[i], m.hw[i], want);
            }
            CHECK(m.drains == 1, "pass %d back: one drain", pass);
        }
    }

    /* 8 */
    {
        struct clock c;
        unsigned int got;

        memset(&c, 0, sizeof(c)); c.step = 1000; c.change_at = 50000;            /* a vector after 1 ms */
        got = xdi_prove_wait(c_tb, c_count, &c, 7, XDI_PROVE_LIMIT_TB);
        CHECK(got != XDI_PROVE_NONE && got >= 50000 && got <= 52000, "a vector after 1 ms: %u tb", got);
        memset(&c, 0, sizeof(c)); c.step = 1000; c.change_at = 0xFFFFFFFFu;      /* none */
        got = xdi_prove_wait(c_tb, c_count, &c, 7, XDI_PROVE_LIMIT_TB);
        CHECK(got == XDI_PROVE_NONE, "none: %u", got);
        CHECK(c.t - c.start >= XDI_PROVE_LIMIT_TB && c.t - c.start <= XDI_PROVE_LIMIT_TB + 3000,
              "none: waited the full 5 s (%u tb)", c.t - c.start);
        memset(&c, 0, sizeof(c)); c.t = 0xFFFFFF00u; c.step = 1000; c.change_at = 0xFFFFFFFFu;   /* wraps */
        got = xdi_prove_wait(c_tb, c_count, &c, 7, XDI_PROVE_LIMIT_TB);
        CHECK(got == XDI_PROVE_NONE && c.t - c.start >= XDI_PROVE_LIMIT_TB, "a wrapping time base: the full wait (%u tb)",
              c.t - c.start);
        memset(&c, 0, sizeof(c)); c.t = 0xFFFFFF00u; c.step = 1000; c.change_at = 2000000;
        got = xdi_prove_wait(c_tb, c_count, &c, 7, XDI_PROVE_LIMIT_TB);
        CHECK(got != XDI_PROVE_NONE && got >= 2000000 && got <= 2002000, "a wrapping time base, a vector after 40 ms: %u", got);
        memset(&c, 0, sizeof(c)); c.step = 1000; c.change_at = XDI_PROVE_LIMIT_TB + 1000;   /* at the very end */
        got = xdi_prove_wait(c_tb, c_count, &c, 7, XDI_PROVE_LIMIT_TB);
        CHECK(got != XDI_PROVE_NONE, "a vector at the very end counts: %u", got);
        memset(&c, 0, sizeof(c)); c.step = 1000; c.change_at = 0xFFFFFFFFu;
        got = xdi_prove_wait(c_tb, c_count, &c, 7, 0);
        CHECK(got == XDI_PROVE_NONE && c.calls <= 3, "limit 0, none: at once (%u calls)", c.calls);
        memset(&c, 0, sizeof(c)); c.step = 1000; c.change_at = 0;
        got = xdi_prove_wait(c_tb, c_count, &c, 7, XDI_PROVE_LIMIT_TB);
        CHECK(got != XDI_PROVE_NONE && got <= 2000, "a vector there already: %u", got);
    }

    /* 9 */
    {
        struct xdi_state s;
        memset(&s, 0, sizeof(s));
        s.device_pir = 0; s.permitted = 3; s.open[0] = 1; s.open[3] = 1; s.moves = 2; s.masked = 0x1CF6;
        s.last = "moved back: no device vector from the bridge on the new PIR within 5 s (d26)";
        s.handled[0] = 500; s.bridge[0] = 499; s.gpu[0] = 1;
        s.prove_limit_tb = XDI_PROVE_LIMIT_TB; s.prove_tb = XDI_PROVE_NONE; s.unproved = 1;
        xdi_format(b, sizeof(b), &s, 0);
        printf("%s", b);
        CHECK(strstr(b, "devirq: device PIR 0; permitted 3; open want 0; open 1,0,0,1,0,0; moves 2, refused 0; open took 0 tb; "
                        "masked 0x00001cf6; last: moved back: no device vector") != 0, "d26 first line");
        CHECK(strstr(b, "\nhandled 500,0,0,0,0,0; of them 0x58 1,0,0,0,0,0; from the bridge 499,0,0,0,0,0\n") != 0, "d26 counts");
        CHECK(strstr(b, "\nproof: within 250000000 tb; last took none; proved 0, moved back 1\n") != 0, "d26 proof none");
        s.unproved = 0; s.prove_tb = 0;
        xdi_format(b, sizeof(b), &s, 0);
        CHECK(strstr(b, "last took no proof yet; proved 0, moved back 0") != 0, "d26 before any proof");
        s.proved = 1; s.prove_tb = 61234;
        xdi_format(b, sizeof(b), &s, 0);
        CHECK(strstr(b, "last took 61234 tb; proved 1, moved back 0") != 0, "d26 proved");
        {
            struct xdi_state m = s;
            unsigned int hw[XDI_BRIDGE_COUNT];
            for (i = 0; i < XDI_BRIDGE_COUNT; i++) hw[i] = 0xFFFFFFFFu;
            for (i = 0; i < XDI_MAX_PIR; i++) { m.open[i] = 1; m.handled[i] = m.gpu[i] = m.bridge[i] = 4294967295u; }
            m.device_pir = 5; m.moves = m.refusals = m.open_wait_tb = 4294967295u; m.masked = 0xFFFF;
            m.prove_limit_tb = m.prove_tb = m.proved = m.unproved = 4294967294u;
            m.last = "moved back: no device vector from the bridge on the new PIR within 5 s (d26)";
            xdi_format(b, sizeof(b), &m, hw);
            CHECK(strlen(b) + 1 < 960, "d26's longest text fits XenonPE's and xhwbeat's 1024: %u", (unsigned) strlen(b));
            printf("d26 longest text: %u characters\n", (unsigned) strlen(b));
        }
    }

    printf(fails ? "devirq_test: %d FAILED\n" : "devirq_test: all passed\n", fails);
    return fails != 0;
}
