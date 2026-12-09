/* enemy.c - beetles: walk, turn at walls, ledges and spikes */
#include "enemy.h"
#include "physics.h"
#include "vga.h"
#include "sprites_data.h"

void enemy_spawn(Enemy *e, EnemyType type, s32 px, s32 py) {
    e->type = (u8)type;
    e->state = ES_WALK;
    e->timer = 0;
    e->body.x = FX(px);
    e->body.y = FX(py);
    e->body.vx = -ENEMY_SPEED;          /* towards the player */
    e->body.vy = 0;
    e->body.w = 14;
    e->body.h = 10;
    e->body.y += FX(16 - e->body.h);    /* start on the floor, not 6 px above */
    e->body.on_ground = 0;
    e->body.hit_wall = e->body.hit_ceiling = 0;
    e->body.bump_tx = e->body.bump_ty = -1;
}

void enemies_update(Enemy *list, int n, const Level *lv, int camera_x) {
    int i;
    for (i = 0; i < n; i++) {
        Enemy *e = &list[i];
        Body *b = &e->body;

        switch (e->state) {
        case ES_INACTIVE:
            break;

        case ES_SQUASHED:
            if (e->timer > 0) e->timer--;
            if (e->timer == 0) e->state = ES_INACTIVE;
            break;

        case ES_WALK: {
            s32 vx_before;
            int front_x, foot_y;

            /* sleep until within a screen of the view, so levels play the same */
            if (PX(b->x) > camera_x + 2 * SCREEN_W) break;

            b->vy += GRAVITY;
            if (b->vy > MAX_FALL) b->vy = MAX_FALL;

            vx_before = b->vx;          /* collision zeroes vx on a wall hit */
            body_move_and_collide(b, lv);

            if (b->hit_wall) b->vx = -vx_before;

            /* turn at a ledge or in front of spikes (spikes aren't solid) */
            if (b->on_ground) {
                front_x = (b->vx > 0) ? PX(b->x) + b->w : PX(b->x) - 1;
                foot_y  = PX(b->y) + b->h;
                if (!tile_is_solid(level_get_px(lv, front_x, foot_y)) ||
                    (tile_flags(level_get_px(lv, front_x, foot_y - 1)) & TF_HAZARD))
                    b->vx = -b->vx;
            }

            if (PX(b->y) > LEVEL_H * TILE) e->state = ES_INACTIVE;     /* fell in a pit */
            break;
        }

        default:
            break;
        }
    }
}

void enemies_draw(const Enemy *list, int n, int camera_x, u32 frame) {
    int i;
    for (i = 0; i < n; i++) {
        const Enemy *e = &list[i];
        const u8 *img;
        int sx, sy;
        if (e->state == ES_INACTIVE) continue;
        sx = PX(e->body.x) - camera_x - (16 - e->body.w) / 2;
        if (sx <= -16 || sx >= SCREEN_W) continue;
        sy = PX(e->body.y) + e->body.h - 16;
        if (e->state == ES_SQUASHED) img = spr_beetle_flat;
        else img = (frame & 8) ? spr_beetle_walk2 : spr_beetle_walk1;
        vga_draw_sprite(sx, sy, 16, 16, img, e->body.vx < 0);
    }
}
