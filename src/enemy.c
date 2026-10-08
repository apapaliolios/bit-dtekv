/* enemy.c - enemies: spawning, movement and drawing. The only enemy
 * type, the beetle, walks back and forth, turning at walls, at ledges and
 * (game.c) when it meets another enemy. */
#include "enemy.h"
#include "physics.h"
#include "vga.h"
#include "sprites_data.h"

/* Put a new walking enemy in the tile whose top-left pixel is (px, py). */
void enemy_spawn(Enemy *e, EnemyType type, s32 px, s32 py) {
    e->type = (u8)type;
    e->state = ES_WALK;
    e->timer = 0;
    e->body.x = FX(px);                 /* pixels -> subpixels */
    e->body.y = FX(py);
    e->body.vx = -ENEMY_SPEED;          /* negative = walking left, towards
                                           the player who starts on the left */
    e->body.vy = 0;
    e->body.w = 14;                     /* 1 px narrower than the art each side */
    e->body.h = 10;                     /* the beetle is short: its drawing is
                                           10 rows tall inside the 16x16 image */
    /* Move it down by (16 - h) = 6 px so the bottom of the 10 px hitbox
     * lines up with the bottom of its 16 px tile: it starts standing on
     * the floor instead of falling 6 px. */
    e->body.y += FX(16 - e->body.h);
    e->body.on_ground = 0;
    e->body.hit_wall = e->body.hit_ceiling = 0;
    e->body.bump_tx = e->body.bump_ty = -1;
}

/* Advance every enemy by one frame, depending on its state. */
void enemies_update(Enemy *list, int n, const Level *lv, int camera_x) {
    int i;
    for (i = 0; i < n; i++) {
        Enemy *e = &list[i];
        Body *b = &e->body;

        switch (e->state) {
        case ES_INACTIVE:
            /* stomped earlier or fallen out of the level: nothing to do */
            break;

        case ES_SQUASHED:
            /* show the flat sprite for 'timer' frames (set to 30 by
             * game.c), then remove the enemy */
            if (e->timer > 0) e->timer--;
            if (e->timer == 0) e->state = ES_INACTIVE;
            break;

        case ES_WALK: {
            s32 vx_before;
            int front_x, foot_y;

            /* Stay asleep while more than one screen beyond the right
             * edge of the view, so enemies do not wander off (or into a
             * pit) before the player gets there and every level plays
             * the same way each time. camera_x + SCREEN_W is the right
             * edge of the screen; adding another SCREEN_W gives one screen
             * beyond it: camera_x + 2 * 320. Enemies the camera has
             * already passed keep moving. */
            if (PX(b->x) > camera_x + 2 * SCREEN_W) break;

            /* gravity, capped so we never move a whole tile per frame
             * (see MAX_FALL in game.h) */
            b->vy += GRAVITY;
            if (b->vy > MAX_FALL) b->vy = MAX_FALL;

            /* body_move_and_collide sets vx = 0 when it hits a wall, so
             * remember the direction first; otherwise -vx would be 0 and
             * the enemy would stop dead */
            vx_before = b->vx;
            body_move_and_collide(b, lv);

            /* walked into a wall (or the level edge): turn around */
            if (b->hit_wall) b->vx = -vx_before;

            /* "Smart" enemy: turn around at ledges instead of walking off.
             * Look at the pixel just past the front edge, one pixel row
             * below the feet; if that pixel is not inside a solid tile,
             * the floor ends here. Only while standing - in mid-air
             * there is no floor anyway and it would flip every frame. */
            if (b->on_ground) {
                /* x + w = first pixel right of the hitbox, x - 1 = first
                 * pixel left of it; y + h = first pixel below the feet */
                front_x = (b->vx > 0) ? PX(b->x) + b->w : PX(b->x) - 1;
                foot_y  = PX(b->y) + b->h;
                /* turn at a ledge (no floor in front), and also in front
                 * of spikes: spikes are not solid, so without this check
                 * enemies would walk straight through them. foot_y - 1 is
                 * the enemy's own bottom pixel row, where spikes sit. */
                if (!tile_is_solid(level_get_px(lv, front_x, foot_y)) ||
                    (tile_flags(level_get_px(lv, front_x, foot_y - 1)) & TF_HAZARD))
                    b->vx = -b->vx;
            }

            /* fell into a pit: below the bottom of the level
             * (LEVEL_H tiles * 16 px = 240 px). Removing it saves work
             * and stops it falling forever. */
            if (PX(b->y) > LEVEL_H * TILE) e->state = ES_INACTIVE;
            break;
        }

        default:
            break;
        }
    }
}

/* Draw every enemy that is alive (walking or squashed) and on screen. */
void enemies_draw(const Enemy *list, int n, int camera_x, u32 frame) {
    int i;
    for (i = 0; i < n; i++) {
        const Enemy *e = &list[i];
        const u8 *img;
        int sx, sy;
        if (e->state == ES_INACTIVE) continue;
        /* screen x = world x - camera; the 16 px art is centred on the
         * 14 px hitbox by moving it left by half the difference,
         * (16 - 14) / 2 = 1 px */
        sx = PX(e->body.x) - camera_x - (16 - e->body.w) / 2;
        /* completely off screen (a 16 px image at x <= -16 ends left of
         * pixel 0): skip it without calling the drawing code at all */
        if (sx <= -16 || sx >= SCREEN_W) continue;
        /* bottom of the art = bottom of the hitbox (feet on the floor):
         * top = y + h - 16 = y - 6 for the 10 px tall beetle */
        sy = PX(e->body.y) + e->body.h - 16;
        if (e->state == ES_SQUASHED) img = spr_beetle_flat;
        /* Walking: frame & 8 tests bit 3 of the frame counter, which flips
         * every 8 frames, so the two walk images alternate 8 frames each
         * (3.75 steps per second). All beetles step in sync. */
        else img = (frame & 8) ? spr_beetle_walk2 : spr_beetle_walk1;
        /* the art faces right, so mirror it while walking left (vx < 0) */
        vga_draw_sprite(sx, sy, 16, 16, img, e->body.vx < 0);
    }
}
