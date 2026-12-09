// Author: Angelos Papaliolios

/* game.h - shared types and constants used by the whole game (code in game.c) */
#ifndef GAME_H
#define GAME_H

#include "hw.h"

/* fixed point: positions and speeds are in 1/16 pixels since there's no FPU */
#define FX_SHIFT   4                             /* fractional bits */
#define FX_ONE     (1 << FX_SHIFT)               /* one pixel = 16 subpixels */
#define FX(px)     ((s32)(px) << FX_SHIFT)       /* pixels -> subpixels */
#define PX(fx)     ((s32)(fx) >> FX_SHIFT)       /* subpixels -> pixels */

/* world size, the map is a grid of 16x16 tiles */
#define TILE            16                        /* tile size in pixels */
#define TILE_SHIFT      4                         /* px >> 4 gives the tile index */
#define VIEW_TILES_X    (SCREEN_W / TILE)         /* 20 tiles across = 320/16, which is screen width in tiles */
#define VIEW_TILES_Y    (SCREEN_H / TILE)         /* 15 tiles down = 240/16, which is screen height in tiles */
#define LEVEL_MAX_W     128                       /* max level width in tiles */
#define LEVEL_H         VIEW_TILES_Y              /* levels are one screen tall */
#define HUD_HEIGHT      16                        /* top row is used by the HUD */

/* physics tuning (velocities in subpixels per frame) */
#define GRAVITY          6      /* downward velocity added each frame */
#define GRAVITY_HELD     3      /* weaker gravity while rising with jump held */
#define JUMP_VEL        (-96)   /* initial upward jump velocity (6px per frame upward) */
#define MAX_FALL         96     /* maximum downward velocity */
#define WALK_ACCEL       2      /* horizontal acceleration while walking */
#define RUN_ACCEL        3      /* horizontal acceleration while running */
#define FRICTION         2      /* horizontal speed shed per frame | friction once you release controls */
#define MAX_WALK         20     /* maximum walking speed */
#define MAX_RUN          32     /* maximum running speed */
#define STOMP_BOUNCE    (-64)   /* upward velocity after stomping an enemy */
#define ENEMY_SPEED      8      /* enemy walking speed */
#define INVULN_FRAMES    90     /* reserved invulnerability duration in frames | 60frames/sec for 1.5secs of invulnerability */

/* game rules */
#define START_LIVES      5      /* lives at the start of a game */
#define LEVEL_TIME       300    /* seconds per level */
#define SCORE_COIN       100    /* points for collecting a coin */
#define SCORE_STOMP      200    /* stomp points before the combo multiplier */
#define SCORE_BONUS      50     /* points for hitting a bonus block */
#define MAX_ENEMIES      16     /* enemy slots per level */

/* every kind of tile in the map */
typedef enum {
    T_EMPTY = 0,    /* open space */
    T_GROUND,       /* grass-topped ground */
    T_DIRT,         /* ground below the grass */
    T_STONE,        /* solid stone block */
    T_BONUS,        /* block that awards a coin when hit from below */
    T_USED,         /* spent bonus block */
    T_COIN,         /* collectible coin */
    T_SPIKE,        /* spike hazard */
    T_POLE,         /* goal pole */
    T_FLAG,         /* goal flag */
    T_BUSH,         /* decorative bush */
    T_CLOUD,        /* decorative cloud */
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
    u8  on_ground;      /* standing on a solid tile */
    u8  hit_wall;       /* hit a wall during the last movement step */
    u8  hit_ceiling;    /* hit a ceiling during the last movement step */
    s16 bump_tx, bump_ty;  /* tile hit from below this frame, -1 if none */
} Body;

/* the player */
typedef struct {
    Body body;          /* player position, velocity and hitbox */
    u8  facing_left;    /* flip the sprite to face left */
    u8  alive;          /* cleared when the player dies */
    u8  anim_frame;     /* which walk sprite to show */
    u8  anim_timer;     /* frames elapsed on the current walk sprite */
    u16 invuln;         /* remaining frames of protection from enemies */
} Player;

typedef enum {
    EN_BEETLE = 0,      /* walking beetle */
    EN_TYPE_COUNT      /* number of enemy types */
} EnemyType;

typedef enum {
    ES_INACTIVE = 0,    /* removed from play */
    ES_WALK,           /* walking and can hurt the player */
    ES_SQUASHED        /* briefly visible after a stomp */
} EnemyState;

/* one enemy */
typedef struct {
    Body body;          /* enemy position, velocity and hitbox */
    u8  type;           /* enemy kind (EnemyType) */
    u8  state;          /* current behaviour (EnemyState) */
    u16 timer;          /* frames remaining before a squashed enemy disappears */
} Enemy;

/* the tile map of the current level */
typedef struct {
    u8  tiles[LEVEL_H][LEVEL_MAX_W];  /* tile types indexed by row and column */
    int width;              /* columns actually used */
    s32 spawn_x, spawn_y;   /* player start, in pixels */
} Level;

/* which screen the game is on */
typedef enum {
    GS_TITLE = 0,      /* waiting for the start button */
    GS_PLAYING,        /* level in progress */
    GS_DYING,          /* death animation before losing a life */
    GS_LEVEL_CLEAR,    /* showing the level completion screen */
    GS_GAME_OVER       /* showing the game-over screen */
} GameState;

/* everything about the running game, one global copy lives in main.c */
typedef struct {
    GameState state;    /* current game phase */
    u16 state_timer;    /* frames spent in the current state */
    u32 score;          /* total points in the current game */
    u16 coins;          /* coins toward the next extra life */
    s8  lives;          /* remaining lives */
    u16 time_left;      /* seconds left */
    u32 clock_tick;     /* tick baseline for the next countdown second */
    s32 camera_x;       /* world x-coordinate of the screen's left edge in pixels */
    u32 frame;          /* unpaused frame count used for animation */
    Player player;      /* current player data */
    Enemy enemies[MAX_ENEMIES];  /* enemies spawned for the current level */
    int num_enemies;    /* number of populated enemy slots */
    Level level;        /* current level's tile map and spawn point */
    int level_index;    /* current entry in g_levels */
    u8  sky;            /* level background colour */
    u8  paused;         /* set while gameplay is paused */
    u32 pause_tick;     /* timer tick when the pause began */
    u32 high_score;     /* highest score since initialization */
} Game;

#include "input.h"
void game_init(Game *g);                          /* reset everything, go to title */
void game_start_level(Game *g);                   /* load the current level */
void game_update(Game *g, const InputState *in);  /* run one frame of game logic */
void game_render(const Game *g);                  /* draw one frame */

#endif
