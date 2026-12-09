/* game.h - shared types and constants used by the whole game (code in game.c) */
#ifndef GAME_H
#define GAME_H

#include "hw.h"

/* fixed point: positions and speeds are in 1/16 pixels since there's no FPU */
#define FX_SHIFT   4
#define FX_ONE     (1 << FX_SHIFT)               /* one pixel = 16 subpixels */
#define FX(px)     ((s32)(px) << FX_SHIFT)       /* pixels -> subpixels */
#define PX(fx)     ((s32)(fx) >> FX_SHIFT)       /* subpixels -> pixels */

/* world size, the map is a grid of 16x16 tiles */
#define TILE            16
#define TILE_SHIFT      4                         /* px >> 4 gives the tile index */
#define VIEW_TILES_X    (SCREEN_W / TILE)         /* 20 tiles across */
#define VIEW_TILES_Y    (SCREEN_H / TILE)         /* 15 tiles down */
#define LEVEL_MAX_W     128                       /* max level width in tiles */
#define LEVEL_H         VIEW_TILES_Y              /* levels are one screen tall */
#define HUD_HEIGHT      16                        /* top row is used by the HUD */

/* physics tuning, in subpixels per frame (60 fps) */
#define GRAVITY          6
#define GRAVITY_HELD     3      /* weaker gravity while holding jump */
#define JUMP_VEL        (-96)
#define MAX_FALL         96     /* kept under one tile so we can't fall through floors */
#define WALK_ACCEL       2
#define RUN_ACCEL        3
#define FRICTION         2
#define MAX_WALK         20
#define MAX_RUN          32
#define STOMP_BOUNCE    (-64)  /* bounce after stomping an enemy */
#define ENEMY_SPEED      8
#define INVULN_FRAMES    90     /* not used yet */

/* game rules */
#define START_LIVES      5
#define LEVEL_TIME       300    /* seconds per level */
#define SCORE_COIN       100
#define SCORE_STOMP      200    /* doubles for each stomp in a row */
#define SCORE_BONUS      50
#define MAX_ENEMIES      16

/* every kind of tile in the map */
typedef enum {
    T_EMPTY = 0,
    T_GROUND,
    T_DIRT,
    T_STONE,
    T_BONUS,
    T_USED,
    T_COIN,
    T_SPIKE,
    T_POLE,
    T_FLAG,
    T_BUSH,
    T_CLOUD,
    T_COUNT         /* number of tile types */
} TileType;

/* tile property flags, one bit each so they can be combined */
#define TF_SOLID    0x01   /* blocks movement */
#define TF_OPAQUE   0x02   /* fills the whole tile, can be drawn fast */
#define TF_COLLECT  0x04   /* picked up on touch */
#define TF_HAZARD   0x08   /* kills on touch */
#define TF_GOAL     0x10   /* ends the level */
#define TF_BUMP     0x20   /* reacts when hit from below */

/* position, speed and hitbox of anything that moves */
typedef struct {
    s32 x, y;           /* top-left corner, in subpixels */
    s32 vx, vy;         /* speed, in subpixels per frame */
    s16 w, h;           /* hitbox size in pixels */
    u8  on_ground;
    u8  hit_wall;
    u8  hit_ceiling;
    s16 bump_tx, bump_ty;  /* tile hit from below this frame, -1 if none */
} Body;

/* the player */
typedef struct {
    Body body;
    u8  facing_left;
    u8  alive;
    u8  anim_frame;     /* which walk sprite to show */
    u8  anim_timer;
    u16 invuln;         /* not used yet */
} Player;

typedef enum { EN_BEETLE = 0, EN_TYPE_COUNT } EnemyType;
typedef enum { ES_INACTIVE = 0, ES_WALK, ES_SQUASHED } EnemyState;

/* one enemy */
typedef struct {
    Body body;
    u8  type;           /* EnemyType */
    u8  state;          /* EnemyState */
    u16 timer;          /* how long the squashed sprite stays */
} Enemy;

/* the tile map of the current level */
typedef struct {
    u8  tiles[LEVEL_H][LEVEL_MAX_W];
    int width;              /* columns actually used */
    s32 spawn_x, spawn_y;   /* player start, in pixels */
} Level;

/* which screen the game is on */
typedef enum {
    GS_TITLE = 0,
    GS_PLAYING,
    GS_DYING,
    GS_LEVEL_CLEAR,
    GS_GAME_OVER
} GameState;

/* everything about the running game, one global copy lives in main.c */
typedef struct {
    GameState state;
    u16 state_timer;    /* frames spent in the current state */
    u32 score;
    u16 coins;
    s8  lives;
    u16 time_left;      /* seconds left */
    u32 clock_tick;
    s32 camera_x;       /* left edge of the screen in the world */
    u32 frame;          /* frame counter */
    Player player;
    Enemy enemies[MAX_ENEMIES];
    int num_enemies;
    Level level;
    int level_index;    /* current entry in g_levels */
    u8  sky;
    u8  paused;
    u32 pause_tick;
    u32 high_score;
} Game;

#include "input.h"
void game_init(Game *g);                          /* reset everything, go to title */
void game_start_level(Game *g);                   /* load the current level */
void game_update(Game *g, const InputState *in);  /* run one frame of game logic */
void game_render(const Game *g);                  /* draw one frame */

#endif
