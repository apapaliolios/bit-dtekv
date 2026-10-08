/* game.h - shared types and tuning constants for the platformer.
 *
 * COORDINATES
 *   World space is measured in pixels from the top-left corner of the
 *   LEVEL (not the screen). x grows to the right, y grows DOWNWARDS, the
 *   same as on the screen and in VGA memory, so "falling" means y gets
 *   bigger and gravity is a POSITIVE number.
 *   The screen is a 320 px wide window onto the level that starts at world
 *   x = camera_x, so:   screen x = world x - camera_x.
 *   Levels are exactly one screen tall, so screen y = world y.
 *
 * FIXED POINT (the DTEK-V core has no floating-point unit)
 *   Floats would be emulated in software (softfloat.a), which costs tens
 *   of instructions per operation. Instead, positions and velocities are
 *   integers counted in 1/16 pixel units ("subpixels"):
 *       value 16 = 1 pixel,   value 8 = 0.5 pixel,   value 1 = 1/16 pixel.
 *   This gives smooth slow movement with plain integers: a speed of 24
 *   means 24/16 = 1.5 px per frame, so the object moves 1, 2, 1, 2 ...
 *   whole pixels on successive frames, which averages to 1.5.
 *   16 = 2^4 was chosen because multiplying/dividing by a power of two is
 *   a single shift instruction (slli / srai) instead of a mul / div.
 *   Precision 1/16 px is plenty: the smallest speed we use (gravity, 6)
 *   is still resolved, and an s32 holds +-134 million px, far more than a
 *   level (max 2048 px wide).
 */
#ifndef GAME_H
#define GAME_H

#include "hw.h"

/* ---------- fixed point ----------
 * FX(px): pixels -> subpixels. px << 4 = px * 16.
 * PX(fx): subpixels -> whole pixels. fx >> 4 = fx / 16, but with an
 *   arithmetic (sign-keeping) shift, which rounds towards MINUS infinity:
 *   PX(-1) = -1, not 0. That is the right rounding for "which pixel is
 *   this point in", e.g. a point 1/16 px left of x=0 is in pixel -1.
 *   (C's "/" would round -1/16 towards zero, to pixel 0.)
 * The (s32) casts make sure the shift is done on a signed 32-bit value
 * whatever type the argument has.                                       */
#define FX_SHIFT   4                             /* 2^4 = 16 subpixels per pixel */
#define FX_ONE     (1 << FX_SHIFT)               /* one pixel in subpixels = 16  */
#define FX(px)     ((s32)(px) << FX_SHIFT)       /* pixels    -> subpixels       */
#define PX(fx)     ((s32)(fx) >> FX_SHIFT)       /* subpixels -> pixels (floor)  */

/* ---------- world size ----------
 * The world is a grid of 16 x 16 px tiles. 16 is a power of two, so the
 * tile that contains pixel p is p >> 4 (= p / 16) and the left/top pixel
 * of tile t is t << 4 (= t * 16): shifts, no division.
 * 320 / 16 = 20 tiles across and 240 / 16 = 15 tiles down fill the screen
 * exactly, with no partial tile at the bottom.                           */
#define TILE            16                        /* tile size in pixels  */
#define TILE_SHIFT      4                         /* px >> 4 = tile index */
#define VIEW_TILES_X    (SCREEN_W / TILE)         /* 320 / 16 = 20        */
#define VIEW_TILES_Y    (SCREEN_H / TILE)         /* 240 / 16 = 15        */
/* 128 columns = 128 * 16 = 2048 px = 6.4 screens. It sets the size of the
 * tile array in Level: 15 rows * 128 columns * 1 byte = 1920 bytes.     */
#define LEVEL_MAX_W     128
#define LEVEL_H         VIEW_TILES_Y              /* levels are one screen tall (15 rows) */
#define HUD_HEIGHT      16                        /* tile row 0 (y 0..15) holds the HUD text */

/* ---------- physics (all values per frame, in subpixels) ----------
 * The game runs at 60 frames per second, so a speed of v subpixels per
 * frame = v / 16 px per frame = v * 60 / 16 px per second.
 * Gravity is an acceleration: it is ADDED to the vertical speed vy once
 * per frame (units: subpixels per frame, per frame).
 *
 * Jump height. A jump starts with vy = JUMP_VEL (upwards = negative) and
 * gravity g is added every frame until vy reaches 0 at the top. The
 * distance covered is the sum v + (v - g) + (v - 2g) + ... which is
 * about v^2 / (2g) (the same formula as h = v^2 / 2g in physics):
 *     tap jump  (g = GRAVITY = 6)     : 96 * 96 / 12 =  768 subpx = 48 px = 3 tiles
 *     held jump (g = GRAVITY_HELD = 3): 96 * 96 / 6  = 1536 subpx = 96 px = 6 tiles
 * Time in the air for a tap jump: 96 / 6 = 16 frames up + 16 down = 32
 * frames (0.53 s); a held jump: 96 / 3 = 32 frames up + ~24 down.
 * These numbers were chosen so the basic jump clears a 3-tile obstacle,
 * which is what the level design in levels.c assumes.
 *
 * Tunnelling: collision only checks the tiles at the hitbox's new edge
 * (physics.c). If something moved a whole tile (16 px = 256 subpx) or
 * more in one frame it could skip over a floor tile completely. MAX_FALL
 * = 96 (6 px per frame) keeps every speed well under one tile.          */
#define GRAVITY          6      /* 6/16 = 0.375 px/frame^2                    */
#define GRAVITY_HELD     3      /* half gravity while rising with KEY1 held:
                                   holding the button = twice as high       */
#define JUMP_VEL        (-96)  /* -96/16 = 6 px/frame upwards (360 px/s)     */
#define MAX_FALL         96    /* terminal fall speed 6 px/frame, < 16 px tile */
#define WALK_ACCEL       2      /* vx change per frame while walking:
                                   0 -> MAX_WALK in 20/2 = 10 frames (0.17 s) */
#define RUN_ACCEL        3      /* while running: 0 -> MAX_RUN in ~11 frames  */
#define FRICTION         2      /* vx removed per frame with no input:
                                   MAX_WALK -> 0 in 10 frames                */
#define MAX_WALK         20     /* 20/16 = 1.25 px/frame = 75 px/s           */
#define MAX_RUN          32     /* 32/16 = 2 px/frame = 120 px/s             */
#define STOMP_BOUNCE    (-64)  /* upward speed after stomping an enemy:
                                   64*64/12 = 341 subpx = ~21 px hop         */
#define ENEMY_SPEED      8      /* 8/16 = 0.5 px/frame = 30 px/s             */
#define INVULN_FRAMES    90     /* 90 frames / 60 fps = 1.5 s safe time after a
                                   hit. Not used yet: every hit costs a life */

/* ---------- rules ---------- */
#define START_LIVES      5      /* lives at the start of a new game          */
#define LEVEL_TIME       300    /* seconds on the clock per level (5 min)    */
#define SCORE_COIN       100    /* points per coin picked up                 */
#define SCORE_STOMP      200    /* points for the first stomp in a row; it
                                   doubles for each further stomp (game.c)  */
#define SCORE_BONUS      50     /* points for bumping a bonus block          */
#define MAX_ENEMIES      16     /* enemy slots per level; extra 'e' in the
                                   level strings are ignored                */

/* ---------- tiles ----------
 * Every cell of the level grid holds one of these numbers (stored as a u8
 * to keep the grid at 1 byte per cell). T_EMPTY must be 0 so that a
 * zero-filled grid is empty. T_COUNT is not a tile: because enum values
 * count up from 0, it equals the number of tile types and is used to size
 * the per-type tables in level.c.                                        */
typedef enum {
    T_EMPTY = 0,    /* air: nothing to draw, nothing to collide with     */
    T_GROUND,       /* top layer of the ground, with grass       solid   */
    T_DIRT,         /* ground below the top layer                solid   */
    T_STONE,        /* wall / floating platform                  solid   */
    T_BONUS,        /* '?' block: hit from below -> coin, then T_USED    */
    T_USED,         /* emptied bonus block                       solid   */
    T_COIN,         /* collectible, not solid                            */
    T_SPIKE,        /* hazard: touching it kills, not solid              */
    T_POLE,         /* goal pole: touching it = level clear              */
    T_FLAG,         /* goal flag at the top of the pole (also a goal)    */
    T_BUSH,         /* decoration only, drawn with transparency          */
    T_CLOUD,        /* decoration only, drawn with transparency          */
    T_COUNT         /* number of tile types (12), not a real tile        */
} TileType;

/* Tile property flags. Each is a different single bit (1, 2, 4, 8, 16,
 * 32), so several can be combined with | in one byte and tested
 * independently with &, e.g. (flags & TF_SOLID) != 0. level.c assigns
 * them to each tile type; game/physics code only ever asks about flags,
 * never about specific tile types, so adding a new tile type only needs a
 * new line in level.c's table.                                          */
#define TF_SOLID    0x01   /* bit 0: blocks movement (walls, floors, ceilings) */
#define TF_OPAQUE   0x02   /* bit 1: art fills all 16x16 pixels -> can use the
                              fast copy without transparency check (vga.c)   */
#define TF_COLLECT  0x04   /* bit 2: picked up on touch (coins)               */
#define TF_HAZARD   0x08   /* bit 3: kills on touch (spikes)                  */
#define TF_GOAL     0x10   /* bit 4: touching it finishes the level           */
#define TF_BUMP     0x20   /* bit 5: reacts when hit from below (bonus block) */

/* ---------- physics body shared by player and enemies ----------
 * Everything that moves and collides with the map has one of these. The
 * hitbox is an axis-aligned rectangle; its size can be smaller than the
 * 16x16 sprite (see player.c / enemy.c). sizeof(Body) = 28 bytes.       */
typedef struct {
    s32 x, y;           /* top-left corner of the hitbox, SUBPIXELS, world space */
    s32 vx, vy;         /* velocity, subpixels per frame (+x right, +y down)     */
    s16 w, h;           /* hitbox width and height in whole PIXELS               */
    u8  on_ground;      /* 1 = standing on a solid tile (set by collision)       */
    u8  hit_wall;       /* 1 = horizontal movement was blocked this frame        */
    u8  hit_ceiling;    /* 1 = head hit a solid tile while moving up             */
    s16 bump_tx, bump_ty;  /* tile column/row hit from below this frame,
                              -1 if none; game.c uses it for bonus blocks */
} Body;

/* The hero. sizeof(Player) = 36 bytes. */
typedef struct {
    Body body;
    u8  facing_left;    /* 1: draw the sprite mirrored (the art faces right) */
    u8  alive;          /* 1 while playing, 0 after being killed (dying)     */
    u8  anim_frame;     /* 0 or 1: which of the two walk sprites to show     */
    u8  anim_timer;     /* frames since the walk sprite last changed         */
    u16 invuln;         /* frames of invulnerability left (0 = can be hurt);
                           currently always 0, see INVULN_FRAMES             */
} Player;

/* Enemy kinds. Only one exists; EN_TYPE_COUNT keeps room for more. */
typedef enum { EN_BEETLE = 0, EN_TYPE_COUNT } EnemyType;
/* Enemy life cycle: ES_WALK -> (stomped) -> ES_SQUASHED -> (timer runs
 * out) -> ES_INACTIVE. Falling into a pit goes straight to ES_INACTIVE.
 *   INACTIVE = dead / gone, not updated or drawn
 *   WALK     = moving, dangerous to touch
 *   SQUASHED = flat sprite shown for a moment, harmless                 */
typedef enum { ES_INACTIVE = 0, ES_WALK, ES_SQUASHED } EnemyState;

/* One enemy. type and state are stored as u8 instead of the enum types
 * (which are 4 bytes each) to keep the struct small: 32 bytes.         */
typedef struct {
    Body body;
    u8  type;           /* an EnemyType  */
    u8  state;          /* an EnemyState */
    u16 timer;          /* frames left to show the squashed sprite */
} Enemy;

/* The tile map of the current level. The grid is stored row by row:
 * tiles[ty][tx] with ty = row (0 = top) and tx = column (0 = left). The
 * array always has room for LEVEL_MAX_W columns; only the first 'width'
 * are used. sizeof(Level) = 1920 + 4 + 8 = 1932 bytes.                  */
typedef struct {
    u8  tiles[LEVEL_H][LEVEL_MAX_W];   /* one TileType per cell              */
    int width;              /* columns actually used (<= LEVEL_MAX_W)        */
    s32 spawn_x, spawn_y;   /* player start position (top-left), PIXELS      */
} Level;

/* Top-level game states (screens). game.c's game_update() is a switch on
 * this value; see the diagram at the top of game.c.                     */
typedef enum {
    GS_TITLE = 0,       /* title screen, waits for KEY1                      */
    GS_PLAYING,         /* normal gameplay                                   */
    GS_DYING,           /* death animation (1.5 s), then lose a life         */
    GS_LEVEL_CLEAR,     /* goal reached, 3 s message, then next level        */
    GS_GAME_OVER        /* no lives left, 3 s message, then a new game       */
} GameState;

/* The complete game state. Everything that changes during play lives
 * here, so one global instance (in main.c) holds the whole game.
 * sizeof(Game) = 2532 bytes - large, which is why main.c makes it a
 * global instead of a local variable on the stack.                      */
typedef struct {
    GameState state;    /* which screen / phase the game is in               */
    u16 state_timer;    /* frames spent in the current state (reset by set_state) */
    u32 score;
    u16 coins;          /* 0..99; reaching 100 gives a life and restarts at 0 */
    s8  lives;          /* signed so "lives <= 0" is a simple, safe test     */
    u16 time_left;      /* seconds left on the level clock                   */
    u32 clock_tick;     /* value of g_ticks when time_left last counted down */
    s32 camera_x;       /* world x of the screen's left edge, pixels         */
    u32 frame;          /* frames since power-on; drives blinking/animation  */
    Player player;
    Enemy enemies[MAX_ENEMIES];
    int num_enemies;    /* how many entries of enemies[] are in use          */
    Level level;
    int level_index;    /* which entry of g_levels (levels.c) is being played */
    u8  sky;            /* background colour of the current level (RRRGGGBB) */
    u8  paused;         /* 1 while SW8 pauses the game                       */
    u32 pause_tick;     /* g_ticks when the pause started                    */
    u32 high_score;     /* best score since power-on (not saved anywhere)    */
} Game;

/* ---------- game.c ----------
 * input.h is included this late because InputState is only needed by the
 * prototypes below, not by the types above.                            */
#include "input.h"
void game_init(Game *g);                          /* power-on: reset everything, show title */
void game_start_level(Game *g);                   /* (re)load level g->level_index          */
void game_update(Game *g, const InputState *in);  /* one frame of game logic                */
void game_render(const Game *g);                  /* draw one frame into the back buffer    */

#endif

