/* enemy.h - spawning, moving and drawing the enemies (code in enemy.c) */
#ifndef ENEMY_H
#define ENEMY_H
#include "game.h"
#include "level.h"

/* create an enemy at pixel (px, py), walking left */
void enemy_spawn(Enemy *e, EnemyType type, s32 px, s32 py);

/* move all enemies one frame: gravity, walking, turning around */
void enemies_update(Enemy *list, int n, const Level *lv, int camera_x);

/* draw the enemies that are alive and on screen */
void enemies_draw(const Enemy *list, int n, int camera_x, u32 frame);

#endif
