/* physics.c - collision between moving bodies and the tile map, and
 * between two bodies. */
#include "physics.h"

/* Two axis-aligned boxes overlap exactly when they overlap on BOTH axes
 * (x and y). On one axis, box a covers pixels [ax, ax + aw) - from ax up
 * to but NOT including ax + aw - and b covers [bx, bx + bw). These ranges
 * overlap when each one starts before the other one ends:
 *     ax < bx + bw   AND   bx < ax + aw
 * Strict < means boxes that only touch (one ends where the other starts)
 * do not count. Positions are converted to whole pixels first (PX), since
 * w and h are in pixels. && stops at the first false test, so separated
 * boxes usually cost only one or two comparisons. */
int aabb_overlap(const Body *a, const Body *b) {
    s32 ax = PX(a->x), ay = PX(a->y), bx = PX(b->x), by = PX(b->y);
    return ax < bx + b->w && bx < ax + a->w &&
           ay < by + b->h && by < ay + a->h;
}

/* See physics.h. Used for coins, the goal and spikes (game.c). */
int body_find_tile(const Body *b, const Level *lv, u8 flag,
                   int *out_tx, int *out_ty) {
    /* First and last tile column/row under the hitbox. ">> TILE_SHIFT"
     * converts a pixel to its tile (/ 16). The -1: the box's last pixel
     * is x + w - 1; x + w is already the first pixel OUTSIDE it. Without
     * the -1, a 16 px box standing exactly on a tile boundary would also
     * "touch" the next tile. */
    int left   = PX(b->x) >> TILE_SHIFT;
    int right  = (PX(b->x) + b->w - 1) >> TILE_SHIFT;
    int top    = PX(b->y) >> TILE_SHIFT;
    int bottom = (PX(b->y) + b->h - 1) >> TILE_SHIFT;
    int tx, ty;
    for (ty = top; ty <= bottom; ty++)
        for (tx = left; tx <= right; tx++)
            /* & flag is non-zero if the tile has any of the asked-for bits */
            if (tile_flags(level_get(lv, tx, ty)) & flag) {
                if (out_tx) *out_tx = tx;           /* the caller may pass 0 */
                if (out_ty) *out_ty = ty;           /* if it does not care   */
                return 1;
            }
    return 0;
}

/* Move the body by its velocity and resolve collisions with solid tiles.
 *
 * Method: move one axis at a time - first X, then Y - and fix each axis
 * before moving the other. After a move along one axis, the only tiles
 * the box can have entered are those along its LEADING edge (the right
 * edge when moving right, the bottom edge when falling, ...), so only
 * that one column or row of tiles is checked. This is only correct
 * because speeds are always less than one tile (16 px) per frame (see
 * MAX_FALL in game.h); a faster body could jump over a whole tile.
 *
 * When a solid tile is found, the body is placed flush against it
 * ("snapped") and its speed on that axis is set to 0. */
void body_move_and_collide(Body *b, const Level *lv) {
    int left, right, top, bottom;   /* hitbox edges in tile coordinates */
    int tx, ty;

    /* 0. clear last frame's results; they describe THIS move only */
    b->on_ground = 0;
    b->hit_wall = 0;
    b->hit_ceiling = 0;
    b->bump_tx = b->bump_ty = -1;   /* -1 = "no tile bumped" */

    /* 1. X axis */
    if (b->vx != 0) {
        b->x += b->vx;

        /* tile rows the hitbox covers; -1 because the bottom edge pixel
         * is y + h - 1 (y + h is the first pixel BELOW the body) */
        top    = PX(b->y) >> TILE_SHIFT;
        bottom = (PX(b->y) + b->h - 1) >> TILE_SHIFT;

        /* the only column we can have moved into is at the leading edge:
         * the rightmost pixel column when moving right, the leftmost when
         * moving left */
        tx = (b->vx > 0) ? (PX(b->x) + b->w - 1) >> TILE_SHIFT
                         : PX(b->x) >> TILE_SHIFT;

        for (ty = top; ty <= bottom; ty++) {
            if (tile_is_solid(level_get(lv, tx, ty))) {
                if (b->vx > 0)
                    /* moving right: put the body's right edge against the
                     * tile's left edge. The tile starts at x = tx * 16, so
                     * the body starts at tx * 16 - w. FX: pixels -> subpixels */
                    b->x = FX(tx * TILE - b->w);
                else
                    /* moving left: put the body's left edge against the
                     * tile's right edge, which is where the NEXT tile
                     * (tx + 1) starts */
                    b->x = FX((tx + 1) * TILE);
                b->vx = 0;
                b->hit_wall = 1;
                break;                  /* one hit is enough: the snap
                                           position is the same for all
                                           tiles in this column */
            }
        }
    }

    /* 2. Y axis - done after X, using the already corrected x. Doing X
     * first means a body falling next to a wall is pushed out of the wall
     * sideways before its feet are checked, so the wall's tiles are not
     * mistaken for a floor. */
    if (b->vy != 0) {
        b->y += b->vy;

        left  = PX(b->x) >> TILE_SHIFT;
        right = (PX(b->x) + b->w - 1) >> TILE_SHIFT;

        /* leading edge: the row of the lowest pixel when falling
         * (vy > 0, y grows downwards), the top row when rising */
        ty = (b->vy > 0) ? (PX(b->y) + b->h - 1) >> TILE_SHIFT
                         : PX(b->y) >> TILE_SHIFT;

        for (tx = left; tx <= right; tx++) {
            if (!tile_is_solid(level_get(lv, tx, ty)))
                continue;

            if (b->vy > 0) {
                /* falling: land on top of the tile. The tile's top is at
                 * y = ty * 16, so the body's top goes h pixels above it. */
                b->y = FX(ty * TILE - b->h);
                b->on_ground = 1;
            } else {
                /* rising: stop just below the tile and remember which tile
                 * was hit, so game.c can react (bonus block -> coin). The
                 * head can touch two tiles at once; then prefer the one
                 * above the CENTRE of the head - the one the player was
                 * clearly aiming at - if it is solid, otherwise the first
                 * solid tile found (tx). */
                int mid_tx = (PX(b->x) + b->w / 2) >> TILE_SHIFT;  /* column under the head's centre */
                b->y = FX((ty + 1) * TILE);     /* top edge on the tile's bottom
                                                   edge = start of row ty + 1 */
                b->hit_ceiling = 1;
                b->bump_tx = tile_is_solid(level_get(lv, mid_tx, ty)) ? mid_tx : tx;
                b->bump_ty = ty;
            }
            b->vy = 0;                  /* landing or head bump: vertical
                                           movement stops */
            break;
        }
    }

    /* 3. Resting on a floor. Step 2 only notices a floor once the feet
     * actually cross into it. While standing, the previous frame snapped
     * the feet exactly onto the floor and set vy = 0; this frame gravity
     * adds 6 subpixels (less than one pixel), so the feet usually do NOT
     * cross into the floor tile and step 2 reports no ground - the player
     * would flicker between "standing" and "falling". So check the pixel
     * row directly below the feet. Skipped while moving up (vy < 0),
     * otherwise a jump would be cancelled on its first frame. */
    if (b->vy >= 0 && !b->on_ground) {
        ty    = (PX(b->y) + b->h) >> TILE_SHIFT;   /* row of the first pixel below the feet */
        left  = PX(b->x) >> TILE_SHIFT;
        right = (PX(b->x) + b->w - 1) >> TILE_SHIFT;
        for (tx = left; tx <= right; tx++) {
            if (tile_is_solid(level_get(lv, tx, ty))) {
                /* the feet are on the tile edge (within one pixel):
                 * snapping only drops the leftover subpixels, and vy = 0
                 * stops gravity from building up speed while standing */
                b->y = FX(ty * TILE - b->h);
                b->vy = 0;
                b->on_ground = 1;
                break;
            }
        }
    }
}
