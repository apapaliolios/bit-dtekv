/* player.c - the hero: movement controls, physics and animation. */
#include "player.h"
#include "physics.h"
#include "vga.h"
#include "sprites_data.h"
#include "util.h"

/* Reset the player to stand still at pixel (px, py), facing right. */
void player_init(Player *p, s32 px, s32 py) {
    p->body.x = FX(px);      /* pixels -> subpixels (* 16) */
    p->body.y = FX(py);
    p->body.vx = 0;
    p->body.vy = 0;
    p->body.w = 12;          /* hitbox 12 px wide, 2 px narrower than the
                                16 px art on each side: makes jumping
                                through 1-tile gaps and brushing past
                                enemies feel fair                         */
    p->body.h = 16;          /* full tile height: the hero fits exactly
                                under a 1-tile-high ceiling gap           */
    p->body.on_ground = 0;
    p->body.hit_wall = p->body.hit_ceiling = 0;
    p->body.bump_tx = p->body.bump_ty = -1;      /* -1 = nothing bumped */
    p->facing_left = 0;
    p->alive = 1;
    p->anim_frame = 0;
    p->anim_timer = 0;
    p->invuln = 0;
}

/* Walk animation speed: how many frames each of the two walk sprites is
 * shown. 6 frames each -> a full step cycle every 12 frames (5 steps per
 * second); running uses 4 (7.5 per second) so the legs visibly speed up. */
#define ANIM_WALK_FRAMES  6
#define ANIM_RUN_FRAMES   4

/* Move v one step of 'amount' towards 0, without going past 0 (if v is
 * already within 'amount' of 0, the result is exactly 0). Used for
 * friction. E.g. slow_down(5, 2) = 3, slow_down(-5, 2) = -3,
 * slow_down(1, 2) = 0. */
static s32 slow_down(s32 v, s32 amount) {
    if (v > amount)  return v - amount;
    if (v < -amount) return v + amount;
    return 0;
}

/* One frame of player movement: controls -> speed -> gravity -> move ->
 * animation. Deaths (pits, spikes, enemies) are decided in game.c. */
void player_update(Player *p, const InputState *in, const Level *lv) {
    Body *b = &p->body;
    /* Direction the player is pushing: SW0 (right) - SW1 (left):
     *   right only = 1 - 0 = +1,  left only = 0 - 1 = -1,
     *   neither or both = 0 (both switches cancel out). */
    int dir = (int)in->right - (int)in->left;
    s32 accel   = in->run ? RUN_ACCEL : WALK_ACCEL;   /* SW2 picks walk/run values */
    s32 max_spd = in->run ? MAX_RUN   : MAX_WALK;
    s32 gravity;

    /* 1. Horizontal control. Multiplying by dir (+1 or -1) turns the
     * signed speed into "speed in the direction the player is pushing",
     * so one set of comparisons works for both directions:
     *   pushing right (dir = +1): dir * vx = vx
     *   pushing left  (dir = -1): dir * vx = -vx
     * It is negative while the player is still moving the other way. */
    if (dir != 0) {
        p->facing_left = (dir < 0);
        if (dir * b->vx < max_spd) {
            /* Below the limit: speed up. If the player is still moving the
             * other way, this acceleration works against vx, so they skid
             * to a stop and turn around instead of reversing instantly. */
            b->vx += dir * accel;
            /* do not overshoot the limit (e.g. running: 30 + 3 = 33 > 32) */
            if (dir * b->vx > max_spd) b->vx = dir * max_spd;
        } else {
            /* Above the limit (SW2 run switched off at full speed): slow
             * down gradually with friction instead of snapping to walking
             * speed, which would feel like hitting a wall.
             * vx - dir * max_spd is the extra speed above the limit; only
             * that part is reduced, then added back onto the limit. */
            b->vx = dir * max_spd + slow_down(b->vx - dir * max_spd, FRICTION);
        }
    } else {
        /* no direction pressed: friction slows the player to a stop */
        b->vx = slow_down(b->vx, FRICTION);
    }

    /* 2. Jump. on_ground is still the result of LAST frame's collision,
     * which is exactly what we want: the player can only start a jump
     * while standing on something. jump_pressed (not jump_held) means
     * holding KEY1 does not make the hero bounce again on landing. */
    if (in->jump_pressed && b->on_ground) {
        b->vy = JUMP_VEL;
        b->on_ground = 0;
    }

    /* 3. Gravity. Weaker (GRAVITY_HELD = 3 instead of 6) while rising
     * (vy < 0) with KEY1 held: a tap gives a short hop, holding gives a
     * jump twice as high (game.h). As soon as the button is released or
     * the jump peaks, normal gravity applies again. Gravity is also added
     * while standing: body_move_and_collide's floor check needs vy >= 0.
     * The fall speed is capped at MAX_FALL so nothing moves a whole tile
     * in one frame (game.h). */
    gravity = (b->vy < 0 && in->jump_held) ? GRAVITY_HELD : GRAVITY;
    b->vy += gravity;
    if (b->vy > MAX_FALL) b->vy = MAX_FALL;

    /* 4. Move and collide with the map. Updates on_ground, hit_wall,
     * bump_tx/ty for this frame. */
    body_move_and_collide(b, lv);

    /* 5. Walk animation: alternate between the two walk sprites every
     * ANIM_*_FRAMES frames while moving on the ground. In the air
     * player_draw shows the jump sprite, and standing shows the stand
     * sprite, so the counter just starts over. */
    if (b->on_ground && b->vx != 0) {
        p->anim_timer++;
        if (p->anim_timer >= (in->run ? ANIM_RUN_FRAMES : ANIM_WALK_FRAMES)) {
            p->anim_timer = 0;
            p->anim_frame ^= 1;             /* XOR with 1 toggles 0 <-> 1 */
        }
    } else {
        p->anim_timer = 0;
    }

    /* 6. Count down the invulnerability time after a hit (if any). */
    if (p->invuln) p->invuln--;
}

/* Draw the sprite that matches what the player is doing. */
void player_draw(const Player *p, int camera_x, u32 frame) {
    const u8 *img;
    /* Screen x: world x - camera. The art is 16 px wide but the hitbox
     * only 12, so the art is centred on the hitbox by moving it left by
     * (16 - 12) / 2 = 2 px. */
    int sx = PX(p->body.x) - camera_x - (16 - p->body.w) / 2;
    /* Bottom of the art = bottom of the hitbox (y + h), so the feet stand
     * on the floor: top of the art = y + h - 16. */
    int sy = PX(p->body.y) + p->body.h - 16;

    /* Blink while invulnerable: frame & 4 tests bit 2 of the frame
     * counter, which is 1 for 4 frames, then 0 for 4 frames. Skipping the
     * draw while it is 1 shows the hero 4 frames, hides 4 frames:
     * 7.5 blinks per second. */
    if (p->invuln && (frame & 4)) return;

    if (!p->body.on_ground)          img = spr_hero_jump;     /* in the air */
    else if (p->body.vx == 0)        img = spr_hero_stand;    /* standing   */
    else if (p->anim_frame & 1)      img = spr_hero_walk2;    /* walking:   */
    else                             img = spr_hero_walk1;    /* 2 images   */

    /* the art faces right; facing_left mirrors it */
    vga_draw_sprite(sx, sy, 16, 16, img, p->facing_left);
}
