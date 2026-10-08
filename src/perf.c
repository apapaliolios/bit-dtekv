/* perf.c - read the hardware performance counters and print reports over
 * the JTAG UART.
 *
 * Typical use (see main.c):
 *     perf_read(&a);  game_update(...);  perf_read(&b);
 *     perf_accumulate(&update_total, &a, &b);
 * then after N frames print the totals. Interesting derived numbers:
 *     IPC (instructions per cycle) = instret / cycles   (max 1 on DTEK-V's
 *         single-issue pipeline; lower = more stalls)
 *     cycles per frame = cycles / N   (budget: 500 000, see timer.c) */
#include "perf.h"

extern void print(const char *);        /* from the course dtekv-lib.c */
extern void print_dec(unsigned int);

/* The counters are CSRs, which C cannot access directly: only the csrr
 * (read) and csrw (write) instructions can. These macros insert those
 * instructions with GCC inline assembly:
 *   "csrr %0, mcycle"  %0 is replaced by the register GCC picked for dst
 *   "=r"(dst)          dst is an output (=) in a general register (r)
 *   #name              the preprocessor turns the macro argument into a
 *                      string, "mcycle", which is glued to the rest of
 *                      the instruction text
 *   zero               register x0, always 0: csrw name, zero sets the
 *                      CSR to 0
 *   volatile           do not remove or move the instruction, even though
 *                      the compiler cannot see why it matters          */
#ifdef EMU
/* Web emulator build (make EMU=1): the emulator (dtekv.fritiof.dev v1.6.0)
 * crashes on the counter CSRs (numbers 0xB00 and up), so here every counter
 * reads as 0 and nothing is reset. The real board uses the code below. */
#define CSR_READ(name, dst)  ((dst) = 0)
#define CSR_ZERO(name)       ((void)0)
#else
#define CSR_READ(name, dst)  __asm__ volatile ("csrr %0, " #name : "=r"(dst))
#define CSR_ZERO(name)       __asm__ volatile ("csrw " #name ", zero")
#endif

/* Set all nine hardware counters to 0. (Only the low 32 bits are cleared;
 * we never read the high halves.) The CSR names must be spelled out one
 * by one because each csrr/csrw has the CSR number built into the
 * instruction - it cannot come from a variable or a loop. */
void perf_reset(void) {
    CSR_ZERO(mcycle);       CSR_ZERO(minstret);
    CSR_ZERO(mhpmcounter3); CSR_ZERO(mhpmcounter4); CSR_ZERO(mhpmcounter5);
    CSR_ZERO(mhpmcounter6); CSR_ZERO(mhpmcounter7); CSR_ZERO(mhpmcounter8);
    CSR_ZERO(mhpmcounter9);
}

/* Copy the current value of every counter into s, using the PC_* indexes
 * from perf.h. The counters keep running while this executes, so the
 * values are a few cycles apart; that is negligible. */
void perf_read(PerfSnap *s) {
    u32 t;
    CSR_READ(mcycle, t);       s->v[PC_CYCLES]  = t;
    CSR_READ(minstret, t);     s->v[PC_INSTRET] = t;
    CSR_READ(mhpmcounter3, t); s->v[PC_MEM]     = t;
    CSR_READ(mhpmcounter4, t); s->v[PC_IMISS]   = t;
    CSR_READ(mhpmcounter5, t); s->v[PC_DMISS]   = t;
    CSR_READ(mhpmcounter6, t); s->v[PC_ISTALL]  = t;
    CSR_READ(mhpmcounter7, t); s->v[PC_DSTALL]  = t;
    CSR_READ(mhpmcounter8, t); s->v[PC_HAZARD]  = t;
    CSR_READ(mhpmcounter9, t); s->v[PC_ALU]     = t;
}

/* Set a software total to zero (the hardware counters are not touched). */
void perf_clear(PerfSnap *s) {
    int i;
    for (i = 0; i < PC_COUNT; i++) s->v[i] = 0;
}

/* total += (end - start) for every counter. */
void perf_accumulate(PerfSnap *total, const PerfSnap *start, const PerfSnap *end) {
    int i;
    for (i = 0; i < PC_COUNT; i++)
        /* Unsigned arithmetic is wrap-safe. Unsigned math in C is done
         * modulo 2^32, so if a counter wrapped from 4 294 967 295 back to
         * a small number between the two reads, end - start still gives
         * the correct difference. Example: start = 0xFFFFFFF0, end = 0x10:
         * 0x10 - 0xFFFFFFF0 = 0x20 (mod 2^32) = 32 cycles. Correct as long
         * as less than one full wrap (~143 s) passes between the reads. */
        total->v[i] += end->v[i] - start->v[i];
}

/* One line of the report: the name (padded with spaces in the caller's
 * string so the numbers line up in a column), the value, a newline. */
static void print_line(const char *name, u32 value) {
    print(name); print_dec(value); print("\n");
}

/* Print all counters of s with a header naming the measured part (label)
 * and how many frames the totals cover. */
void perf_print(const char *label, const PerfSnap *s, u32 frames) {
    /* IPC (instructions per cycle) is a fraction between 0 and 1, so it is
     * printed multiplied by 1000 (e.g. 734 = 0.734) using only 32-bit
     * integers: there is no FPU, and a 64-bit division would need libgcc,
     * which is not linked (-nostdlib).
     *     IPC * 1000 = instret * 1000 / cycles = instret / (cycles / 1000)
     * The obvious form, instret * 1000, overflows 32 bits once instret
     * passes 4.29 million (5 s of rendering is far more than that).
     * Dividing cycles by 1000 first keeps every value in range; it loses
     * the last 3 digits of cycles, a relative error of at most
     * 1000 / cycles (under 0.01 % for the millions of cycles in a report). */
    u32 kcyc = s->v[PC_CYCLES] / 1000u;                   /* thousands of cycles */
    u32 ipc_milli = kcyc ? s->v[PC_INSTRET] / kcyc : 0;  /* kcyc = 0 (less than
                                                            1000 cycles) would be
                                                            a division by zero */

    print("==== "); print(label); print(" ("); print_dec(frames); print(" frames) ====\n");
    print_line("cycles          ", s->v[PC_CYCLES]);
    print_line("instructions    ", s->v[PC_INSTRET]);
    print_line("IPC x1000       ", ipc_milli);
    print_line("mem instr       ", s->v[PC_MEM]);
    print_line("I$ misses       ", s->v[PC_IMISS]);     /* I$ / D$ = common short- */
    print_line("D$ misses       ", s->v[PC_DMISS]);     /* hand for the instruction */
    print_line("I$ stall cycles ", s->v[PC_ISTALL]);    /* / data cache            */
    print_line("D$ stall cycles ", s->v[PC_DSTALL]);
    print_line("hazard stalls   ", s->v[PC_HAZARD]);
    print_line("ALU stalls      ", s->v[PC_ALU]);
    /* average cost of one frame; compare with the 500 000-cycle budget
     * (timer.c). "if (frames)" avoids dividing by zero. */
    if (frames) print_line("cycles/frame    ", s->v[PC_CYCLES] / frames);
}

/* total += x for every counter (used to sum update + render). */
void perf_add(PerfSnap *total, const PerfSnap *x) {
    int i;
    for (i = 0; i < PC_COUNT; i++) total->v[i] += x->v[i];
}

/* One comma-separated line, easy to paste into a spreadsheet:
 * CSV,label,frames,cycles,instret,mem,imiss,dmiss,istall,dstall,hazard,alu */
void perf_print_csv(const char *label, const PerfSnap *s, u32 frames) {
    int i;
    print("CSV,"); print(label); print(","); print_dec(frames);
    for (i = 0; i < PC_COUNT; i++) { print(","); print_dec(s->v[i]); }
    print("\n");
}

#ifdef BENCH
PerfSnap g_prof[PROF_COUNT];        /* zero at start: global (.bss)          */
static PerfSnap s_prof_start;       /* snapshot taken by the last prof_begin */

void prof_begin(void) { perf_read(&s_prof_start); }

void prof_end(int part) {
    PerfSnap now;
    perf_read(&now);
    perf_accumulate(&g_prof[part], &s_prof_start, &now);
}
#endif
