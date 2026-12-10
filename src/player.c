// Author: Angelos Papaliolios & Yonatan Hadgu

/* player.c - player controls, physics and animation */
#include "player.h"
#include "physics.h"
#include "vga.h"
#include "sprites_data.h"
#include "util.h"

void player_init(Player *p, s32 px, s32 py) {
    p->body.x = FX(px);
    p->body.y = FX(py);
    p->body.vx = 0;
    p->body.vy = 0;
    p->body.w = 12;          /* 2 px narrower than the art on each side */
    p->body.h = 16;
    p->body.on_ground = 0;
    p->body.hit_wall = p->body.hit_ceiling = 0;
    p->body.bump_tx = p->body.bump_ty = -1;
    p->facing_left = 0;
    p->alive = 1;
    p->anim_frame = 0;
    p->anim_timer = 0;
    p->invuln = 0;
}

/* frames per walk sprite */
#define ANIM_WALK_FRAMES  6
#define ANIM_RUN_FRAMES   4

/* move v towards 0 by a certain amount */
static s32 slow_down(s32 v, s32 amount) {
    if (v > amount)  return v - amount;
    if (v < -amount) return v + amount;
    return 0;
}

void player_update(Player *p, const InputState *in, const Level *lv) {
    Body *b = &p->body;
    int dir = (int)in->right - (int)in->left;           /* -1, 0 or +1 */
    s32 accel   = in->run ? RUN_ACCEL : WALK_ACCEL;
    s32 max_spd = in->run ? MAX_RUN   : MAX_WALK;
    s32 gravity;

    /* dir * vx = speed in the pushed direction, so one check covers both */
    if (dir != 0) {
        p->facing_left = (dir < 0);
        if (dir * b->vx < max_spd) {
            /* when reversing, this skids to a stop before turning */
            b->vx += dir * accel;
            if (dir * b->vx > max_spd) b->vx = dir * max_spd;
        } else {
            /* over the limit (run released): bleed off the excess with friction */
            b->vx = dir * max_spd + slow_down(b->vx - dir * max_spd, FRICTION);
        }
    } else {
        b->vx = slow_down(b->vx, FRICTION);
    }

    /* on_ground is from last frame's collision */
    if (in->jump_pressed && b->on_ground) {
        b->vy = JUMP_VEL;
        b->on_ground = 0;
    }

    /* lighter gravity while rising with jump held = variable jump height.
     * Applied while standing too: the floor check needs vy >= 0. */
    gravity = (b->vy < 0 && in->jump_held) ? GRAVITY_HELD : GRAVITY;
    b->vy += gravity;
    if (b->vy > MAX_FALL) b->vy = MAX_FALL;

    body_move_and_collide(b, lv);

    if (b->on_ground && b->vx != 0) {
        p->anim_timer++;
        if (p->anim_timer >= (in->run ? ANIM_RUN_FRAMES : ANIM_WALK_FRAMES)) {
            p->anim_timer = 0;
            p->anim_frame ^= 1;
        }
    } else {
        p->anim_timer = 0;
    }

    if (p->invuln) p->invuln--;
}

void player_draw(const Player *p, int camera_x, u32 frame) {
    const u8 *img;
    /* centre the 16 px art on the hitbox, feet on the hitbox bottom */
    int sx = PX(p->body.x) - camera_x - (16 - p->body.w) / 2;
    int sy = PX(p->body.y) + p->body.h - 16;

    if (p->invuln && (frame & 4)) return;       /* blink */

    if (!p->body.on_ground)          img = spr_hero_jump;
    else if (p->body.vx == 0)        img = spr_hero_stand;
    else if (p->anim_frame & 1)      img = spr_hero_walk2;
    else                             img = spr_hero_walk1;

    vga_draw_sprite(sx, sy, 16, 16, img, p->facing_left);   /* art faces right */
}
