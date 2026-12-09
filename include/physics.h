// Author: Angelos Papaliolios

/* physics.h - movement and tile collision for any Body, player or enemy (code in physics.c) */
#ifndef PHYSICS_H
#define PHYSICS_H
#include "game.h"
#include "level.h"

/* 1 if the two hitboxes overlap */
int aabb_overlap(const Body *a, const Body *b);     /* detects player-enemy collision */

/* 1 if the body touches a tile with one of the given flags, and where */
int body_find_tile(const Body *b, const Level *lv, u8 flag,
                   int *out_tx, int *out_ty);

/* move the body by its velocity and stop it at solid tiles */
void body_move_and_collide(Body *b, const Level *lv);

#endif