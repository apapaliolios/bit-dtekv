/* physics.h - movement and collision against the tile map.
 * Shared by the player and the enemies: both contain a Body (game.h), and
 * these functions only look at the Body, so one implementation serves
 * every moving object. */
#ifndef PHYSICS_H
#define PHYSICS_H
#include "game.h"
#include "level.h"

/* 1 if the two hitboxes overlap ("axis-aligned bounding box" test).
 * Boxes that only touch along an edge do NOT count as overlapping. */
int aabb_overlap(const Body *a, const Body *b);

/* Check every tile the body's hitbox covers. If one of them has any of
 * the bits in 'flag' set, return 1 and store that tile's column/row in
 * *out_tx / *out_ty (either pointer may be 0 if not needed). Otherwise
 * return 0. Tiles are scanned row by row, left to right. */
int body_find_tile(const Body *b, const Level *lv, u8 flag,
                   int *out_tx, int *out_ty);

/* Move b by its velocity (vx, vy) and stop it at solid tiles. Afterwards
 * on_ground / hit_wall / hit_ceiling / bump_tx / bump_ty describe what it
 * ran into during this move. */
void body_move_and_collide(Body *b, const Level *lv);

#endif
