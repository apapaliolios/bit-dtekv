// Author: Angelos Papaliolios

/* enemy.h - enemy spawning, movement and drawing */
#ifndef ENEMY_H
#define ENEMY_H
#include "game.h"
#include "level.h"

/* Spawn a left-moving enemy at the bottom of the tile whose top-left
   corner is (px, py) in world pixels. */
void enemy_spawn(Enemy *e, EnemyType type, s32 px, s32 py);

/* Advance enemy movement and squash timers by one frame.
   Walking enemies more than one screen width beyond the right edge stay idle.
   camera_x is the world x-coordinate of the screen's left edge. */
void enemies_update(Enemy *list, int n, const Level *lv, int camera_x);

/* Draw walking and squashed enemies within the horizontal view.
   The global frame counter selects the walking sprite. */
void enemies_draw(const Enemy *list, int n, int camera_x, u32 frame);

#endif
