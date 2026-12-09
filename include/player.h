// Author: Angelos Papaliolios

/* player.h - the player's setup, movement and drawing (code in player.c) */
#ifndef PLAYER_H
#define PLAYER_H
#include "game.h"
#include "input.h"
#include "level.h"

void player_init(Player *p, s32 px, s32 py);   /* place the player at (px, py) */
void player_update(Player *p, const InputState *in,
                   const Level *lv);            /* apply input and move, once per frame */
void player_draw(const Player *p, int camera_x, u32 frame);  /* draw the player */

#endif
