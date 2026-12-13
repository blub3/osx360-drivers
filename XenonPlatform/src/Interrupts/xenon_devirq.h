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
    unsigned int shadow[XDI_BRIDGE_COUNT];   /* the last word this driver wrote to each */
    const char  *last;                       /* the last request's result */
};

/* One text: the state; with hw != NULL also the words read back from the bridge. */
unsigned int xdi_format(char *b, unsigned int max, const struct xdi_state *s, const unsigned int *hw);

#ifdef __cplusplus
}
#endif

#endif
