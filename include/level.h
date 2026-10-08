/* level.h - the tile map: loading from text, reading/writing tiles,
 * tile properties and drawing. Implemented in level.c; the level data
 * itself is in levels.c. */
#ifndef LEVEL_MODULE_H
#define LEVEL_MODULE_H
#include "game.h"

/* A level is written as LEVEL_H (15) strings, one per tile row (top row
 * first), one character per 16x16 tile:
 *   .  empty        #  ground (grass on the top layer, dirt below it -
 *                      level_load decides which automatically)
 *   S  stone block  ?  bonus block    o  coin      ^  spike
 *   |  goal pole    F  goal flag      b  bush      c  cloud
 *   P  player start e  beetle enemy
 * P and e mark positions only; their cell becomes empty air.            */

/* One entry of the level list g_levels[] (defined in levels.c). */
typedef struct {
    const char *const *rows;    /* pointer to an array of LEVEL_H strings.
                                   Both levels of const: neither the
                                   pointers nor the characters change,
                                   so the data can stay in read-only memory */
    u8 sky;                     /* background colour, made with RGB8(...)   */
    const char *name;           /* display name, e.g. "GREEN HILLS"          */
} LevelDef;

extern const LevelDef g_levels[];   /* the levels, in the order they are played */
extern const int NUM_LEVELS;        /* number of entries in g_levels            */

/* Convert the strings into lv->tiles, set lv->width and the player start,
 * and create one enemy per 'e' in enemies[] (count in *num_enemies). */
void level_load(Level *lv, const char *const rows[LEVEL_H],
                Enemy *enemies, int *num_enemies);

u8   level_get(const Level *lv, int tx, int ty);     /* tile at column tx, row ty;
                                                        safe outside the map      */
void level_set(Level *lv, int tx, int ty, u8 tile);  /* change a tile (ignored
                                                        outside the map)          */
u8   level_get_px(const Level *lv, int px, int py);  /* tile containing world
                                                        pixel (px, py)            */
u8   tile_flags(u8 tile);                         /* TF_* bits of a tile type  */
int  tile_is_solid(u8 tile);                      /* 1 if TF_SOLID is set      */
int  level_width_px(const Level *lv);             /* width in pixels = tiles * 16 */

void level_draw(const Level *lv, int camera_x);   /* draw the tiles that are on screen */

#endif
