// Author: Angelos Papaliolios & Yonatan Hadgu

/* game.c - state machine, game rules and screen layout
 *
 *   TITLE --KEY1--> PLAYING --death--> DYING --1.5 s--> PLAYING (same level)
 *                      |                                or GAME_OVER --3 s--> new game
 *                      +--goal--> LEVEL_CLEAR --3 s--> next level, or TITLE after the last
 */
#include "game.h"
#include "level.h"
#include "player.h"
#include "enemy.h"
#include "physics.h"
#include "vga.h"
#include "hud.h"
#include "util.h"
#include "timer.h"

/* state_timer is incremented before the state runs, so the first frame sees 1 */
static void set_state(Game *g, GameState s) {
    g->state = s;
    g->state_timer = 0;
}

void game_init(Game *g) {
    g->score = 0;
    g->coins = 0;
    g->lives = START_LIVES;
    g->frame = 0;
    g->level_index = 0;
    g->paused = 0;
    g->high_score = 0;                  /* kept across games until reset */
    game_start_level(g);                /* drawn behind the title box */
    set_state(g, GS_TITLE);
}

/* also used after losing a life; score, coins and lives are kept */
void game_start_level(Game *g) {
    const LevelDef *def = &g_levels[g->level_index];
    level_load(&g->level, def->rows, g->enemies, &g->num_enemies);
    g->sky = def->sky;
    player_init(&g->player, g->level.spawn_x, g->level.spawn_y);
    g->camera_x = 0;
    g->time_left = LEVEL_TIME;
    g->clock_tick = g_ticks;
}

/* The camera stays still while the player is inside the dead zone
 * [CAM_ZONE_LEFT, CAM_ZONE_RIGHT] on screen and scrolls when they push
 * past either side. Placed left of centre to show more of what's ahead. */
#define CAM_ZONE_LEFT   (SCREEN_W / 3)
#define CAM_ZONE_RIGHT  (SCREEN_W / 2)

static void update_camera(Game *g) {
    s32 player_x = PX(g->player.body.x);
    s32 screen_x = player_x - g->camera_x;
    s32 max_x = level_width_px(&g->level) - SCREEN_W;

    if (screen_x > CAM_ZONE_RIGHT)
        g->camera_x = player_x - CAM_ZONE_RIGHT;
    else if (screen_x < CAM_ZONE_LEFT)
        g->camera_x = player_x - CAM_ZONE_LEFT;

    /* max_x first: a level narrower than the screen then ends up at 0 */
    if (g->camera_x > max_x) g->camera_x = max_x;
    if (g->camera_x < 0)     g->camera_x = 0;
}

#define SCORE_TIME   10     /* goal bonus per second left */
#define MAX_LIVES     9     /* one 7-segment digit */

/* 100 coins = extra life */
static void add_coin(Game *g) {
    g->coins++;
    if (g->coins >= 100) {
        g->coins = 0;
        if (g->lives < MAX_LIVES) g->lives++;
    }
}

/* bonus blocks, coins and the goal */
static void handle_tiles(Game *g) {
    Body *pb = &g->player.body;
    int tx, ty;

    if (pb->bump_tx >= 0 &&
        level_get(&g->level, pb->bump_tx, pb->bump_ty) == T_BONUS) {
        level_set(&g->level, pb->bump_tx, pb->bump_ty, T_USED);
        add_coin(g);
        g->score += SCORE_BONUS;
    }

    /* the hitbox can cover up to 4 coins at once */
    while (body_find_tile(pb, &g->level, TF_COLLECT, &tx, &ty)) {
        level_set(&g->level, tx, ty, T_EMPTY);
        add_coin(g);
        g->score += SCORE_COIN;
    }

    if (body_find_tile(pb, &g->level, TF_GOAL, &tx, &ty)) {
        /* don't zero time_left: check_death treats 0 as time up */
        g->score += (u32)g->time_left * SCORE_TIME;
        set_state(g, GS_LEVEL_CLEAR);
    }
}

static void kill_player(Game *g);

#define SQUASH_FRAMES  30
#define MAX_COMBO       3   /* stomp combo scores 200, 400, 800, 1600 max */

static u8 s_combo;          /* stomps since last touching the ground */

static void handle_enemies(Game *g) {
    Player *p = &g->player;
    Body *pb = &p->body;
    int stomped = 0;
    int i, j;

    if (pb->on_ground) s_combo = 0;

    /* player vs enemies */
    for (i = 0; i < g->num_enemies; i++) {
        Enemy *e = &g->enemies[i];
        Body *eb = &e->body;
        int feet, stomp_line;

        if (e->state != ES_WALK) continue;
        if (!aabb_overlap(pb, eb)) continue;

        /* stomp = falling with feet above the enemy's middle; the +4 px
         * allows for the feet sinking in before the overlap is seen */
        feet       = PX(pb->y) + pb->h;
        stomp_line = PX(eb->y) + eb->h / 2 + 4;

        /* || stomped: the first stomp's bounce makes vy < 0, which would
         * turn a second enemy in the same frame into a hit */
        if ((pb->vy > 0 || stomped) && feet < stomp_line) {
            e->state = ES_SQUASHED;
            e->timer = SQUASH_FRAMES;
            eb->vx = 0;
            pb->vy = STOMP_BOUNCE;
            g->score += (u32)SCORE_STOMP << s_combo;
            if (s_combo < MAX_COMBO) s_combo++;
            stomped = 1;
        } else if (p->invuln == 0) {
            kill_player(g);
            return;
        }
    }

    /* enemy vs enemy: each pair once; flip only speeds pointing at the
     * other one, so overlapping pairs don't flip back and forth */
    for (i = 0; i < g->num_enemies; i++) {
        Body *a = &g->enemies[i].body;
        if (g->enemies[i].state != ES_WALK) continue;
        for (j = i + 1; j < g->num_enemies; j++) {
            Body *b = &g->enemies[j].body;
            if (g->enemies[j].state != ES_WALK) continue;
            if (!aabb_overlap(a, b)) continue;
            if (a->x < b->x) {
                if (a->vx > 0) a->vx = -a->vx;
                if (b->vx < 0) b->vx = -b->vx;
            } else {
                if (a->vx < 0) a->vx = -a->vx;
                if (b->vx > 0) b->vx = -b->vx;
            }
        }
    }
}

/* the life is taken at the end of GS_DYING */
static void kill_player(Game *g) {
    g->player.alive = 0;
    set_state(g, GS_DYING);
}

/* level clock, pits and spikes */
static void check_death(Game *g) {
    Body *pb = &g->player.body;

    if (g->state != GS_PLAYING) return;     /* already killed this frame */

    /* driven by timer ticks, not frames, so slow frames don't slow the
     * clock; unsigned subtraction handles wrap-around */
    while (g_ticks - g->clock_tick >= FRAME_HZ) {
        g->clock_tick += FRAME_HZ;
        if (g->time_left > 0) g->time_left--;
    }
    if (g->time_left == 0) {
        kill_player(g);
        return;
    }

    if (PX(pb->y) > LEVEL_H * TILE) {       /* fully below the screen */
        kill_player(g);
        return;
    }

    if (body_find_tile(pb, &g->level, TF_HAZARD, 0, 0)) {
        kill_player(g);
        return;
    }
}

/* high_score is kept */
static void new_game(Game *g) {
    g->score = 0;
    g->coins = 0;
    g->lives = START_LIVES;
    g->level_index = 0;
    game_start_level(g);
    set_state(g, GS_PLAYING);
}

void game_update(Game *g, const InputState *in) {
    /* SW8 pauses everything, including the level clock */
    if (g->state == GS_PLAYING && in->pause) {
        if (!g->paused) {
            g->paused = 1;
            g->pause_tick = g_ticks;
        }
        return;
    }
    if (g->paused) {
        g->paused = 0;
        g->clock_tick += g_ticks - g->pause_tick;   /* don't count paused time */
    }

    g->frame++;
    g->state_timer++;

    switch (g->state) {
    case GS_TITLE:
        if (in->jump_pressed) new_game(g);
        break;

    case GS_PLAYING:
        player_update(&g->player, in, &g->level);
        enemies_update(g->enemies, g->num_enemies, &g->level, g->camera_x);
        handle_tiles(g);
        if (g->state != GS_PLAYING) break;  /* reached the goal: can't die now */
        handle_enemies(g);
        check_death(g);
        update_camera(g);
        break;

    case GS_DYING:
        /* hop up, then fall through the floor (no collision) */
        if (g->state_timer == 1) {
            g->player.body.vx = 0;
            g->player.body.vy = JUMP_VEL;
            g->player.body.on_ground = 0;
            g->player.invuln = 0;
        }
        g->player.body.vy += GRAVITY;
        if (g->player.body.vy > MAX_FALL)
            g->player.body.vy = MAX_FALL;
        g->player.body.y += g->player.body.vy;
        if (g->state_timer > 90) {
            g->lives--;
            if (g->lives <= 0) {
                set_state(g, GS_GAME_OVER);
            } else {
                game_start_level(g);
                set_state(g, GS_PLAYING);
            }
        }
        break;

    case GS_LEVEL_CLEAR:
        if (g->state_timer >= 3 * FRAME_HZ) {
            if (g->level_index + 1 < NUM_LEVELS) {
                g->level_index++;
                game_start_level(g);
                set_state(g, GS_PLAYING);
            } else {
                set_state(g, GS_TITLE);
            }
        }
        break;

    case GS_GAME_OVER:
        if (g->state_timer >= 3 * FRAME_HZ)
            new_game(g);
        break;
    }

    if (g->score > g->high_score) g->high_score = g->score;

    hex_show_lives_coins(g->lives, g->coins);
    leds_show_count(g->lives);
}

/* ---------------- rendering ----------------
 * A string of n chars is n * 4 * scale - scale px wide, 5 * scale tall. */

static void draw_centered(const char *s, int y, u8 color, int scale) {
    vga_draw_text((SCREEN_W - vga_text_width(s, scale)) / 2, y, s, color, scale);
}

/* top tile row, which levels keep free of solid tiles */
static void draw_hud(const Game *g) {
    vga_draw_text(8, 4, "SCORE", COLOR_WHITE, 1);
    vga_draw_number(32, 4, g->score, 6, COLOR_WHITE, 1);
    vga_draw_text(96, 4, "COINS", COLOR_YELLOW, 1);
    vga_draw_number(120, 4, g->coins, 2, COLOR_YELLOW, 1);
    vga_draw_text(160, 4, "LIVES", COLOR_WHITE, 1);
    vga_draw_number(184, 4, (u32)(g->lives < 0 ? 0 : g->lives), 1, COLOR_WHITE, 1);
    vga_draw_text(204, 4, "LV", COLOR_WHITE, 1);
    vga_draw_number(216, 4, (u32)(g->level_index + 1), 1, COLOR_WHITE, 1);
    vga_draw_text(240, 4, "TIME", COLOR_WHITE, 1);
    vga_draw_number(260, 4, g->time_left, 3, COLOR_WHITE, 1);
}

/* back to front; never modifies the game state */
void game_render(const Game *g) {
    vga_clear(g->sky);
    level_draw(&g->level, g->camera_x);
    enemies_draw(g->enemies, g->num_enemies, g->camera_x, g->frame);
    if (g->state != GS_TITLE)
        player_draw(&g->player, g->camera_x, g->frame);
    draw_hud(g);

    switch (g->state) {
    case GS_TITLE:
        vga_fill_rect(60, 60, 200, 100, COLOR_BLACK);
        draw_centered("BIT'S ADVENTURE", 72, COLOR_YELLOW, 3);
        draw_centered("SW0 RIGHT  SW1 LEFT  SW2 RUN  SW8 PAUSE", 104, COLOR_WHITE, 1);
        if (g->frame & 32) draw_centered("PRESS KEY1 TO START", 120, COLOR_WHITE, 2);
        /* label + number centred as one unit */
        vga_draw_text(127, 144, "HIGH SCORE", COLOR_YELLOW, 1);
        vga_draw_number(171, 144, g->high_score, 6, COLOR_YELLOW, 1);
        break;
    case GS_GAME_OVER:
        draw_centered("GAME OVER", 100, COLOR_RED, 4);
        if (g->score > 0 && g->score == g->high_score)
            draw_centered("NEW HIGH SCORE!", 140, COLOR_YELLOW, 2);
        break;
    case GS_LEVEL_CLEAR:
        if (g->level_index + 1 < NUM_LEVELS) {
            draw_centered("LEVEL CLEAR!", 100, COLOR_YELLOW, 4);
            /* countdown 3, 2, 1 */
            vga_draw_text(108, 132, "NEXT LEVEL IN", COLOR_WHITE, 1);
            vga_draw_number(164, 132, (u32)(3 - g->state_timer / FRAME_HZ), 1, COLOR_WHITE, 1);
        } else {
            draw_centered("YOU WIN!", 100, COLOR_YELLOW, 4);
        }
        break;
    default:
        break;
    }

    if (g->paused) {
        vga_fill_rect(110, 100, 100, 36, COLOR_BLACK);
        draw_centered("PAUSED", 108, COLOR_WHITE, 3);
    }
}
