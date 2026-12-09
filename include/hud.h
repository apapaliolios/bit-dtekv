// Author: Angelos Papaliolios

/* hud.h - the board's 7-segment displays and LEDs (code in hud.c) */
#ifndef HUD_H
#define HUD_H
#include "hw.h"

void hex_show_number(u32 value);                 /* show a decimal number on HEX5..HEX0 */
void hex_show_digit(int display, int digit);     /* one digit on one display, -1 = blank */
void hex_show_lives_coins(int lives, int coins); /* lives on HEX3, coins on HEX1-0 */
void leds_set(u32 mask);                         /* turn LEDs on/off with a bit mask */
void leds_show_count(int n);                     /* light the lowest n LEDs */

#endif
