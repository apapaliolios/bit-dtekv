/* hud.c - 7-segment displays and LEDs
 *
 * Segment bits: 6..0 = g f e d c b a. The hardware is active low. */
#include "hud.h"

/* segments for hex digits 0-F, 1 = on (inverted before writing) */
static const u8 seg_on[16] = {
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07,     /* 0 1 2 3 4 5 6 7 */
    0x7F, 0x6F, 0x77, 0x7C, 0x39, 0x5E, 0x79, 0x71      /* 8 9 A b C d E F */
};

/* digit outside 0-15 blanks the display */
void hex_show_digit(int display, int digit) {
    if (display < 0 || display >= HEX_COUNT) return;
    HEX(display) = (digit < 0 || digit > 15) ? 0xFFu : (u32)(~seg_on[digit] & 0xFFu);
}

/* decimal on HEX5..HEX0 with leading zeros blanked */
void hex_show_number(u32 value) {
    int d;
    for (d = 0; d < HEX_COUNT; d++) {
        if (d > 0 && value == 0) hex_show_digit(d, -1);
        else hex_show_digit(d, (int)(value % 10));
        value /= 10;
    }
}

/* HEX3 = lives (0-9), HEX1..0 = coins (00-99), the rest blank */
void hex_show_lives_coins(int lives, int coins) {
    if (lives < 0) lives = 0;
    if (lives > 9) lives = 9;
    if (coins < 0) coins = 0;
    if (coins > 99) coins = 99;
    hex_show_digit(5, -1);
    hex_show_digit(4, -1);
    hex_show_digit(3, lives);
    hex_show_digit(2, -1);
    hex_show_digit(1, coins / 10);
    hex_show_digit(0, coins % 10);
}

void leds_set(u32 mask) { LEDS = mask & 0x3FFu; }      /* 10 LEDs */

/* light LED0..LED(n-1) */
void leds_show_count(int n) {
    if (n < 0) n = 0;
    if (n > 10) n = 10;
    leds_set((1u << n) - 1u);
}
