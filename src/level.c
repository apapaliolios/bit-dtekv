// Author: Angelos Papaliolios & Yonatan Hadgu


/* level.c - tile map: properties, access, loading and drawing */
#include "level.h"
#include "enemy.h"
#include "vga.h"
#include "sprites_data.h"

/* TF_OPAQUE only for tiles with no transparent pixels (fast copy) */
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
    [T_BUSH]   = 0,
    [T_CLOUD]  = 0,
};

static const u8 *const s_pixels[T_COUNT] = {
    [T_GROUND] = spr_tile_ground, [T_DIRT]  = spr_tile_dirt,
    [T_STONE]  = spr_tile_stone,  [T_BONUS] = spr_tile_bonus,
    [T_USED]   = spr_tile_used,   [T_COIN]  = spr_coin,
    [T_SPIKE]  = spr_tile_spike,  [T_POLE]  = spr_tile_pole,
    [T_FLAG]   = spr_tile_flag,   [T_BUSH]  = spr_deco_bush,
    [T_CLOUD]  = spr_deco_cloud,
};

u8 tile_flags(u8 tile) { return tile < T_COUNT ? s_flags[tile] : 0; }
int tile_is_solid(u8 tile) { return (tile_flags(tile) & TF_SOLID) != 0; }
int level_width_px(const Level *lv) { return lv->width * TILE; }

/* outside the columns = solid wall, above/below = air (so pits are open) */
u8 level_get(const Level *lv, int tx, int ty) {
    if (tx < 0 || tx >= lv->width) return T_STONE;
    if (ty < 0 || ty >= LEVEL_H) return T_EMPTY;
    return lv->tiles[ty][tx];
}

void level_set(Level *lv, int tx, int ty, u8 tile) { // change a tile, like when a coin is collected or a bonus block is hit
    if (tx < 0 || tx >= lv->width || ty < 0 || ty >= LEVEL_H) return;
    lv->tiles[ty][tx] = tile;
}

u8 level_get_px(const Level *lv, int px, int py) { // reads a tile at pixel coordinates
    /* arithmetic shift floors negatives (pixel -1 -> tile -1); / 16 would give 0 */
    return level_get(lv, px >> TILE_SHIFT, py >> TILE_SHIFT);
}

void level_load(Level *lv, const char *const rows[LEVEL_H],
                Enemy *enemies, int *num_enemies) {
    int tx, ty, w = 0;

    while (rows[0][w] && w < LEVEL_MAX_W) w++;
    lv->width = w;
    lv->spawn_x = TILE;             /* fallback if there is no 'P' */
    lv->spawn_y = TILE;
    *num_enemies = 0;

    for (ty = 0; ty < LEVEL_H; ty++) {
        for (tx = 0; tx < w; tx++) {
            char c = rows[ty][tx];
            u8 t = T_EMPTY;
            switch (c) {
            /* top ground layer is grass, anything under it dirt */
            case '#': t = (ty > 0 && rows[ty - 1][tx] == '#') ? T_DIRT : T_GROUND; break;
            case 'S': t = T_STONE; break;
            case '?': t = T_BONUS; break;
            case 'o': t = T_COIN;  break;
            case '^': t = T_SPIKE; break;
            case '|': t = T_POLE;  break;
            case 'F': t = T_FLAG;  break;
            case 'b': t = T_BUSH;  break;
            case 'c': t = T_CLOUD; break;
            case 'P':
                lv->spawn_x = tx * TILE;
                lv->spawn_y = ty * TILE;
                break;
            case 'e':                   /* extras past MAX_ENEMIES are dropped */
                if (*num_enemies < MAX_ENEMIES)
                    enemy_spawn(&enemies[(*num_enemies)++], EN_BEETLE,
                                tx * TILE, ty * TILE);
                break;
            default: break;
            }
            lv->tiles[ty][tx] = t;
        }
    }
}

/* draws only the (up to 21) visible columns; empty tiles are skipped
 * since vga_clear() already painted the sky */
void level_draw(const Level *lv, int camera_x) {
    int first = camera_x >> TILE_SHIFT;
    int last  = (camera_x + SCREEN_W - 1) >> TILE_SHIFT;
    int tx, ty;

    for (ty = 0; ty < LEVEL_H; ty++) {
        for (tx = first; tx <= last; tx++) {
            u8 t;
            int sx;
            if (tx < 0 || tx >= lv->width) continue;
            t = lv->tiles[ty][tx];
            if (t == T_EMPTY || !s_pixels[t]) continue;
            sx = tx * TILE - camera_x;
            if (s_flags[t] & TF_OPAQUE)
                vga_draw_tile16(sx, ty * TILE, s_pixels[t]);
            else
                vga_draw_sprite(sx, ty * TILE, TILE, TILE, s_pixels[t], 0);
        }
    }
}
