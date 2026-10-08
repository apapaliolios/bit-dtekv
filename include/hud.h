/* hud.h - board outputs: the six 7-segment displays and the ten LEDs.
 * (The on-screen HUD with the score is drawn by game.c, not here.) */
#ifndef HUD_H
#define HUD_H
#include "hw.h"
 
void hex_show_number(u32 value);                 /* decimal on HEX5..HEX0, leading zeros blanked */
void hex_show_digit(int display, int digit);     /* display 0-5; digit 0-15 (hex), -1 = blank    */
void hex_show_lives_coins(int lives, int coins); /* HEX3 = lives, HEX2 blank, HEX1-0 = coins     */
void leds_set(u32 mask);                         /* bit n of mask = LEDn on (LED0..LED9)          */
void leds_show_count(int n);                     /* light the n lowest LEDs (bar graph)          */
 
#endif
