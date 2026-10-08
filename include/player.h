/* player.h - the hero: start position, controls + physics, drawing.
 * Deaths and scoring are decided in game.c, not here. */
#ifndef PLAYER_H
#define PLAYER_H
#include "game.h"
#include "input.h"
#include "level.h"

void player_init(Player *p, s32 px, s32 py);   /* place at pixel (px, py), standing still */
void player_update(Player *p, const InputState *in,
                   const Level *lv);            /* once per frame: input -> speed -> move */
void player_draw(const Player *p, int camera_x, u32 frame);  /* choose a sprite and draw it */

#endif
