// Author: Angelos Papaliolios

/* input.h - reads the switches and KEY1 into an InputState (code in input.c) */
#ifndef INPUT_H
#define INPUT_H
#include "hw.h"

/* snapshot of the controls for one frame */
typedef struct {
    u8 left, right, run;      /* SW1 / SW0 / SW2 */
    u8 jump_held;             /* KEY1 is down */
    u8 jump_pressed;          /* KEY1 was just pressed (first frame only) */
    u8 pause;                 /* SW8 */
    u32 raw_switches;         /* all switch bits */
} InputState;

void input_init(void);                /* set up the inputs */
void input_poll(InputState *in);      /* read the inputs, call once per frame */

#endif
