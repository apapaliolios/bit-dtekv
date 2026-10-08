/* level.c - tile map: properties, access, loading and drawing. */
#include "level.h"
#include "enemy.h"
#include "vga.h"
#include "sprites_data.h"

/* Properties of every tile type, indexed by TileType (so s_flags[T_COIN]
 * is the coin's flags). The [T_X] = ... "designated initialiser" syntax
 * ties each value to its enum name, so the table stays correct even if
 * the enum order changes. Entries not listed would be 0 (no flags).
 * TF_OPAQUE is only given to tiles whose art covers all 256 pixels with
 * no transparent pixel; those can be drawn with the fast copy. */
static const u8 s_flags[T_COUNT] = {
    [T_EMPTY] = 0,
    [T_GROUND] = TF_SOLID | TF_OPAQUE,
    [T_DIRT]   = TF_SOLID | TF_OPAQUE,
    [T_STONE]  = TF_SOLID | TF_OPAQUE,
    [T_BONUS]  = TF_SOLID | TF_OPAQUE | TF_BUMP,
    [T_USED]   = TF_SOLID | TF_OPAQUE,
    [T_COIN]   = TF_COLLECT,
    [T_SPIKE]  = TF_HAZARD,
    [T_POLE]   = TF_GOAL,
    [T_FLAG]   = TF_GOAL,
    [T_BUSH]   = 0,                 /* decoration: no flags at all */
    [T_CLOUD]  = 0,
};

/* Which image (16x16 = 256 bytes, sprites_data.c) to draw for each tile
 * type. T_EMPTY is not listed, so its entry is a null pointer (0):
 * nothing is drawn. "const u8 *const": a constant table of pointers to
 * constant pixel data. */
static const u8 *const s_pixels[T_COUNT] = {
    [T_GROUND] = spr_tile_ground, [T_DIRT]  = spr_tile_dirt,
    [T_STONE]  = spr_tile_stone,  [T_BONUS] = spr_tile_bonus,
    [T_USED]   = spr_tile_used,   [T_COIN]  = spr_coin,
    [T_SPIKE]  = spr_tile_spike,  [T_POLE]  = spr_tile_pole,
    [T_FLAG]   = spr_tile_flag,   [T_BUSH]  = spr_deco_bush,
    [T_CLOUD]  = spr_deco_cloud,
};

/* Flags of a tile type. tile < T_COUNT guards the table: an unknown tile
 * number gets no flags (a safe default) instead of reading past the end
 * of the array. */
u8 tile_flags(u8 tile) { return tile < T_COUNT ? s_flags[tile] : 0; }
/* & TF_SOLID isolates the solid bit; != 0 turns it into 0 or 1. */
int tile_is_solid(u8 tile) { return (tile_flags(tile) & TF_SOLID) != 0; }
/* Level width in pixels: columns * 16. */
int level_width_px(const Level *lv) { return lv->width * TILE; }

/* Tile at column tx, row ty. Safe for any coordinates:
 *   - left of / right of the map: T_STONE, a solid wall, so the player
 *     and enemies cannot leave the level sideways;
 *   - above / below the map: T_EMPTY, so jumping above the top is
 *     harmless and falling below the bottom is a pit (game.c then kills
 *     the player). */
u8 level_get(const Level *lv, int tx, int ty) {
    if (tx < 0 || tx >= lv->width) return T_STONE;
    if (ty < 0 || ty >= LEVEL_H) return T_EMPTY;
    return lv->tiles[ty][tx];
}

/* Change one tile (e.g. coin -> empty, bonus -> used). Writes outside the
 * map are ignored, so they can never corrupt memory next to the array. */
void level_set(Level *lv, int tx, int ty, u8 tile) {
    if (tx < 0 || tx >= lv->width || ty < 0 || ty >= LEVEL_H) return;
    lv->tiles[ty][tx] = tile;
}

/* Tile containing world pixel (px, py): px >> 4 = px / 16 = tile index. */
u8 level_get_px(const Level *lv, int px, int py) {
    /* >> on a negative number (an arithmetic shift with GCC) rounds
       towards minus infinity, which is what "which tile contains this
       pixel" needs: pixel -1 is in tile -1. Division (/ 16) would round
       towards 0 and wrongly give tile 0. */
    return level_get(lv, px >> TILE_SHIFT, py >> TILE_SHIFT);
}

/* Turn the level strings into tiles, a player start and enemies. */
void level_load(Level *lv, const char *const rows[LEVEL_H],
                Enemy *enemies, int *num_enemies) {
    int tx, ty, w = 0;

    /* width = length of the first row (all rows must be the same length,
     * see levels.c). Stops at LEVEL_MAX_W so a too-long string cannot
     * overflow the tiles array; extra characters are ignored. */
    while (rows[0][w] && w < LEVEL_MAX_W) w++;
    lv->width = w;
    lv->spawn_x = TILE;             /* fallback start (tile 1, 1) if there is no 'P' */
    lv->spawn_y = TILE;
    *num_enemies = 0;

    for (ty = 0; ty < LEVEL_H; ty++) {
        for (tx = 0; tx < w; tx++) {
            char c = rows[ty][tx];
            u8 t = T_EMPTY;         /* unknown characters, 'P' and 'e' become air */
            switch (c) {
            /* Ground: the top layer gets the grass picture, the cells
             * below it dirt. A '#' with another '#' directly above it
             * (same column, previous row) is dirt; ty > 0 avoids reading
             * row -1. So the level author only types '#'. */
            case '#': t = (ty > 0 && rows[ty - 1][tx] == '#') ? T_DIRT : T_GROUND; break;
            case 'S': t = T_STONE; break;
            case '?': t = T_BONUS; break;
            case 'o': t = T_COIN;  break;
            case '^': t = T_SPIKE; break;
            case '|': t = T_POLE;  break;
            case 'F': t = T_FLAG;  break;
            case 'b': t = T_BUSH;  break;
            case 'c': t = T_CLOUD; break;
            case 'P':                   /* player start: tile -> pixels (* 16) */
                lv->spawn_x = tx * TILE;
                lv->spawn_y = ty * TILE;
                break;
            case 'e':                   /* enemy: take the next free slot.
                                           (*num_enemies)++ uses the current
                                           count as the index, then adds 1.
                                           Enemies past MAX_ENEMIES are dropped
                                           so the array cannot overflow */
                if (*num_enemies < MAX_ENEMIES)
                    enemy_spawn(&enemies[(*num_enemies)++], EN_BEETLE,
                                tx * TILE, ty * TILE);
                break;
            default: break;             /* '.' and anything unknown: empty */
            }
            lv->tiles[ty][tx] = t;
        }
    }
}

/* Draw the tiles that are visible with the camera at camera_x. With
 * smooth scrolling the screen can show parts of up to 21 columns:
 * 320 / 16 = 20 whole columns when camera_x is a multiple of 16,
 * otherwise a partial column at each edge, 21 in all. Drawing only those
 * (instead of the whole level, up to 128 columns) keeps the cost
 * constant whatever the level size.
 * Empty tiles are skipped: the sky colour is already in the buffer from
 * vga_clear(), and most of a level is sky, so this saves a lot of work. */
void level_draw(const Level *lv, int camera_x) {
    int first = camera_x >> TILE_SHIFT;                   /* column at the left edge  */
    int last  = (camera_x + SCREEN_W - 1) >> TILE_SHIFT;  /* column of the rightmost
                                                             visible pixel (x 319)   */
    int tx, ty;

    for (ty = 0; ty < LEVEL_H; ty++) {
        for (tx = first; tx <= last; tx++) {
            u8 t;
            int sx;
            if (tx < 0 || tx >= lv->width) continue;   /* outside the map */
            t = lv->tiles[ty][tx];
            if (t == T_EMPTY || !s_pixels[t]) continue; /* nothing to draw */
            sx = tx * TILE - camera_x;      /* world x of the tile -> screen x */
            /* Opaque tiles: fast copy, no transparency test. Others
             * (coin, spike, pole, flag, bush, cloud) have see-through
             * pixels and need the keyed sprite drawer. Tile row ty is at
             * screen y = ty * 16 (levels are one screen tall). */
            if (s_flags[t] & TF_OPAQUE)
                vga_draw_tile16(sx, ty * TILE, s_pixels[t]);
            else
                vga_draw_sprite(sx, ty * TILE, TILE, TILE, s_pixels[t], 0);
        }
    }
}
