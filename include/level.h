// Author: Angelos Papaliolios

/* level.h - the tile map: loading, reading/writing tiles and drawing (code in level.c, data in levels.c) */
#ifndef LEVEL_MODULE_H
#define LEVEL_MODULE_H
#include "game.h"

/* one level in the list: its rows of text, sky colour and name */
typedef struct {
    const char *const *rows;    /* LEVEL_H strings, one char per tile */
    u8 sky;                     /* background colour */
    const char *name;           /* level name */
} LevelDef;

extern const LevelDef g_levels[];   /* all levels in play order (levels.c) */
extern const int NUM_LEVELS;        /* how many levels there are */

/* turn the text rows into tiles and spawn the enemies */
void level_load(Level *lv, const char *const rows[LEVEL_H],
                Enemy *enemies, int *num_enemies);

u8   level_get(const Level *lv, int tx, int ty);     /* tile at (tx, ty) */
void level_set(Level *lv, int tx, int ty, u8 tile);  /* change the tile at (tx, ty) */
u8   level_get_px(const Level *lv, int px, int py);  /* tile under pixel (px, py) */
u8   tile_flags(u8 tile);                            /* TF_* flags of a tile type */
int  tile_is_solid(u8 tile);                         /* 1 if the tile blocks movement */
int  level_width_px(const Level *lv);                /* level width in pixels */

void level_draw(const Level *lv, int camera_x);      /* draw the visible tiles */

#endif
