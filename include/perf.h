/* perf.h - RISC-V hardware performance counters (for the performance
 * analysis part of the project).
 *
 * The CPU has hardware counters that count events while the program runs,
 * at zero cost to the program. They are CSRs (control and status
 * registers) and are read with the csrr instruction (see perf.c).
 * DTEK-V's counters (CSR name: what it counts):
 *   mcycle        clock cycles               minstret      instructions retired
 *                                                          (= completed)
 *   mhpmcounter3  memory instructions        mhpmcounter4  I-cache misses
 *                 (loads + stores)
 *   mhpmcounter5  D-cache misses             mhpmcounter6  cycles stalled waiting
 *                                                          for the I-cache
 *   mhpmcounter7  cycles stalled waiting     mhpmcounter8  stalls due to data
 *                 for the D-cache                          hazards (pipeline)
 *   mhpmcounter9  cycles stalled in the ALU (e.g. multi-cycle mul/div)
 * The counters are 64 bits wide but only the low 32 bits are read. At
 * 30 MHz the cycle counter's low half wraps after 2^32 / 30 000 000 =
 * ~143 s. That is fine: we only ever use DIFFERENCES over short code
 * regions, and unsigned subtraction handles one wrap correctly (perf.c).
 */
#ifndef PERF_H
#define PERF_H
#include "hw.h"

/* Index of each counter in PerfSnap.v (same order as the list above).
 * Enum values count from 0, so PC_COUNT = 9 = number of counters. */
enum { PC_CYCLES, PC_INSTRET, PC_MEM, PC_IMISS, PC_DMISS,
       PC_ISTALL, PC_DSTALL, PC_HAZARD, PC_ALU, PC_COUNT };

/* A snapshot (or a running total) of all counters, one u32 each. Wrapped
 * in a struct so it can be passed by pointer and cleared in one go. */
typedef struct { u32 v[PC_COUNT]; } PerfSnap;

void perf_reset(void);                          /* set all hardware counters to 0 */
void perf_read(PerfSnap *s);                    /* copy all counters into s       */
void perf_accumulate(PerfSnap *total, const PerfSnap *start,
                     const PerfSnap *end);      /* total += end - start, per counter */
void perf_clear(PerfSnap *s);                   /* set a software total to 0      */
void perf_print(const char *label, const PerfSnap *s, u32 frames);  /* report on the UART */
void perf_add(PerfSnap *total, const PerfSnap *x);  /* total += x, per counter       */
void perf_print_csv(const char *label, const PerfSnap *s, u32 frames); /* one CSV line */

/* ---- Benchmark profiling (only in a `make BENCH=1` build) ----
 * Splits the RENDER cost into its parts, so the report can say where the
 * cycles go. In a normal build the macros are empty: zero overhead. */
enum { PROF_CLEAR, PROF_TILES, PROF_SPRITES, PROF_TEXT, PROF_COUNT };
#ifdef BENCH
extern PerfSnap g_prof[PROF_COUNT];             /* running totals per part       */
void prof_begin(void);                          /* snapshot before a part        */
void prof_end(int part);                        /* add (now - snapshot) to part  */
#define PROF_BEGIN()     prof_begin()
#define PROF_END(part)   prof_end(part)
#else
#define PROF_BEGIN()     ((void)0)
#define PROF_END(part)   ((void)0)
#endif

#endif
