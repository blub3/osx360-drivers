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
 *      terminated.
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
            CHECK(strlen(b) + 1 < 700, "the longest text fits XenonPE's 1024 with room: %u", (unsigned) strlen(b));
            printf("longest text: %u characters\n", (unsigned) strlen(b));
        }
        for (i = 0; i < 40; i++) {
            memset(b, 'x', sizeof(b));
            xdi_format(b, i, &s, hw);
            CHECK(i == 0 || strlen(b) < i, "max %u: terminated inside", i);
            CHECK(b[i] == 'x', "max %u: nothing written past the end", i);
        }
    }

    printf(fails ? "devirq_test: %d FAILED\n" : "devirq_test: all passed\n", fails);
    return fails != 0;
}
