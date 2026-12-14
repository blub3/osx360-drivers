/*
 * xenon_devirq.h: d25 (I1), the PCI bridge's device interrupts moved from PIR 0 to one other
 * hardware thread at run time, and back. Plain C: test/devirq_test.c checks it on the host.
 *
 * Off unless the XenonPE personality has XenonDeviceInterruptMove, the one PIR a move may go to.
 * Without it every request is refused, and the bridge words are the ones written before d25.
 *
 * The bridge register, as Linux has it (arch/powerpc/platforms/xenon/interrupt.c, connect_pci_irq
 * and its comment, Free60Project/linux-kernel-xbox360 patch-7.3-xenon0.30.diff):
 *   bridge_base 0xea000000 + 0x10 + 4 * the bridge IRQ (xenon_pci_irq_map);
 *   0x00800000 "enable(?)", 0x00200000 "latched", 0x00003F00 "cpu target" ((1 << target_cpu) << 8),
 *   0x00000080 "level sensitive", 0x0000007F "CPU IRQ" (the vector >> 2).
 * Linux 3.10.7 (0x0800180 | vector / 4) and 7.3 (target_cpu always 0) and this driver up to d24
 * target thread 0 only. That another target works is not shown by any source read.
 *
 * d26 (I2): a move to another thread proves itself in the same call, without the network or the disk.
 * After the words are written the caller waits, at most XDI_PROVE_LIMIT_TB time-base ticks (5 s at
 * 50 MHz), for a vector from a bridge source handled on the new thread (the run's ping every 0.2 s
 * makes one come). If none comes, the same call moves every source back to thread 0 (masked, drained,
 * reconnected, as the move itself) and reports "moved back: ...". So a target field that does not
 * work on this bridge costs 5 s of silent devices, not the console.
 */
#ifndef XENON_DEVIRQ_H
#define XENON_DEVIRQ_H

#ifdef __cplusplus
extern "C" {
#endif

#define XDI_BRIDGE_COUNT   16
#define XDI_ENABLED        0x00800000u
#define XDI_TARGET_SHIFT   8
#define XDI_TARGET_MASK    0x00003F00u
#define XDI_LEVEL          0x00000080u
#define XDI_IRQ_SHIFT      2
#define XDI_MAX_PIR        6
#define XDI_PROVE_LIMIT_TB 250000000u     /* d26: 5 s at the 50 MHz time base; below 0x80000000 */
#define XDI_PROVE_NONE     0xFFFFFFFFu    /* d26: xdi_prove_wait's answer when no vector came */

/* The word that connects vector to hardware thread pir (pir 0: the word of d24's enableVector). */
unsigned int xdi_bridge_word(unsigned int vector, unsigned int pir);

/* An enabled word with its target replaced by pir; a word without the enable bit is returned as is. */
unsigned int xdi_retarget(unsigned int word, unsigned int pir);

/* NULL if a move to want may start; otherwise why not. in_tiger: PIRs running Tiger, bit n = PIR n. */
const char *xdi_move_check(unsigned int want, unsigned int permitted, unsigned int current,
                           unsigned int in_tiger, unsigned int observer, int gpu_routing, int gpu_driver);

struct xdi_state {
    unsigned int device_pir;                 /* the thread the bridge words target */
    unsigned int permitted;                  /* XenonDeviceInterruptMove; 0: none */
    unsigned int open_want;                  /* the secondary that keeps priority 0 at its EOIs; 0: none */
    unsigned int open[XDI_MAX_PIR];          /* 1: that secondary set priority 0 at its last EOI */
    unsigned int moves, refusals;
    unsigned int open_wait_tb;               /* time base ticks the last open took */
    unsigned int masked;                     /* the last move's masked bridge IRQs, bit n = IRQ n */
    unsigned int handled[XDI_MAX_PIR];       /* device vectors dispatched, per PIR (only with permitted) */
    unsigned int gpu[XDI_MAX_PIR];           /* of those, vector 0x58 */
    unsigned int bridge[XDI_MAX_PIR];        /* d26: of those, from a bridge source (the proof counts these) */
    unsigned int prove_limit_tb;             /* d26: XDI_PROVE_LIMIT_TB */
    unsigned int prove_tb;                   /* d26: ticks the last proof took; XDI_PROVE_NONE: none came */
    unsigned int proved, unproved;           /* d26: moves proved, and moved back for want of a vector */
    unsigned int shadow[XDI_BRIDGE_COUNT];   /* the last word this driver wrote to each */
    const char  *last;                       /* the last request's result */
};

/* d26: the callbacks of the two functions below (ctx is the caller's). */
typedef void         (*xdi_write_fn)(void *ctx, unsigned int irq, unsigned int word);
typedef void         (*xdi_drain_fn)(void *ctx);
typedef unsigned int (*xdi_read_fn)(void *ctx);

/* d26: the move's word sequence, for a move and for the way back. Every source enabled in shadow is
   masked (0 written, the shadow kept); drain() lets the old thread take what was delivered to it; then
   each source whose shadow word is still enabled is connected to pir (written, shadow updated). A source
   Tiger disabled meanwhile (shadow 0) stays off; one Tiger enabled meanwhile already targets the new
   thread (sDevPIR changed first) and is left alone. Returns the masked IRQs, bit n = IRQ n. */
unsigned int xdi_retarget_all(volatile unsigned int *shadow, unsigned int pir, xdi_write_fn write,
                              xdi_drain_fn drain, void *ctx);

/* d26: waits until count() differs from base, at most limit time-base ticks (limit below 0x80000000)
   after the first tb(); returns the ticks waited, or XDI_PROVE_NONE. A last look at count() after the
   limit, so a vector at the very end counts. Unsigned differences: a time base that wraps is fine. */
unsigned int xdi_prove_wait(xdi_read_fn tb, xdi_read_fn count, void *ctx, unsigned int base,
                            unsigned int limit);

/* One text: the state; with hw != NULL also the words read back from the bridge. */
unsigned int xdi_format(char *b, unsigned int max, const struct xdi_state *s, const unsigned int *hw);

#ifdef __cplusplus
}
#endif

#endif
