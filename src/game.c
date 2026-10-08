/* game.c - game state machine, game rules and screen layout.
 *
 * State machine (g->state). game_update() runs the code for the current
 * state once per frame; set_state() switches state and restarts
 * g->state_timer, which counts frames spent in that state.
 *
 *   GS_TITLE --KEY1--> GS_PLAYING --enemy/spike/pit/time--> GS_DYING
 *                         |                                    |
 *                         | goal reached                       | after 1.5 s, one life less
 *                         v                                    v
 *                   GS_LEVEL_CLEAR                  lives left? GS_PLAYING (same level)
 *                         |                         no lives?   GS_GAME_OVER
 *                         | after 3 s                                |
 *                         v                                          | after 3 s
 *        more levels? GS_PLAYING (next level)                        v
 *        last level?  GS_TITLE                         GS_PLAYING (new game, level 1)
 *
 * The rules inside GS_PLAYING are split into helpers, run in this order
 * every frame: move the player and enemies, then handle_tiles (coins,
 * bonus blocks, goal), handle_enemies (stomp / get hit), check_death
 * (clock, pit, spikes), and finally update_camera.
 *
 * Rendering (game_render) never changes the game state; it only reads it.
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
#include "perf.h"
 
/* Switch to state s and restart its frame counter at 0. game_update()
 * adds 1 BEFORE running the state's code, so the first frame in a new
 * state sees state_timer == 1. */
static void set_state(Game *g, GameState s) {
    g->state = s;
    g->state_timer = 0;
}
 
/* Power-on initialisation: score, coins and lives reset, level 1 loaded
 * so it can be drawn behind the title box, then the title screen. */
void game_init(Game *g) {
    g->score = 0;
    g->coins = 0;
    g->lives = START_LIVES;
    g->frame = 0;
    g->level_index = 0;                 /* index into g_levels: 0 = level 1 */
    g->paused = 0;
    g->high_score = 0;                  /* set only here, so it survives new
                                           games until the board is reset   */
    game_start_level(g);
    set_state(g, GS_TITLE);
}
 
/* (Re)load the level g->level_index from its strings: tiles, enemies,
 * player start, camera, clock. Used when a level starts AND after losing
 * a life (everything collected or stomped comes back). Score, coins and
 * lives are not touched. */
void game_start_level(Game *g) {
    const LevelDef *def = &g_levels[g->level_index];
    level_load(&g->level, def->rows, g->enemies, &g->num_enemies);
    g->sky = def->sky;
    player_init(&g->player, g->level.spawn_x, g->level.spawn_y);
    g->camera_x = 0;                    /* view starts at the left end */
    g->time_left = LEVEL_TIME;
    g->clock_tick = g_ticks;            /* the first clock second starts now */
}
 
/* update_camera - make the view follow the player.
 *
 * The camera follows the player in BOTH directions, using a "dead zone"
 * (a window in the screen inside which the player can move without the
 * camera moving):
 *
 *   screen:  |<--------------------- 320 px --------------------->|
 *            |           |  dead zone  |                          |
 *            0      CAM_ZONE_LEFT  CAM_ZONE_RIGHT              SCREEN_W
 *                  (1/3 = 106)    (1/2 = 160)
 *
 *   - While the player is inside the dead zone the camera stays still,
 *     so small steps back and forth do not shake the whole screen.
 *   - Walking right, the player pushes the right side of the zone: the
 *     camera scrolls with them and they stay in the middle of the screen,
 *     with half a screen (160 px = 10 tiles) of view ahead - enough to
 *     see a pit or enemy coming at full running speed.
 *   - Walking left, the player pushes the left side of the zone: the
 *     camera scrolls back and they stay 1/3 from the left edge.
 *   The zone is placed left of centre because the levels are played
 *   left-to-right, so looking ahead (right) matters more than behind.
 *
 * Why both directions: the player can go back for coins they missed and
 * can never walk out of view. (The classic Mario rule - the camera only
 * moves right - is simpler, but then the left screen edge has to act as a
 * wall so the player cannot leave the screen.)
 *
 * Scrolling is smooth because camera_x is an exact pixel position that
 * changes by at most the player's speed (<= 2 px, MAX_RUN) per frame, and
 * level_draw draws tiles that are cut off at the screen edges. */
#define CAM_ZONE_LEFT   (SCREEN_W / 3)   /* 320 / 3 = 106 px (integer division
                                            drops the .67) from the left edge */
#define CAM_ZONE_RIGHT  (SCREEN_W / 2)   /* 320 / 2 = 160 px: screen centre   */
 
static void update_camera(Game *g) {
    /* the player's position in the WORLD (pixels from the level start);
     * PX converts the subpixel position to whole pixels */
    s32 player_x = PX(g->player.body.x);
 
    /* the player's position on the SCREEN: world x minus where the
     * camera (the left edge of the screen) is in the world */
    s32 screen_x = player_x - g->camera_x;
 
    /* largest camera position: the right screen edge exactly at the level
     * end. E.g. level 1 is 80 tiles = 1280 px wide -> max_x = 960. */
    s32 max_x = level_width_px(&g->level) - SCREEN_W;
 
    /* player past the right side of the dead zone: move the camera right
     * just far enough that they are exactly on that side again
     * (camera_x + CAM_ZONE_RIGHT == player_x) */
    if (screen_x > CAM_ZONE_RIGHT)
        g->camera_x = player_x - CAM_ZONE_RIGHT;
 
    /* player past the left side of the dead zone: move the camera left
     * in the same way */
    else if (screen_x < CAM_ZONE_LEFT)
        g->camera_x = player_x - CAM_ZONE_LEFT;
 
    /* never show anything past the ends of the level (near the start and
     * the goal the camera stops and the player walks towards the edge).
     * Check max_x first: a level narrower than one screen has max_x < 0,
     * and the second check then puts the camera at 0. */
    if (g->camera_x > max_x) g->camera_x = max_x;
    if (g->camera_x < 0)     g->camera_x = 0;
 
    /* No need to stop the player at the screen edge: the camera always
     * keeps them in view, and the level edges are walls already
     * (level_get returns T_STONE outside the map's columns). */
}
 
#define SCORE_TIME   10     /* goal bonus: points per second left on the clock */
#define MAX_LIVES     9     /* the 7-segment display shows lives with one digit */
 
/* One more coin: used both for coins in the map and for bonus blocks.
 * Classic rule: at 100 coins the counter goes back to 0 and the player
 * gets an extra life (this also keeps the 2-digit coin display correct).
 * Lives stop at MAX_LIVES so they always fit in one digit. */
static void add_coin(Game *g) {
    g->coins++;
    if (g->coins >= 100) {
        g->coins = 0;
        if (g->lives < MAX_LIVES) g->lives++;
    }
}
 
/* What the player touches in the map: bonus blocks, coins and the goal. */
static void handle_tiles(Game *g) {
    Body *pb = &g->player.body;
    int tx, ty;                         /* tile column / row found by body_find_tile */
 
    /* 1. Head bump. body_move_and_collide fills in bump_tx / bump_ty with
     * the tile the player hit from below this frame (-1 = nothing hit).
     * Only bonus blocks react; bumping stone or a used block does nothing. */
    if (pb->bump_tx >= 0 &&
        level_get(&g->level, pb->bump_tx, pb->bump_ty) == T_BONUS) {
        /* turn it into a "used" block so it only pays out once */
        level_set(&g->level, pb->bump_tx, pb->bump_ty, T_USED);
        add_coin(g);
        g->score += SCORE_BONUS;
    }
 
    /* 2. Coins. body_find_tile returns the FIRST collectible tile inside
     * the player's hitbox. The 12x16 px hitbox can overlap up to 2
     * columns x 2 rows = 4 tiles at once, so loop until no coin is left.
     * The loop always ends, because each coin found is removed from the
     * map (set to T_EMPTY) before searching again. */
    while (body_find_tile(pb, &g->level, TF_COLLECT, &tx, &ty)) {
        level_set(&g->level, tx, ty, T_EMPTY);
        add_coin(g);
        g->score += SCORE_COIN;
    }
 
    /* 3. Goal. Touching the pole or the flag finishes the level. Seconds
     * left on the clock are turned into bonus points, which rewards
     * playing fast. set_state also resets state_timer, which the
     * GS_LEVEL_CLEAR state uses to time its 3 s message. */
    if (body_find_tile(pb, &g->level, TF_GOAL, &tx, &ty)) {
        /* (time_left is NOT set to 0 here: check_death treats 0 as
         * "time is up" and would kill the player on the flag) */
        g->score += (u32)g->time_left * SCORE_TIME;     /* e.g. 120 s x 10 = 1200 */
        set_state(g, GS_LEVEL_CLEAR);
    }
}
 
static void kill_player(Game *g);   /* forward declaration: defined below,
                                       next to check_death, but used first
                                       in handle_enemies */
 
#define SQUASH_FRAMES  30   /* how long the flat sprite stays: 30 / 60 fps = 0.5 s */
/* Stomp combo: the n-th stomp in a row (counting from 0) scores
 * 200 << n, i.e. 200 * 2^n: 200, 400, 800, 1600. s_combo stops at
 * MAX_COMBO = 3, so the 5th and later stomps keep scoring 1600. */
#define MAX_COMBO       3
 
/* Stomps in a row without touching the ground. Only game.c needs it, so
 * it is a file-local (static) variable instead of a field in Game. */
static u8 s_combo;
 
/* Player vs enemy (stomp or get hit), then enemy vs enemy (turn around). */
static void handle_enemies(Game *g) {
    Player *p = &g->player;
    Body *pb = &p->body;
    int stomped = 0;    /* did the player stomp an enemy THIS frame? */
    int i, j;
 
    /* standing on the ground ends the combo */
    if (pb->on_ground) s_combo = 0;
 
    /* ---- 1. player vs every walking enemy ---- */
    for (i = 0; i < g->num_enemies; i++) {
        Enemy *e = &g->enemies[i];
        Body *eb = &e->body;
        int feet, stomp_line;
 
        /* squashed and inactive enemies are harmless */
        if (e->state != ES_WALK) continue;
        if (!aabb_overlap(pb, eb)) continue;
 
        /* Stomp or hit? It is a stomp when the player comes down onto the
         * enemy: moving down (vy > 0), with the feet still in the upper
         * half of the enemy. The +4 px tolerance is needed because the
         * player falls up to 6 px per frame (MAX_FALL), so by the time the
         * overlap is noticed the feet can already be a few pixels into
         * the enemy. Touching it from the side or from below is a hit. */
        feet       = PX(pb->y) + pb->h;                 /* first pixel row below the feet */
        stomp_line = PX(eb->y) + eb->h / 2 + 4;         /* enemy's middle row + 4 px
                                                           (beetle: 10 / 2 + 4 = 9 px
                                                           below its top) */
 
        /* || stomped: the first stomp sets vy negative (the bounce), so
         * without this a second enemy overlapped in the same frame would
         * count as a hit and kill the player while stomping both. */
        if ((pb->vy > 0 || stomped) && feet < stomp_line) {
            e->state = ES_SQUASHED;
            e->timer = SQUASH_FRAMES;       /* enemies_update counts it down */
            eb->vx = 0;
            pb->vy = STOMP_BOUNCE;          /* bounce up off the enemy */
            g->score += (u32)SCORE_STOMP << s_combo;    /* << n = * 2^n: doubles
                                                           per combo step */
            if (s_combo < MAX_COMBO) s_combo++;
            stomped = 1;
        } else if (p->invuln == 0) {
            /* hit from the side or below. invuln would give a short safe
             * time after a hit, but every hit currently costs a life, so
             * it is always 0 here (see INVULN_FRAMES in game.h) */
            kill_player(g);
            return;                         /* dead: nothing more to check */
        }
    }
 
    /* ---- 2. enemy vs enemy: two walkers that bump into each other both
     * turn around, instead of walking through each other. Every pair is
     * tested exactly once (j starts at i + 1, so (a, b) is tested but
     * not (b, a) or (a, a)); with MAX_ENEMIES = 16 that is at most
     * 16 * 15 / 2 = 120 cheap tests per frame. ---- */
    for (i = 0; i < g->num_enemies; i++) {
        Body *a = &g->enemies[i].body;
        if (g->enemies[i].state != ES_WALK) continue;
        for (j = i + 1; j < g->num_enemies; j++) {
            Body *b = &g->enemies[j].body;
            if (g->enemies[j].state != ES_WALK) continue;
            if (!aabb_overlap(a, b)) continue;
            /* Make each one walk AWAY from the other: only flip a speed
             * that points towards the other enemy. Flipping both
             * unconditionally could leave them stuck, flipping back and
             * forth every frame while they still overlap. */
            if (a->x < b->x) {              /* a is on the left:        */
                if (a->vx > 0) a->vx = -a->vx;      /* a must go left   */
                if (b->vx < 0) b->vx = -b->vx;      /* b must go right  */
            } else {                        /* a is on the right:       */
                if (a->vx < 0) a->vx = -a->vx;      /* a must go right  */
                if (b->vx > 0) b->vx = -b->vx;      /* b must go left   */
            }
        }
    }
}
 
/* Start the dying animation. The life is taken away at the END of the
 * animation, in the GS_DYING case of game_update. */
static void kill_player(Game *g) {
    g->player.alive = 0;
    set_state(g, GS_DYING);
}
 
/* Run the level clock and kill the player when time runs out, when they
 * fall into a pit, or when they touch spikes. */
static void check_death(Game *g) {
    Body *pb = &g->player.body;
 
    /* already killed by an enemy in handle_enemies this frame: do not
     * kill twice (and do not keep the clock running while dying) */
    if (g->state != GS_PLAYING) return;
 
    /* 1. Clock. Driven by the timer interrupt, not by counting frames:
     * g_ticks goes up FRAME_HZ (60) times per second even if a slow frame
     * makes the game fall behind, so the clock stays accurate in real
     * seconds. One second is taken off for every 60 ticks since
     * clock_tick. A loop rather than an if, in case more than a second
     * passed since the last check. g_ticks - clock_tick is unsigned, so
     * it stays correct even when g_ticks wraps around. */
    while (g_ticks - g->clock_tick >= FRAME_HZ) {
        g->clock_tick += FRAME_HZ;
        if (g->time_left > 0) g->time_left--;
    }
    if (g->time_left == 0) {                    /* time is up */
        kill_player(g);
        return;
    }
 
    /* 2. Fell into a pit: the TOP of the hitbox is below the bottom of the
     * level (15 rows * 16 px = 240 px = the bottom screen edge), so the
     * player is completely out of view. level_get returns T_EMPTY below
     * the map, so nothing stops the fall. */
    if (PX(pb->y) > LEVEL_H * TILE) {
        kill_player(g);
        return;
    }
 
    /* 3. Spikes: any hazard tile inside the player's hitbox. Spikes are
     * not solid, so the player walks into them instead of on them. The
     * tile position is not needed, hence the two 0 (null) pointers. */
    if (body_find_tile(pb, &g->level, TF_HAZARD, 0, 0)) {
        kill_player(g);
        return;
    }
}
 
/* A completely new game: level 1, START_LIVES lives, score 0. Used by the
 * title screen and after GAME OVER. high_score is NOT reset here. */
static void new_game(Game *g) {
    g->score = 0;
    g->coins = 0;
    g->lives = START_LIVES;
    g->level_index = 0;
    game_start_level(g);
    set_state(g, GS_PLAYING);
}
 
/* One frame of game logic: what happens depends on the current state. */
void game_update(Game *g, const InputState *in) {
    /* Pause with SW8, only while playing. Returning here freezes
     * everything: physics, enemies, animations (frame) and the clock. */
    if (g->state == GS_PLAYING && in->pause) {
        if (!g->paused) {                       /* first paused frame */
            g->paused = 1;
            g->pause_tick = g_ticks;            /* remember when the pause began */
        }
        return;
    }
    if (g->paused) {                            /* first frame after a pause */
        g->paused = 0;
        /* the timer interrupt kept counting g_ticks during the pause:
         * move clock_tick forward by the paused time (now - start) so the
         * paused seconds are not taken off the level clock */
        g->clock_tick += g_ticks - g->pause_tick;
    }
 
    g->frame++;                                 /* global animation counter */
    g->state_timer++;                           /* frames in this state     */
 
    switch (g->state) {
    case GS_TITLE:
        if (in->jump_pressed) new_game(g);      /* KEY1 starts the game */
        break;
 
    case GS_PLAYING:                        /* order: move, then rules, then camera */
        player_update(&g->player, in, &g->level);
        enemies_update(g->enemies, g->num_enemies, &g->level, g->camera_x);
        handle_tiles(g);
        /* reached the goal this frame: stop here, so an enemy or spike
         * touched on the same frame cannot kill the player after winning */
        if (g->state != GS_PLAYING) break;
        handle_enemies(g);
        check_death(g);
        update_camera(g);
        break;
 
    case GS_DYING:
        /* First frame of the state (set_state reset the timer to 0, and it
         * was just incremented to 1): a small hop up, like classic Mario,
         * then gravity pulls the player down off the bottom of the screen.
         * No collision with the map here, so the player falls through
         * the floor. */
        if (g->state_timer == 1) {
            g->player.body.vx = 0;
            g->player.body.vy = JUMP_VEL;
            g->player.body.on_ground = 0;
            g->player.invuln = 0;               /* no blinking while dying */
        }
        g->player.body.vy += GRAVITY;
        if (g->player.body.vy > MAX_FALL)
            g->player.body.vy = MAX_FALL;
        g->player.body.y += g->player.body.vy;
        if (g->state_timer > 90) {          /* 90 frames / 60 fps = 1.5 s */
            g->lives--;
            if (g->lives <= 0) {
                set_state(g, GS_GAME_OVER);
            } else {
                game_start_level(g);        /* restart the same level */
                set_state(g, GS_PLAYING);
            }
        }
        break;
 
    case GS_LEVEL_CLEAR:
        /* Show the message for 3 s (3 * 60 = 180 frames), then go on
         * automatically: next level, keeping score, coins and lives; after
         * the last level the game is won and returns to the title screen.
         * level_index + 1 < NUM_LEVELS means "there is another level". */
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
        /* Show GAME OVER for 3 s (180 frames), then start a new game at
         * level 1 automatically. */
        if (g->state_timer >= 3 * FRAME_HZ)
            new_game(g);
        break;
    }
 
    /* best score since power-on */
    if (g->score > g->high_score) g->high_score = g->score;
 
    /* Board outputs, refreshed every frame: lives and coins on the
     * 7-segment displays (HEX3 lives, HEX2 blank, HEX1-0 coins), lives
     * also as a row of LEDs. The score is shown in the VGA HUD. */
    hex_show_lives_coins(g->lives, g->coins);
    leds_show_count(g->lives);
}
 
/* ---------------- rendering ----------------
 * Screen positions below are in pixels, (0, 0) = top-left of the screen.
 * Text sizes for reference (see vga_text_width): one character takes
 * 4 * scale px horizontally and is 5 * scale px tall, so a string of n
 * characters is n * 4 * scale - scale px wide. */
 
/* Text centred horizontally: left x = (screen width - text width) / 2. */
static void draw_centered(const char *s, int y, u8 color, int scale) {
    vga_draw_text((SCREEN_W - vga_text_width(s, scale)) / 2, y, s, color, scale);
}
 
/* The HUD in the top tile row (y 0..15, where the levels only have sky
 * and clouds): score, coins, lives, level number and time left, at
 * scale 1. All text is at y = 4, so the 5 px tall characters (rows 4..8)
 * sit inside the 16 px band. A label of n characters is n * 4 - 1 px
 * wide, and the number after it starts 5 px after the label ends:
 *   "SCORE" x 8..26     number x 32 (6 digits, zero padded: 000000)
 *   "COINS" x 96..114   number x 120 (2 digits)
 *   "LIVES" x 160..178  number x 184 (1 digit)
 *   "LV"    x 204..210  number x 216 (level index + 1, so it starts at 1)
 *   "TIME"  x 240..254  number x 260 (3 digits, max 300)               */
static void draw_hud(const Game *g) {
    vga_draw_text(8, 4, "SCORE", COLOR_WHITE, 1);
    vga_draw_number(32, 4, g->score, 6, COLOR_WHITE, 1);
    vga_draw_text(96, 4, "COINS", COLOR_YELLOW, 1);
    vga_draw_number(120, 4, g->coins, 2, COLOR_YELLOW, 1);
    vga_draw_text(160, 4, "LIVES", COLOR_WHITE, 1);
    /* lives is signed; never pass a negative value to the unsigned printer */
    vga_draw_number(184, 4, (u32)(g->lives < 0 ? 0 : g->lives), 1, COLOR_WHITE, 1);
    vga_draw_text(204, 4, "LV", COLOR_WHITE, 1);
    vga_draw_number(216, 4, (u32)(g->level_index + 1), 1, COLOR_WHITE, 1);
    vga_draw_text(240, 4, "TIME", COLOR_WHITE, 1);
    vga_draw_number(260, 4, g->time_left, 3, COLOR_WHITE, 1);
}
 
/* Draw one complete frame into the back buffer, back to front (later
 * drawing covers earlier drawing - the "painter's algorithm"):
 * sky, tiles, enemies, player, HUD, then state messages on top. */
void game_render(const Game *g) {
    /* PROF_BEGIN / PROF_END measure each part in a BENCH build only;
     * in a normal build they compile to nothing. */
    PROF_BEGIN();
    vga_clear(g->sky);                      /* sky colour fills every pixel */
    PROF_END(PROF_CLEAR);
    PROF_BEGIN();
    level_draw(&g->level, g->camera_x);
    PROF_END(PROF_TILES);
    PROF_BEGIN();
    enemies_draw(g->enemies, g->num_enemies, g->camera_x, g->frame);
    if (g->state != GS_TITLE)               /* no player behind the title box */
        player_draw(&g->player, g->camera_x, g->frame);
    PROF_END(PROF_SPRITES);
    PROF_BEGIN();                           /* HUD + messages: all text */
    draw_hud(g);
 
    switch (g->state) {
    case GS_TITLE:
        /* black box x 60..259, y 60..159: 200 x 100 px, centred
         * horizontally ((320 - 200) / 2 = 60), with room for 4 lines */
        vga_fill_rect(60, 60, 200, 100, COLOR_BLACK);
        /* title at scale 3: 15 chars -> 15*12 - 3 = 177 px wide, 15 px tall (y 72..86) */
        draw_centered("BIT'S ADVENTURE", 72, COLOR_YELLOW, 3);
        draw_centered("SW0 RIGHT  SW1 LEFT  SW2 RUN  SW8 PAUSE", 104, COLOR_WHITE, 1);
        /* Blinking prompt. frame & 32 tests bit 5 of the frame counter,
         * which is 0 for 32 frames, then 1 for 32 frames, and so on:
         * 32 shown + 32 hidden = a 64-frame cycle, about one blink per
         * second (64 / 60 = 1.07 s). */
        if (g->frame & 32) draw_centered("PRESS KEY1 TO START", 120, COLOR_WHITE, 2);
        /* "HIGH SCORE" (10 chars = 39 px) + 5 px gap + 6 digits (23 px)
         * = 67 px in total; (320 - 67) / 2 = 126.5 -> starts at x 127,
         * the number at 127 + 39 + 5 = 171, so the pair is centred. */
        vga_draw_text(127, 144, "HIGH SCORE", COLOR_YELLOW, 1);
        vga_draw_number(171, 144, g->high_score, 6, COLOR_YELLOW, 1);
        break;
    case GS_GAME_OVER:
        draw_centered("GAME OVER", 100, COLOR_RED, 4);     /* 9 chars * 16 - 4 = 140 px */
        /* the score of the game that just ended is the new record */
        if (g->score > 0 && g->score == g->high_score)
            draw_centered("NEW HIGH SCORE!", 140, COLOR_YELLOW, 2);
        break;
    case GS_LEVEL_CLEAR:
        if (g->level_index + 1 < NUM_LEVELS) {             /* another level follows */
            draw_centered("LEVEL CLEAR!", 100, COLOR_YELLOW, 4);
            /* Countdown to the automatic level change (see game_update).
             * state_timer runs 0..179 here; state_timer / 60 is the number
             * of whole seconds passed (0, 1, 2), so 3 minus it shows
             * 3, 2, 1. The text "NEXT LEVEL IN" is 13 chars = 51 px wide
             * (x 108..158); the digit follows at x 164. */
            vga_draw_text(108, 132, "NEXT LEVEL IN", COLOR_WHITE, 1);
            vga_draw_number(164, 132, (u32)(3 - g->state_timer / FRAME_HZ), 1, COLOR_WHITE, 1);
        } else {                                            /* the last level */
            draw_centered("YOU WIN!", 100, COLOR_YELLOW, 4);
        }
        break;
    default:                                /* GS_PLAYING, GS_DYING: no message */
        break;
    }
 
    /* Pause box, drawn last so it covers everything: 100 x 36 px at
     * (110, 100), centred horizontally ((320 - 100) / 2 = 110). "PAUSED"
     * at scale 3 is 15 px tall, drawn at y 108..122 inside the box. */
    if (g->paused) {
        vga_fill_rect(110, 100, 100, 36, COLOR_BLACK);
        draw_centered("PAUSED", 108, COLOR_WHITE, 3);
    }
    PROF_END(PROF_TEXT);
}
