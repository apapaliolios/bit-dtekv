// Author: Yonatan Hadgu

/* hud.c - 7-segment display and LED helpers (the Lab 3 code, as a module).
 *
 * Each 7-segment display has seven bars, named a-g:
 *          a
 *        f   b          bit:  6 5 4 3 2 1 0
 *          g                  g f e d c b a
 *        e   c
 *          d
 * The register's bit n drives one bar. The hardware is ACTIVE LOW: a 0 bit
 * turns the bar ON, so every pattern is inverted (~) before writing. */
#include "hud.h"
 
/* Bars to light for each hex digit 0-F, written as "1 = on" because that
 * is easier to read; hex_show_digit inverts it. Examples:
 *   1 = bars b, c       = 000 0110 = 0x06
 *   8 = all seven bars  = 111 1111 = 0x7F
 *   0 = all but g       = 011 1111 = 0x3F                               */
static const u8 seg_on[16] = {
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07,     /* 0 1 2 3 4 5 6 7 */
    0x7F, 0x6F, 0x77, 0x7C, 0x39, 0x5E, 0x79, 0x71      /* 8 9 A b C d E F */
};
 
/* Show one digit (0-15) on display 0-5; any other digit value (e.g. -1)
 * blanks the display. */
void hex_show_digit(int display, int digit) {
    if (display < 0 || display >= HEX_COUNT){
        return; 
    }      /* no such display */
    /* ~ flips all bits (1 = on becomes 0 = on, as the hardware wants);
     * & 0xFF keeps the low 8 bits, since ~ also set bits 31..8.
     * 0xFF = all bits 1 = every bar off = blank (bit 7 is the unused
     * decimal point, also off). */
     if (digit < 0 || digit > 15){
        HEX(display) = 0xFFu;
     }
     else{
        HEX(display) = (u32)(~seg_on[digit] & 0xFFU);
     }
}
 
/* Show value in decimal across HEX5..HEX0, HEX0 = ones digit. The digits
 * come out lowest first: value % 10 is the last decimal digit, and
 * value / 10 removes it (e.g. 472 -> digit 2, then 47 -> 7, then 4).
 * Six displays show up to 999 999; higher digits are dropped. */
void hex_show_number(u32 value) {
    int d;
    for (d = 0; d < HEX_COUNT; d++) {
        /* once value reaches 0 the remaining digits would be leading
         * zeros: blank them. d > 0 makes sure 0 itself still shows "0". */
        if (d > 0 && value == 0) hex_show_digit(d, -1);
        else hex_show_digit(d, (int)(value % 10));
        value /= 10;
    }
}
 
/* Lives and coins on the 7-segment displays, read left to right:
 *     HEX5 HEX4 | HEX3  | HEX2  | HEX1 HEX0
 *     blank     | lives | blank | coins (2 digits, e.g. 07)
 * The inputs are clamped first so they always fit: lives 0..9 (one
 * digit), coins 0..99 (two digits). */
void hex_show_lives_coins(int lives, int coins) {
    if (lives < 0) lives = 0;
    if (lives > 9) lives = 9;
    if (coins < 0) coins = 0;
    if (coins > 99) coins = 99;
    hex_show_digit(5, -1);
    hex_show_digit(4, -1);
    hex_show_digit(3, lives);
    hex_show_digit(2, -1);              /* blank gap between the two numbers */
    hex_show_digit(1, coins / 10);      /* tens: 47 / 10 = 4 */
    hex_show_digit(0, coins % 10);      /* ones: 47 % 10 = 7 */
}
 
/* Bit n of mask turns LEDn on. 0x3FF = 11 1111 1111 = ten 1-bits: only
 * LED0..LED9 exist, so higher bits are masked off. */
void leds_set(u32 mask) { LEDS = mask & 0x3FFu; }
 
/* Light the n lowest LEDs, like a bar graph. 1 << n is a single 1 at bit
 * n; subtracting 1 turns it into n ones below it:
 *     n = 3: 1 << 3 = 0b1000, minus 1 = 0b0111 -> LED0, LED1, LED2 on.
 *     n = 0: 1 - 1 = 0 -> all off.
 * n is clamped to 0..10 first because only 10 LEDs exist (and shifting by
 * a negative amount is undefined in C). */
void leds_show_count(int n) {
    if (n < 0) n = 0;
    if (n > 10) n = 10;
    leds_set((1u << n) - 1u);
}
