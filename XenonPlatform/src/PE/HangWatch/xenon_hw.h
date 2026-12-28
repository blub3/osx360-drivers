/*
 * xenon_hw.h: the hang watch (platform, 2026-12-08; docs/platform-log.md, "a record of where each
 * processor is at a hang", W1 to W3). Behind the personality key XenonHangWatch, off by default.
 *
 * W1: a hook on perfIntHook (osfmk/ppc/interrupt.c, xnu-792.24.17: called for every interrupt type
 *     before the switch; a return other than KERN_SUCCESS goes on to the normal handling). On each
 *     decrementer interrupt (T_DECREMENTER, 0x24) it writes SRR0, SRR1, LR, SPRG1 (the thread) and the
 *     timebase into its own processor's ring of 8. Each processor writes only its own ring: no lock.
 * W2: once a period (timebase >> shift; 26 is 1.35 s at 49.875 MHz), the first processor to see the
 *     new period claims it (lwarx/stwcx.) and checks: a processor that has ticked before and had no
 *     decrementer for cpu_limit periods in a row, or a user heartbeat (XenonPE property
 *     XenonHangWatchBeat, set once a second by xhwbeat) unchanged for beat_limit periods once armed.
 * W3: on a trigger, the record (all rings) goes to emit(): the RAM record, the screen, and the panic
 *     sinks behind XenonHangWatchSinks. At most max_fires records, refire periods apart. No panic.
 *
 * d15 (2026-12-09, docs/platform-log.md "the watch d15"): the record names the kind of a stop.
 *   - each sample also keeps the process id and the first 8 characters of its name;
 *   - per hardware thread (PIR), XenonSMPIdle marks whether it is inside its EE-off spin, how many
 *     spins it began and the last time base it read; handleInterrupt counts external interrupts and
 *     IPIs and keeps the last vector (xhw_marks; written only with xhw_marks_on);
 *   - each check reads, for each processor, per_proc +0x814 (external interrupts) and the words at
 *     +0x80 and +0x998, the TLB-invalidate lock word at physical 0x5180, and panicstr,
 *     debugger_cpu and debugger_sync; the record prints them;
 *   - d16: from the first check on, each check hands a one-line status to alive() (the screen's last
 *     row; d15 did so only after the first record): a photo after any stop, even one of all
 *     processors at once, shows the last check. The line: the check and the records; per processor
 *     its decrementers in the last period; the lock word and the checks it was held; panicstr set
 *     and debugger_cpu; per processor its external interrupts in the last period and the last
 *     vector; the idle marks. The time each alive() call took is kept (alive_ticks, alive_max);
 *   - d17: once the row was drawn, the screen copy (XenonPE_GPU.cpp's band copy) leaves its rows
 *     alone (xhw_row_span, xhw_copy_ranges), so the screen saver's frames no longer reach it: the
 *     row drawn into GPU memory stays until the next check draws it again;
 *   - with probe on, after the first record with stopped processors, Tiger's cpu_signal sends each
 *     of them one AST message (SIGPast, what Tiger itself sends): its return value, the message word
 *     before it, and the target's IPI count then are kept; the record shows them beside the counts now.
 *     A bare IPI is not used: cpu_signal_handler waits about 31 ms for a sender's message and panics
 *     without one ("Lock pass timed out", read at 0x93a10 in Tiger 10.4.11).
 * The offsets are read from Tiger 10.4.11's mach_kernel (def99c6e...): get_threadtask (thread +0x25c),
 * get_bsdtask_info (task +0x194), proc_pid (proc +0x24), proc_selfname (p_comm at proc +0xc3),
 * cpu_signal_handler (per_proc +0x80 message word, +0x990 counted for signal 0, +0x998 for signal 2),
 * cpu_signal (0x93844), hw_rem_map and handlePF (the lock word at 0x5180).
 *
 * d18 (2026-12-10, docs/platform-log.md "R3's bottom row" and "d18"): the live row, one text row above
 *     the status row, drawn straight into GPU memory by each processor itself, so a photo after an
 *     all-at-once stop shows where each processor was without any check running after it:
 *   - per PIR p, XHW_LIVE_COLS columns from column XHW_LIVE_COLS * p: the PIR, the state cell, and the PC
 *     field "k 0009b2c4 00093a10" (k or u, SRR0 and LR of its latest decrementer sample), redrawn by
 *     the processor every XHW_LIVE_PC_EVERY-th decrementer, only the characters that changed;
 *   - the cell, written only with interrupts off and only by its own processor: '.' none of our paths,
 *     'W' the watch's check and status row, the class of an external (xhw_live_class) from the ack in
 *     handleInterrupt to its return, 'I' XenonSMPIdle's spin read one time base XHW_LIVE_FROZEN
 *     times in a row (a stopped time base);
 *   - the copy cell (column XHW_LIVE_COPY_COL): the PIR of the processor that began the band being
 *     copied, '.' between bands (XenonPE::hangWatchCopyMark, from the band copy);
 *   - the time spent drawing, per PIR and for the copy cell (XenonHangWatchLive, XenonHangWatchLiveCopy).
 *
 * d19 (2026-12-10, docs/platform-log.md "d19, the observer"): the observer, behind the key
 *     XenonHangWatchObserver (a PIR, 3 to 5; absent or anything else: off, and the build is d18):
 *   - one hardware thread that Tiger never runs leaves the release loop for a loop of its own in
 *     real mode (xenon_hw_obs.c), copied to the unused RAM at 0x0810A000 when XenonPE's property
 *     XenonHangWatchObserve is set (xhwbeat observe), with its block (struct xhw_obs) at 0x08108000;
 *   - it reads words by physical address (translated once at the arm, with pmap_extract, already
 *     imported) and draws three rows above the live row straight into the scanout: its pass counter,
 *     the time base, its own spin rate, then the lock word at 0x5180 and three named kernel words
 *     (XenonPE_HangWatch.cpp, kXenonObsWordNames), each processor's decrementers, idle spins and SIGP word, and each processor's four
 *     decrementer samples before the latest. A word that changed in the latest pass is green, and
 *     each shows the pass of its last change. It takes no lock, sends no interrupt, calls nothing;
 *   - the screen copy leaves its rows alone (xhw_keep_extra rows above the live row);
 *   - the release path checks the mailbox for 2 (the observer) before it releases a thread; the
 *     waiting loop itself is unchanged; Tiger cannot start the observer's PIR;
 *   - the check claims a period only forward (xhw_period_ahead): a lagging time base no longer
 *     claims an old period back (the false-fire suspicion of 2026-12-10).
 *
 * d20 (2026-12-10, docs/platform-log.md "d20"): the observer repaired after T6b, and the lock's holder:
 *   - the named words are resolved at boot (XenonPE::setupHangWatch); the arm walks no symbol table
 *     (it is freed after the linker's jettison: T6's O1);
 *   - the live row is drawn one font row above the status row (xhw_live_top), no longer at the keep
 *     span's top, where d19's observer row 0 covered it (T6b's photos);
 *   - four rows: row 0 the observer, the words, the lock word's holder and the phase cell; then one
 *     row per logical processor 0 to 2, filled once the processor's PIR is known, so the arm at one
 *     processor shows the ones started later: its decrementers, idle spins, SIGP word and kind
 *     (per_proc +0x80, +0x84, the per_proc found each pass through PerProcTable), and its five latest
 *     decrementer samples;
 *   - the phase cell names the step the observer runs: 'w' the stop check and the wait, 'a' the words,
 *     'b' the processors' words, 'c' the samples, 'd' the drawing; each drawn and flushed before its step;
 *   - with XenonHangWatchLockOwner, the eight places that take the lock at 0x5180 store their
 *     per_proc address (mfsprg rD,0) instead of 1 (XenonPE_HangWatch.cpp); the observer names the
 *     holder's PIR from it ('p': the per_proc's physical address, 'v': its virtual address).
 *
 * d28 (2026-12-28, docs/platform-log.md "d28"): the stamp row, behind the key XenonHangWatchStamps (a
 *     number; absent or 0: off, and the build is d27), so a photo after a stop orders the threads'
 *     last moments (Kc: the observer stopped together with Tiger, on I2 77 s after it):
 *   - one more text row, the keep span's top: above the observer's rows, or above the live row
 *     without the observer (xhw_stamp_top; xhw_keep_extra counts it); per PIR p, from column
 *     XHW_LIVE_COLS * p, "<p> s <stamp>": the time base's bits 16 to 47 as 8 hex digits (1.314 ms a
 *     unit, wrapping after 65 days), '-' until the first stamp;
 *   - 1 (XHW_STAMP_TIGER): each Tiger thread draws its stamp with its PC field, every
 *     XHW_LIVE_PC_EVERY-th decrementer, from that decrementer's own time base; only the changed
 *     digits; the time is counted in the live row's cost (XenonHangWatchLive);
 *   - 2 (XHW_STAMP_OBS): the observer cuts its wait into pieces of stamp_iv ticks (10 ms) and
 *     draws its stamp between them in its own PIR's group; its rate r counts the spins of the pieces;
 *   - 3: both.
 *
 * Kernel rules: no new import (perfIntHook and interrupt() are found at run time), no 64-bit
 * division, no lock, no allocation, no logging at interrupt time.
 */
#ifndef XENON_HW_H
#define XENON_HW_H

#define XHW_MAX_CPUS       6
#define XHW_SAMPLES        8          /* a power of two */
#define XHW_T_DECREMENTER  0x24       /* exception.h: 0x09 * T_VECTOR_SIZE (4) */
#define XHW_NOT_HANDLED    5          /* KERN_FAILURE: interrupt() goes on as without the hook */

/* savearea (osfmk/ppc/savearea.h): 64-bit save_srr0 at 0x180, save_srr1 0x188, save_lr 0x198; low words. */
#define XHW_SAVE_SRR0_LO   0x184
#define XHW_SAVE_SRR1_LO   0x18C
#define XHW_SAVE_LR_LO     0x19C
#define XHW_ACT_PER_PROC   0x200      /* thread (SPRG1) -> per_proc, as the AltiVec hook reads it */
#define XHW_MSR_PR         0x4000     /* SRR1: the interrupted code ran in user mode */

/* d15: offsets read from Tiger 10.4.11's mach_kernel (see above). */
#define XHW_THREAD_TASK    0x25C
#define XHW_TASK_PROC      0x194
#define XHW_PROC_PID       0x24
#define XHW_PROC_COMM      0xC3
#define XHW_PP_SIGP_WORD   0x80
#define XHW_PP_EXTERNALS   0x814
#define XHW_PP_SIGP0_COUNT 0x990
#define XHW_PP_SIGP2_COUNT 0x998
#define XHW_TLBIE_LOCK     0x5180     /* physical; taken with interrupts and translation off */
#define XHW_NAME_LEN       8

struct xhw_sample {
    unsigned int tb;                  /* timebase, low word */
    unsigned int srr0;                /* where the processor was */
    unsigned int srr1;                /* its MSR (PR: user mode) */
    unsigned int lr;
    unsigned int thread;              /* SPRG1 */
    unsigned int pid;                 /* d15: thread -> task -> proc; 0xffffffff if none */
    char         name[XHW_NAME_LEN];  /* d15: the first characters of p_comm, not terminated */
};                                    /* 32 bytes */

struct xhw_cpu {                      /* 384 bytes: three of the Xenon's 128-byte lines, one per processor */
    volatile unsigned int ticks;      /* decrementer interrupts seen; s[ticks % XHW_SAMPLES] is next */
    unsigned int          pad0[3];
    struct xhw_sample     s[XHW_SAMPLES];
    unsigned int          pad1[(384 - 16 - XHW_SAMPLES * 32) / 4];
} __attribute__((aligned(128)));

/* d15: written only by the hardware thread with this PIR (one 128-byte line each). */
struct xhw_mark {
    volatile unsigned int idle_in;    /* 1 inside XenonSMPIdle's EE-off spin */
    volatile unsigned int idle_count; /* spins begun */
    volatile unsigned int idle_tb;    /* the last time base the spin read */
    volatile unsigned int ext_count;  /* external interrupts taken by handleInterrupt */
    volatile unsigned int ext_ipi;    /* of them, the IPI vector */
    volatile unsigned int ext_last;   /* the last vector */
    volatile unsigned int live_cell;  /* d18: the character this PIR's cell shows */
    unsigned int          live_dec;   /* d18: decrementers since the PC field was last drawn */
    unsigned int          live_ticks; /* d18: time base ticks spent drawing this PIR's cell and field */
    unsigned int          live_max;   /* d18: the longest single draw */
    char                  live_pc[20];/* d18: the PC field as drawn */
    char                  live_ts[12];/* d28: this PIR's stamp as drawn (XHW_STAMP_LEN characters) */
    unsigned int          pad[14];
} __attribute__((aligned(128)));

struct xhw_state {
    volatile unsigned int enabled;
    volatile unsigned int period;     /* the last period claimed for a check */
    unsigned int          shift;      /* a period is 2^shift timebase ticks */
    volatile unsigned int beats;      /* the user heartbeat's counter; 0: not armed */
    unsigned int          cpu_limit, beat_limit, refire, max_fires;
    /* written only by the processor that holds the current period */
    unsigned int          checks, fires, fire_check;
    unsigned int          seen_ticks[XHW_MAX_CPUS], same[XHW_MAX_CPUS];
    unsigned int          seen_beats, beat_same;
    unsigned int          last_mask, last_beat_stalled;
    void                (*emit)(const char *text, unsigned int len);
    /* d15: read at each check by the processor holding the period (xhw_snapshot) */
    unsigned int          snap_ok;                   /* 1 once a snapshot was taken */
    unsigned int          perproc_table;             /* PerProcTable: 16 bytes a processor, per_proc at +0xC */
    volatile unsigned int *panicstr_p, *debugger_cpu_p, *debugger_sync_p;
    unsigned int          self_addr;                 /* xenon_hw_hook's address: locates XenonPlatform */
    unsigned int          ext_prev[XHW_MAX_CPUS], ext_delta[XHW_MAX_CPUS];
    unsigned int          sigp_word[XHW_MAX_CPUS], sigp0[XHW_MAX_CPUS], sigp2[XHW_MAX_CPUS];
    unsigned int          lock_word, lock_held;      /* 0x5180; checks in a row it was not 0 */
    unsigned int          panicstr, debugger_cpu, debugger_sync;
    unsigned int          tb_now;                    /* the time base of this check */
    unsigned int          tick_ok;                   /* d16: 1 once tick_prev holds a check's counts */
    unsigned int          tick_prev[XHW_MAX_CPUS], tick_delta[XHW_MAX_CPUS];   /* d16: per period */
    unsigned int          alive_ticks, alive_max;    /* d16: time base ticks of the last and longest alive() */
    const char           *panic_text;                /* XenonPE's unpacked panic text, if any */
    unsigned int          pir_of[XHW_MAX_CPUS];      /* logical processor -> PIR (marks) */
    unsigned int          probe_on, probe_mask, probe_check;
    unsigned int          probe_word[XHW_MAX_CPUS], probe_ret[XHW_MAX_CPUS], probe_ipi[XHW_MAX_CPUS];
    void                (*alive)(const char *text, unsigned int len);
    unsigned int        (*probe)(unsigned int cpu);  /* Tiger's cpu_signal(cpu, SIGPast, 0, 0) */
    /* d18: draws one character of the live row (column, character, ARGB colours); 0 until the
     * first status row was drawn and the live row blanked */
    void                (*live_glyph)(unsigned int col, unsigned int ch, unsigned int fg, unsigned int bg);
    volatile unsigned int copy_cell;                 /* d18: the copy cell's character */
    unsigned int          copy_ticks, copy_max;      /* d18: time drawing it (interrupts may be on) */
    /* d28: the stamp row (XenonHangWatchStamps); stamp_glyph draws one character of it, 0 unless the
     * key's bit XHW_STAMP_TIGER is set and the row was blanked */
    unsigned int          stamp_parts;
    void                (*stamp_glyph)(unsigned int col, unsigned int ch, unsigned int fg, unsigned int bg);
};

/* d18: the live row (see the header comment). */
#define XHW_LIVE_COLS       25
#define XHW_LIVE_CELL_COL   2
#define XHW_LIVE_PC_COL     4
#define XHW_LIVE_PC_LEN     19
#define XHW_LIVE_COPY_COL   152
#define XHW_LIVE_PC_EVERY   16
#define XHW_LIVE_FROZEN     100000
#define XHW_LIVE_NONE       0xffffffffu
#define XHW_LIVE_FG         0xFFFFFFFFu   /* white */
#define XHW_LIVE_GREY       0xFF505050u   /* '.' */
#define XHW_LIVE_GREEN      0xFF007000u   /* 'W' */
#define XHW_LIVE_BLUE       0xFF0030FFu   /* 'I' */
#define XHW_LIVE_RED        0xFFC00000u   /* 'P', an IPI */
#define XHW_LIVE_ORANGE     0xFFB05000u   /* the other externals */
#define XHW_LIVE_MAGENTA    0xFFA000A0u   /* the copy cell in a band */
#define XHW_LIVE_TEXT       0xFFFFD040u   /* the PC field: the status row's colours */
#define XHW_LIVE_BACK       0xFF102040u
/* d28: the stamp row (see the header comment): per PIR p, "<p> s <8 hex digits>" from column XHW_LIVE_COLS * p */
#define XHW_STAMP_COL       4
#define XHW_STAMP_LEN       8
#define XHW_STAMP_SHIFT     16           /* a stamp counts 2^16 time base ticks: 1.314 ms at 49.875 MHz */
#define XHW_STAMP_TIGER     1u           /* XenonHangWatchStamps' bits: Tiger's threads stamp at the PC field */
#define XHW_STAMP_OBS       2u           /* the observer stamps in its wait */
#define XHW_STAMP_ALL       3u

/* d19: the observer (see the header comment). Addresses are physical; unsigned long is 32 bits in the
 * kernel and holds a host pointer in the host test. */
#define XHW_OBS_ROWS        4            /* d20: row 0, then one row per logical processor */
#define XHW_OBS_COLS        156          /* 720p: (1280 - 32) / 8 */
#define XHW_OBS_WORDS       4            /* word[0] is the lock word at 0x5180, then the three named */
#define XHW_OBS_CPUS        3            /* logical processors 0 to 2 */
#define XHW_OBS_RING        5            /* d20: the latest sample and the four before it */
#define XHW_OBS_CPU_FIELDS  4            /* d20: d, i, s, k */
#define XHW_OBS_FIELDS      (XHW_OBS_WORDS + XHW_OBS_CPU_FIELDS * XHW_OBS_CPUS)
#define XHW_OBS_PP_SIGP     0x80         /* d20: per_proc's SIGP word (cpu_signal: busy, pass, function, sender) */
#define XHW_OBS_PP_KIND     0x84         /* d20: per_proc's SIGP kind (cpu_signal's second argument) */
#define XHW_OBS_PHASE_COL   126          /* d20: row 0's phase cell (d22: from 122, for the place and stage) */
#define XHW_OBS_MAGIC       0x584F4253u  /* "XOBS" */
#define XHW_OBS_MAILBOX_GO  2            /* the release loop's mailbox value for the observer */
#define XHW_OBS_BLOCK       0x08108000u  /* struct xhw_obs, at most 8 KiB */
#define XHW_OBS_CODE        0x0810A000u  /* the entry stub, then xhw_obs_main's copy, 8 KiB */
#define XHW_OBS_STACK_TOP   0x0810DFC0u  /* the stack, 0x0810C000 to 0x0810E000 */
#define XHW_OBS_STUB_WORDS  4
#define XHW_OBS_LOOP_WORDS  29           /* the release loop with the observer's dispatch */
#define XHW_OBS_C_LABEL     0            /* colour indexes into c_fg */
#define XHW_OBS_C_TEXT      1
#define XHW_OBS_C_NEW       2            /* the word changed in the latest pass */
#define XHW_OBS_C_ALARM     3            /* the time base stood */
#define XHW_OBS_GLYPHS      128          /* the font's first 128 glyphs are copied */
#define XHW_OBS_SLOTS       80           /* d20: 15 in row 0 (d22: 17), 19 per processor */
#define XHW_OBS_VALUES      96
/* The values a slot shows (v[]): */
#define XHW_OBS_V_PASSES    0
#define XHW_OBS_V_TB        1
#define XHW_OBS_V_RATE      2
#define XHW_OBS_V_RATE0     3
#define XHW_OBS_V_FROZEN    4            /* passes that ended on a standing time base, low 8 bits */
#define XHW_OBS_V_FROZE     5            /* 1 if this pass did */
#define XHW_OBS_V_VAL       8            /* + field: its value */
#define XHW_OBS_V_LAST      24           /* + field: the pass of its last change, low 16 bits */
#define XHW_OBS_V_RING      40           /* + 3 * (XHW_OBS_RING * slot + k): srr0, srr1, valid; k 0 the latest */
#define XHW_OBS_V_PIRC      85           /* d20: + slot: its PIR as a character, '-' while not known */
#define XHW_OBS_V_HOLD      88           /* d20: the lock word's holder: a PIR, '-' free, '?' not a slot's */
#define XHW_OBS_V_HOLDK     89           /* d20: 'p' the holder's per_proc physical address, 'v' virtual */
#define XHW_OBS_V_HOLDP     90           /* d22: the lock mark's place ('3' to '8'), '-' if the word has no mark */
#define XHW_OBS_V_HOLDS     91           /* d22: the lock mark's stage ('1' to '3'), '-' if the word has no mark */
/* How a slot is drawn: */
#define XHW_OBS_HOW_TEXT    0            /* hex, white */
#define XHW_OBS_HOW_NEW     1            /* hex, green */
#define XHW_OBS_HOW_FIELD   2            /* hex, green if field f changed in this pass, else white */
#define XHW_OBS_HOW_ALARM   3            /* hex, red if v[XHW_OBS_V_FROZE], else white */
#define XHW_OBS_HOW_KU      4            /* one character: 'u' or 'k' by srr1's PR bit, '-' if not valid */
#define XHW_OBS_HOW_CHAR    5            /* d20: one character, v[src] */

struct xhw_obs_slot {
    unsigned char  row, col, digits, how;
    unsigned short src, f;
};

struct xhw_obs {
    unsigned int          magic, version;
    volatile unsigned int stop;          /* Tiger: 1 = back to the release loop */
    unsigned int          pir;
    unsigned long         fb;            /* the scanout */
    unsigned int          width;         /* pixels, for the tiled index */
    unsigned int          columns;       /* characters drawn per row (at most XHW_OBS_COLS) */
    unsigned int          y[XHW_OBS_ROWS];/* each row's top pixel row */
    unsigned int          c_fg[4], c_back;/* as stored in the scanout (little-endian ARGB) */
    unsigned int          interval;      /* time base ticks per pass */
    unsigned int          frozen_limit;  /* time base reads without a change: it stands */
    unsigned int          refresh;       /* passes between full redraws, a power of two */
    unsigned long         font;          /* fontcopy below */
    unsigned long         mailbox, loop; /* this PIR's mailbox word; the release loop's 0x60 */
    unsigned int          phys_limit;    /* d20: a per_proc address read at run time is used only below it */
    unsigned int          nwords;
    unsigned long         word[XHW_OBS_WORDS];
    unsigned int          ncpu;          /* d20: slots, logical processors 0 to ncpu - 1 */
    unsigned long         pirw[XHW_OBS_CPUS];  /* d20: xhw.pir_of[i] */
    unsigned long         ppe[XHW_OBS_CPUS];   /* d20: PerProcTable[i]: +4 the per_proc's page, +0xC its address */
    unsigned long         dec[XHW_OBS_CPUS];   /* xhw_cpus[i].ticks */
    unsigned long         idlep[XHW_MAX_CPUS]; /* d20: xhw_marks[pir].idle_count, by PIR */
    unsigned long         samp[XHW_OBS_CPUS][XHW_SAMPLES];   /* s[k].srr0; srr1 4 bytes on */
    unsigned int          nslots;        /* the layout (xhw_obs_layout) */
    struct xhw_obs_slot   slot[XHW_OBS_SLOTS];
    unsigned short        tmpl[XHW_OBS_ROWS][XHW_OBS_COLS];   /* fixed text: character | colour << 8 */
    /* written by the observer */
    volatile unsigned int passes, tb, rate, rate0, frozen, full;
    volatile unsigned int phase;         /* d20: the step being run ('w', 'a', 'b', 'c', 'd') */
    unsigned int          pirs[XHW_OBS_CPUS];  /* d20: this pass's PIR per slot (XHW_MAX_CPUS: not known) */
    unsigned int          ppa[XHW_OBS_CPUS], ppv[XHW_OBS_CPUS];   /* d20: per_proc physical (0: none), virtual */
    unsigned int          val[XHW_OBS_FIELDS], last[XHW_OBS_FIELDS];
    unsigned int          v[XHW_OBS_VALUES];
    unsigned short        want[XHW_OBS_ROWS][XHW_OBS_COLS];   /* this pass's cells */
    unsigned short        shadow[XHW_OBS_ROWS][XHW_OBS_COLS]; /* the cells as drawn */
    unsigned char         fontcopy[XHW_OBS_GLYPHS * 16];
    /* d28: the observer's stamp (XHW_STAMP_OBS), appended so that no older offset moves */
    unsigned int          stamp_iv;      /* time base ticks between stamps in the wait; 0: none */
    unsigned int          stamp_y;       /* the stamp row's top pixel row */
    unsigned int          stamp_col;     /* the first digit's column: XHW_LIVE_COLS * pir + XHW_STAMP_COL */
    volatile unsigned int stamp, stamps; /* written by the observer: the latest stamp, the stamps drawn */
    unsigned char         stamp_shadow[XHW_STAMP_LEN];
};

extern struct xhw_cpu   xhw_cpus[XHW_MAX_CPUS];
extern struct xhw_state xhw;
extern struct xhw_mark  xhw_marks[XHW_MAX_CPUS];   /* d15: by PIR */
extern volatile unsigned int xhw_marks_on;
extern unsigned int     xhw_keep_extra;            /* d19: rows kept above the live row (observer) */

int  xenon_hw_hook(int type, void *ssp, unsigned int dsisr, unsigned long long dar);
void xenon_hw_park_self(void);        /* d14: XenonCPU::quiesceCPU (this processor goes offline) */
void xenon_hw_off(void);              /* d14: XenonPE::haltRestart (shutdown, restart) */

/* The parts without hardware access (host test: test/xhw_test.c). */
void         xhw_park(struct xhw_cpu *c);
void         xhw_note(struct xhw_cpu *c, unsigned int tb, unsigned int srr0, unsigned int srr1,
                      unsigned int lr, unsigned int thread);
void         xhw_note2(struct xhw_cpu *c, unsigned int tb, unsigned int srr0, unsigned int srr1,
                       unsigned int lr, unsigned int thread, unsigned int pid, const char *name);
void         xhw_tick_deltas(struct xhw_state *st, const struct xhw_cpu *cpus, unsigned int ncpu);   /* d16 */
int          xhw_row_span(unsigned int height, unsigned int font_h, unsigned int *lo, unsigned int *hi);   /* d17 */
unsigned int xhw_copy_ranges(unsigned int first, unsigned int end, unsigned int lo, unsigned int hi,
                             unsigned int *r);                                                          /* d17 */
unsigned int xhw_format_alive(char *buf, unsigned int max, const struct xhw_state *st,
                              const struct xhw_cpu *cpus, unsigned int ncpu);
int          xhw_check(struct xhw_state *st, const struct xhw_cpu *cpus, unsigned int ncpu,
                       unsigned int *mask, int *beat_stalled);
unsigned int xhw_format(char *buf, unsigned int max, const struct xhw_state *st, const struct xhw_cpu *cpus,
                        unsigned int ncpu, unsigned int mask, int beat_stalled, const char *why);
int          xhw_claim(volatile unsigned int *period, unsigned int seen, unsigned int now);
int          xhw_keep_span(unsigned int height, unsigned int font_h, unsigned int *lo, unsigned int *hi); /* d18 */
/* d22: the lock marks (XenonHangWatchLockMarks; docs/platform-log.md, entry "d22"). At the four 64-bit places that
 * take the TLB lock at 0x5180, the lock word holds the holder's per_proc | place << 4 | stage: stage 1 from the
 * take, 2 from just before tlbsync, 3 from just before ptesync (the release stores 0). The per_procs are
 * page-aligned, so the low 12 bits are free; a word with bits 8-11 set, a stage outside 1 to 3 or a place
 * outside 1 to 8 carries no mark (Tiger's own 1, cacheInit's 0x80 or 0x400, the owner patch's per_proc). */
#define XHW_LM_MARKED(w)    ((((w) & 0xF00u) == 0) && (((w) & 0xFu) >= 1) && (((w) & 0xFu) <= 3) && \
                             ((((w) >> 4) & 0xFu) >= 1) && ((((w) >> 4) & 0xFu) <= 8))
#define XHW_LM_PLACES       4             /* the 64-bit places 3, 4, 6, 8 (the 32-bit ones do not run here) */
#define XHW_LM_MAX_SPAN     19            /* words from the take's li to the release */
#define XHW_LM_STUB_WORDS   (3 + 12)      /* per place: the take's stub, then the sync stub (at most 12) */
#define XHW_LM_LOCK         0x5180u
struct xhw_lm_place {
    unsigned int place;        /* the lock owner's number, 1 to 8 (kXenonLockSites + 1) */
    unsigned int n;            /* words from the take's "li rD,1" to the release "stw rZ,0x5180(0)" */
    unsigned int sync;         /* the index of tlbsync: the sync stub's branch site */
    unsigned int ptesync;      /* the index of ptesync: the sync stub returns after it */
    unsigned int rd;           /* the take's register */
    unsigned int rs;           /* the marks' register: free from tlbsync to the return (the log's proof) */
    unsigned int zero;         /* 1: rs must be 0 at the return (the release stores it); the stub sets it */
    unsigned int words[XHW_LM_MAX_SPAN];   /* Tiger 10.4.11's words (mach_kernel def99c6e), li to release */
    unsigned int btake;        /* d24: the index of the first word after the take's "bne retry" (B's site) */
    unsigned int wait[6];      /* d24: Tiger's wait loop at the target of the bne after li (A's site) */
};
extern const struct xhw_lm_place xhw_lm_places[XHW_LM_PLACES];
/* Both stubs of place k, for the take's li at li_addr and the stubs at stub_addr: the take's stub (3 words),
 * then the sync stub. Returns the words written, 0 if they do not fit or a branch does not reach. */
unsigned int xhw_lm_build(unsigned int k, unsigned int li_addr, unsigned int stub_addr, unsigned int *out,
                          unsigned int max);
unsigned int xhw_lm_branch(unsigned int from, unsigned int to);    /* "b to" at from; 0 if out of reach */

/* d23: XenonHangWatchLockMarksParts, which parts of the marks are in (0 to 15; 15 = d22; 0 = the lock owner's
 * words alone, as hw22). Per place a value sets four words: the take's li, Tiger's tlbsync, and the sync stub's
 * two stores (a cleared store bit makes that stw a nop; its ori stays, so a stage-3 store still names the place). */
#define XHW_LM_P_TAKE       1u            /* the take's li -> the take stub (stage 1, no store of its own) */
#define XHW_LM_P_SYNC       2u            /* Tiger's tlbsync -> the sync stub */
#define XHW_LM_P_ST2        4u            /* the sync stub's store before tlbsync */
#define XHW_LM_P_ST3        8u            /* the sync stub's store before ptesync */
#define XHW_LM_P_ALL        15u
#define XHW_LM_VARS         4             /* words per place that a value sets */
unsigned int xhw_lm_vars(unsigned int k, unsigned int li_addr, unsigned int stub_addr, const unsigned int *stub,
                         unsigned int n, unsigned int parts, unsigned int *addr, unsigned int *word);

/* d24: two more parts bits, both off in the default 15 (docs/platform-log.md, entry "d24").
 * A (16): the waiters at low thread priority, as Linux spins: Tiger's wait loop "li rK,0x5300; stwcx. rK,0,rK;
 *   lwz rL,0(rB); test.; beq retry; b spin" is entered through "b stub" at its first word, and the stub runs
 *   "or 1,1,1; li; stwcx.; lwz; test.; bne -8; or 2,2,2; b retry": low priority (cctpl) while the lock is held,
 *   medium (cctpm) before every retry, so a thread leaves the stub only at medium. At the four places' TLB-lock
 *   waits and at the group lock's wait (0x74 after place 8's li; the routine is called by places 7 and 8).
 * B (32): Linux's barrier between the take and the tlbie: the first word after the take's "bne retry" goes to
 *   "isync; ptesync; <that word>; b <the next>". */
#define XHW_LM_P_LOW        16u
#define XHW_LM_P_PTESYNC    32u
#define XHW_LM_P_MAX        63u
#define XHW_LM_A_WORDS      8
#define XHW_LM_B_WORDS      4
#define XHW_LM_CCTPL        0x7C210B78u   /* or 1,1,1 */
#define XHW_LM_CCTPM        0x7C421378u   /* or 2,2,2 */
#define XHW_LM_GROUP_OFF    0x74u         /* the group lock's wait loop, from place 8's li (0xa2dac -> 0xa2e20) */
extern const unsigned int xhw_lm_group_wait[6];
/* The wait loop's address at place k: the target of the bne after the take's li (0 if words[1] is no bne). */
unsigned int xhw_lm_wait_addr(unsigned int k, unsigned int li_addr);
/* A's stub for the wait loop at wait_addr with Tiger's six words; returns XHW_LM_A_WORDS, 0 if not possible. */
unsigned int xhw_lm_build_a(unsigned int wait_addr, const unsigned int *wait, unsigned int stub_addr, unsigned int *out);
/* B's stub for place k; returns XHW_LM_B_WORDS, 0 if not possible. */
unsigned int xhw_lm_build_b(unsigned int k, unsigned int li_addr, unsigned int stub_addr, unsigned int *out);
/* The two words a value sets at place k besides xhw_lm_vars' four: [0] the wait loop's first word (A), [1] B's
 * site; and the group lock's one word (A). Return 2 and 1, 0 if not possible. */
unsigned int xhw_lm_vars_ab(unsigned int k, unsigned int li_addr, unsigned int a_stub, unsigned int b_stub,
                            unsigned int parts, unsigned int *addr, unsigned int *word);
unsigned int xhw_lm_vars_group(unsigned int group_addr, unsigned int a_stub, unsigned int parts, unsigned int *word);

/* d21: test (C), the lock test on the threads Tiger does not run (docs/platform-log.md, entry "d21").
 * Tiger's take of the TLB lock, instruction for instruction (xenon_hw_lt.h), run in real mode by two or three
 * of PIR 3, 4, 5 on a lock word and a counter of our own; a lost update is a double take. The block lies in
 * unused RAM after the observer's stack; the code runs from XHW_OBS_CODE, entered like the observer (the two
 * never run together). The offsets are fixed: xenon_hw_lt.c's code reads them. */
#define XHW_LT_BLOCK        0x0810E000u
#define XHW_LT_MAGIC        0x584C5431u   /* "XLT1" */
#define XHW_LT_PIRS         0x38u         /* PIR 3, 4, 5 may be test threads */
#define XHW_LT_F_NOKILL     0x1u          /* the wait without its reservation kill (that stwcx. becomes a nop) */
#define XHW_LT_F_OWNLINE    0x2u          /* the counter in a line of its own (else next to the lock word) */
#define XHW_LT_F_BROKEN     0x4u          /* the control: the take's stwcx. copied as stw r5,0(r9), a lock that fails */
#define XHW_LT_KILL_WORD    0x7CA0292Du   /* stwcx. r5,0,r5 */
#define XHW_LT_TAKE_WORD    0x7CA0492Du   /* stwcx. r5,0,r9 */
#define XHW_LT_BROKEN_WORD  0x90A90000u   /* stw r5,0(r9) */
#define XHW_LT_NOP          0x60000000u
#define XHW_LT_O_LOCK       0x08          /* header words the code reads */
#define XHW_LT_O_COUNTER    0x0C
#define XHW_LT_O_KILL       0x10
#define XHW_LT_O_BLOCKS     0x14
#define XHW_LT_O_LOOP       0x18
#define XHW_LT_O_MAILBOX    0x1C
#define XHW_LT_O_STOP       0x20
#define XHW_LT_LOCK_LINE    0x080         /* 128-byte lines: the lock word (the counter at +4 by default) */
#define XHW_LT_COUNT_LINE   0x100         /* the counter with XHW_LT_F_OWNLINE */
#define XHW_LT_KILL_LINE    0x180         /* the word the wait's stwcx. kills its reservation on */
#define XHW_LT_SLOTS        0x200         /* + PIR * 0x80: each thread's results */
#define XHW_LT_S_PIR        0x00
#define XHW_LT_S_STARTED    0x04
#define XHW_LT_S_DONE       0x08
#define XHW_LT_S_TAKES      0x0C          /* written after every 65536 takes, and at the end */
#define XHW_LT_S_WAITS      0x10          /* entries into the wait (the lock was held) */
#define XHW_LT_S_FAILS      0x14          /* stwcx. that failed after a free lock word */
#define XHW_LT_S_LEFT       0x18          /* blocks of 65536 still to do */
#define XHW_LT_S_TB0U       0x1C
#define XHW_LT_S_TB0L       0x20
#define XHW_LT_S_TB1U       0x24
#define XHW_LT_S_TB1L       0x28
#define XHW_LT_S_INSIDE     0x2C          /* takes that found the inside word nonzero (another thread inside) */

struct xhw_lt_slot {
    unsigned int pir, started, done, takes, waits, fails, left, tb0u, tb0l, tb1u, tb1l, inside;
    unsigned int pad[20];
};

struct xhw_lt {
    unsigned int magic, version, lock, counter, kill, blocks, loop, mailbox, stop;   /* 0x00 to 0x20 */
    unsigned int mask, flags, log2n, run;                                            /* for the reader */
    unsigned int pad0[19];
    unsigned int line[3][32];                       /* 0x080 the lock's, 0x100 the counter's, 0x180 kill */
    struct xhw_lt_slot slot[XHW_MAX_CPUS];          /* 0x200 */
};

const char  *xhw_lt_config(unsigned int value, unsigned int *mask, unsigned int *flags, unsigned int *log2n);
unsigned int xhw_lt_done(const struct xhw_lt *t);   /* the test threads that are done */
unsigned int xhw_lt_format(char *b, unsigned int max, const struct xhw_lt *t, const unsigned int *mailbox);
void         xhw_lt_main(void);                     /* xenon_hw_lt.c: the copied code, entered from the stub */
void         xhw_lt_take(void);                     /* the take's stwcx. inside it (the control's word) */
void         xhw_lt_kill(void);                     /* the wait's reservation kill inside it */
void         xhw_lt_end(void);

unsigned int xhw_live_top(unsigned int status_top, unsigned int font_h);                              /* d20 */
void         xhw_obs_rows(unsigned int status_top, unsigned int font_h, unsigned int *y);            /* d20 */
unsigned int xhw_live_class(unsigned int vector);                                                     /* d18 */
void         xhw_live_pc_text(char *f, unsigned int srr0, unsigned int srr1, unsigned int lr);        /* d18 */
void         xhw_live_cell(unsigned int pir, unsigned int ch);                                        /* d18 */
void         xhw_live_pc(unsigned int pir, unsigned int srr0, unsigned int srr1, unsigned int lr,
                         unsigned int tbu, unsigned int tbl);   /* d18; d28: the decrementer's time base */
unsigned int xhw_stamp_of(unsigned int tbu, unsigned int tbl);                                       /* d28 */
void         xhw_stamp_text(char *f, unsigned int stamp);                                            /* d28 */
unsigned int xhw_stamp_top(unsigned int status_top, unsigned int font_h);                            /* d28 */
void         xhw_live_copy(unsigned int pir);                                                         /* d18 */
unsigned int xhw_period(unsigned int tbu, unsigned int tbl, unsigned int shift);
int          xhw_period_ahead(unsigned int now, unsigned int seen);                                   /* d19 */
unsigned int xhw_obs_release_loop(const unsigned int *orig, unsigned int n, unsigned int base,
                                  unsigned int entry, unsigned int *out);                             /* d19 */
void         xhw_obs_stub(unsigned int *w, unsigned int block, unsigned int stack_top);              /* d19 */
void         xhw_obs_layout(struct xhw_obs *o);  /* d19: tmpl and the slots from nwords, ncpu, pir, ... */
unsigned int xhw_obs_tiled(unsigned int x, unsigned int y, unsigned int width);                      /* d19 */
void         xhw_obs_main(struct xhw_obs *o);   /* d19: never returns except through o->stop */
void         xhw_obs_end(void);                 /* d19: marks the end of xhw_obs_main's code */
void         xhw_obs_pass(struct xhw_obs *o, unsigned int tb, unsigned int spins, unsigned int frozen); /* host */
void         xhw_obs_stamp_host(struct xhw_obs *o, unsigned int stamp);   /* d28: host test only */
unsigned int xhw_obs_sub_iv(unsigned int iv, unsigned int stamp_iv, unsigned int elapsed);   /* d28: host test only */
#ifdef XHW_HOST_TEST
extern unsigned long xhw_obs_host_base;         /* d20: added to a physical address read at run time */
#endif

#endif
