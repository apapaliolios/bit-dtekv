/* input.h - player controls, read from the slide switches and KEY1.
 *
 * Mapping (bit positions are set in input.c):
 *   SW0  = move right (while on)     SW1 = move left (while on)
 *   SW2  = run (higher top speed)    SW8 = pause
 *   SW9  = print performance counters on the UART every 5 s
 *   KEY1 = jump (hold for a higher jump) / start
 *
 * Switches are "held" controls: they stay on until flipped back, so only
 * their current level matters. The button needs two views: "held" (for
 * the variable jump height) and "pressed" (true for exactly ONE frame per
 * press, so holding KEY1 does not make the hero jump again on landing).
 */
#ifndef INPUT_H
#define INPUT_H
#include "hw.h"
 
/* One frame's worth of input. Every field is 0 or 1 except raw_switches.
 * Filled in once per frame by input_poll() and then only read, so the
 * whole game sees one consistent snapshot of the controls per frame. */
typedef struct {
    u8 left, right, run;      /* 1 while SW1 / SW0 / SW2 is on             */
    u8 jump_held;             /* 1 while KEY1 is held down                 */
    u8 jump_pressed;          /* 1 only in the FIRST frame of a key press  */
    u8 pause;                 /* 1 while SW8 is on                         */
    u8 debug;                 /* 1 while SW9 is on (performance report)    */
    u32 raw_switches;         /* all ten switch bits, unprocessed          */
} InputState;
 
void input_init(void);                /* disable button irq, clear stale presses */
void input_poll(InputState *in);      /* call exactly once per frame: the edge
                                         detection compares with the previous call */
 
#endif
