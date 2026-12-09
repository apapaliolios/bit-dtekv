/* physics.c - body vs tile map and body vs body collision */
#include "physics.h"

/* boxes that only touch do not overlap */
int aabb_overlap(const Body *a, const Body *b) {
    s32 ax = PX(a->x), ay = PX(a->y), bx = PX(b->x), by = PX(b->y);
    return ax < bx + b->w && bx < ax + a->w &&
           ay < by + b->h && by < ay + a->h;
}

int body_find_tile(const Body *b, const Level *lv, u8 flag,
                   int *out_tx, int *out_ty) {
    int left   = PX(b->x) >> TILE_SHIFT;
    int right  = (PX(b->x) + b->w - 1) >> TILE_SHIFT;
    int top    = PX(b->y) >> TILE_SHIFT;
    int bottom = (PX(b->y) + b->h - 1) >> TILE_SHIFT;
    int tx, ty;
    for (ty = top; ty <= bottom; ty++)
        for (tx = left; tx <= right; tx++)
            if (tile_flags(level_get(lv, tx, ty)) & flag) {
                if (out_tx) *out_tx = tx;
                if (out_ty) *out_ty = ty;
                return 1;
            }
    return 0;
}

/* Moves X then Y, checking only the tiles at the leading edge after each
 * step and snapping flush on a hit. Relies on speeds staying below one
 * tile per frame (MAX_FALL). */
void body_move_and_collide(Body *b, const Level *lv) {
    int left, right, top, bottom;
    int tx, ty;

    b->on_ground = 0;
    b->hit_wall = 0;
    b->hit_ceiling = 0;
    b->bump_tx = b->bump_ty = -1;

    /* X axis */
    if (b->vx != 0) {
        b->x += b->vx;

        top    = PX(b->y) >> TILE_SHIFT;
        bottom = (PX(b->y) + b->h - 1) >> TILE_SHIFT;
        tx = (b->vx > 0) ? (PX(b->x) + b->w - 1) >> TILE_SHIFT
                         : PX(b->x) >> TILE_SHIFT;

        for (ty = top; ty <= bottom; ty++) {
            if (tile_is_solid(level_get(lv, tx, ty))) {
                if (b->vx > 0)
                    b->x = FX(tx * TILE - b->w);
                else
                    b->x = FX((tx + 1) * TILE);
                b->vx = 0;
                b->hit_wall = 1;
                break;
            }
        }
    }

    /* Y axis, after X so a wall beside a falling body isn't taken for floor */
    if (b->vy != 0) {
        b->y += b->vy;

        left  = PX(b->x) >> TILE_SHIFT;
        right = (PX(b->x) + b->w - 1) >> TILE_SHIFT;
        ty = (b->vy > 0) ? (PX(b->y) + b->h - 1) >> TILE_SHIFT
                         : PX(b->y) >> TILE_SHIFT;

        for (tx = left; tx <= right; tx++) {
            if (!tile_is_solid(level_get(lv, tx, ty)))
                continue;

            if (b->vy > 0) {
                b->y = FX(ty * TILE - b->h);
                b->on_ground = 1;
            } else {
                /* head bump: prefer the tile above the head's centre */
                int mid_tx = (PX(b->x) + b->w / 2) >> TILE_SHIFT;
                b->y = FX((ty + 1) * TILE);
                b->hit_ceiling = 1;
                b->bump_tx = tile_is_solid(level_get(lv, mid_tx, ty)) ? mid_tx : tx;
                b->bump_ty = ty;
            }
            b->vy = 0;
            break;
        }
    }

    /* Standing still, one frame of gravity is less than a pixel and does
     * not reach the floor tile, so probe the row just below the feet to
     * keep on_ground from flickering. Skipped while rising. */
    if (b->vy >= 0 && !b->on_ground) {
        ty    = (PX(b->y) + b->h) >> TILE_SHIFT;
        left  = PX(b->x) >> TILE_SHIFT;
        right = (PX(b->x) + b->w - 1) >> TILE_SHIFT;
        for (tx = left; tx <= right; tx++) {
            if (tile_is_solid(level_get(lv, tx, ty))) {
                b->y = FX(ty * TILE - b->h);
                b->vy = 0;
                b->on_ground = 1;
                break;
            }
        }
    }
}
