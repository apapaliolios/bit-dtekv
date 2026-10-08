/* enemy.h - enemy creation, movement and drawing (implemented in enemy.c).
 * Enemies live in the Game.enemies[] array; level_load() creates them
 * from the 'e' characters of the level strings. Rules that involve the
 * player (stomping, getting hurt) are in game.c, not here. */
#ifndef ENEMY_H
#define ENEMY_H
#include "game.h"
#include "level.h"

/* Set up enemy e of the given type in tile-aligned pixel position
 * (px, py) = the top-left corner of the tile it was placed in. It starts
 * in state ES_WALK, moving left (towards the player's start). */
void enemy_spawn(Enemy *e, EnemyType type, s32 px, s32 py);

/* One frame for all n enemies in list[]: gravity, walking, turning at
 * walls and ledges, squash timers. camera_x (world x of the screen's left
 * edge) is used to keep enemies far to the right asleep until needed. */
void enemies_update(Enemy *list, int n, const Level *lv, int camera_x);

/* Draw every enemy that is not ES_INACTIVE and is on screen. 'frame' is
 * the global frame counter; it selects the walk animation image. */
void enemies_draw(const Enemy *list, int n, int camera_x, u32 frame);

#endif
