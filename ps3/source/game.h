#ifndef TUNG_TUNG_PS3_GAME_H
#define TUNG_TUNG_PS3_GAME_H

#include <stdint.h>

/* The web game grows from 17x17 to 41x41. Keep the same fixed limits on PS3. */
#define GAME_MAX_COLS 41
#define GAME_MAX_ROWS 41
#define GAME_MAX_CELLS (GAME_MAX_COLS * GAME_MAX_ROWS)
#define GAME_MAX_KEYS 9
#define GAME_MAX_FUSES 4
#define GAME_MAX_RUSTY 4
#define GAME_MAX_CELLS_ITEMS 12
#define GAME_MAX_SHARDS 28
#define GAME_MAX_DOORS 4
#define GAME_MAX_GENERATORS 3
#define GAME_MAX_LOCKERS 10
#define GAME_MAX_NOISES 26
#define GAME_MAX_LAMPS 30
#define GAME_MAX_DECALS 64
#define GAME_MAX_MONSTERS 4
#define GAME_MAX_RINGS 24
#define GAME_MAX_PARTICLES 240
#define GAME_MAX_LEVEL 10

typedef enum {
    GAME_PLAYING = 0,
    GAME_PAUSED,
    GAME_LEVEL_COMPLETE,
    GAME_OVER,
    GAME_WON
} GameMode;

typedef enum {
    GAME_PROMPT_NONE = 0,
    GAME_PROMPT_DOOR,
    GAME_PROMPT_GENERATOR,
    GAME_PROMPT_LOCKER
} GamePromptType;

typedef enum {
    GAME_MONSTER_PATROL = 0,
    GAME_MONSTER_INVESTIGATE,
    GAME_MONSTER_CHASE,
    GAME_MONSTER_SEARCH
} GameMonsterState;

typedef enum {
    GAME_NOISE_CANS = 0,
    GAME_NOISE_GLASS,
    GAME_NOISE_PLANKS
} GameNoiseKind;

typedef struct {
    float move_x;
    float move_y;
    float aim_x;
    float aim_y;
    int sprint;
    int crouch_held;
    int interact_held;
    int interact_pressed;
    int light_pressed;
    int map_pressed;
    int pause_pressed;
} GameInput;

typedef struct {
    int cols;
    int rows;
    uint8_t walls[GAME_MAX_CELLS];
    int start;
    int exit;
} GameMaze;

typedef struct {
    int tile;
    int taken;
    float x;
    float y;
} GameItem;

typedef struct {
    int tile;
    int locked;
    int horizontal;
    float x;
    float y;
    float open_amt;
    float rattle;
} GameDoor;

typedef struct {
    int tile;
    int powered;
    float x;
    float y;
    float spin;
    float noise_t;
    float spark_t;
    float start_flash;
} GameGenerator;

typedef struct {
    int tile;
    int dir;
    float x;
    float y;
    float rattle;
} GameLocker;

typedef struct {
    int tile;
    int kind;
    float x;
    float y;
    float cool;
    float shake;
    int sprung;
} GameNoiseObject;

typedef struct {
    int tile;
    int gen;
    float x;
    float y;
    float phase;
    float intensity;
} GameLamp;

typedef struct {
    float x;
    float y;
    float r;
    float rot;
} GameDecal;

typedef struct {
    float x;
    float y;
    float tx;
    float ty;
    float speed;
    int moving;
    int dc;
    int dr;
    int state;
    int goal;
    int last_known;
    float alert_t;
    float search_t;
    float pause_t;
    int sees;
    int saw_hide;
    float alert_flash;
    int chasing;
    float stunned;
    float knock_t;
    float phase;
    int variant;
} GameMonster;

typedef struct {
    float x;
    float y;
    float r;
    float max;
    float life;
    float max_life;
    float strength;
} GameRing;

typedef struct {
    float x;
    float y;
    float vx;
    float vy;
    float life;
    float max_life;
    float size;
    uint32_t color;
} GameParticle;

typedef struct {
    int size;
    int monsters;
    int keys;
    int shards;
    int doors;
    int generators;
    int fuses;
    int cells;
    int lockers;
    int noises;
    int lamps;
    float monster_speed;
    float hearing;
    float sight;
    float flash_range;
    float braid;
    float par_time;
    float flicker_chance;
    float event_every;
    float battery_drain;
} GameConfig;

typedef struct {
    GameConfig cfg;
    GameMaze maze;
    uint8_t nav[GAME_MAX_CELLS];
    uint8_t used[GAME_MAX_CELLS];
    int start_dist[GAME_MAX_CELLS];
    int max_dist;
    int open_tiles[GAME_MAX_CELLS];
    int open_count;
    int far_tiles[GAME_MAX_CELLS];
    int far_count;

    GameItem keys[GAME_MAX_KEYS];
    GameItem fuses[GAME_MAX_FUSES];
    GameItem rusty[GAME_MAX_RUSTY];
    GameItem cells[GAME_MAX_CELLS_ITEMS];
    GameItem shards[GAME_MAX_SHARDS];
    int keys_total;
    int keys_collected;
    int fuses_total;
    int fuses_held;
    int rusty_total;
    int rusty_keys;
    int cells_total;
    int shards_total;

    GameDoor doors[GAME_MAX_DOORS];
    int door_count;
    int doors_opened;
    GameGenerator generators[GAME_MAX_GENERATORS];
    int generator_count;
    int power_count;
    GameLocker lockers[GAME_MAX_LOCKERS];
    int locker_count;
    GameNoiseObject noise_objects[GAME_MAX_NOISES];
    int noise_count;
    GameLamp lamps[GAME_MAX_LAMPS];
    int lamp_count;
    GameDecal decals[GAME_MAX_DECALS];
    int decal_count;
    GameMonster monsters[GAME_MAX_MONSTERS];
    int monster_count;
    GameRing rings[GAME_MAX_RINGS];
    int ring_count;
    GameParticle particles[GAME_MAX_PARTICLES];
    int particle_count;

    float px;
    float py;
    float facing;
    float exit_x;
    float exit_y;
    float start_x;
    float start_y;
    float stamina;
    float battery;
    float invuln;
    float step_noise;
    float breath_t;
    float player_lit;
    int exhausted;
    int sprinting;
    float time;
    int lives;
    int score;
    int level;
    int light_on;
    int crouching;
    int hidden;
    int hide_index;
    int hide_witnessed;
    int map_visible;
    int exit_open;
    int caught_count;
    float danger;
    int spotted;
    float noise_level;
    float blackout;
    float surge;
    float shake;

    GameMode mode;
    char name[32];
    char message[160];
    float message_timer;
    int message_id;
    char event[160];
    float event_timer;
    int event_id;
    float next_event;

    GamePromptType prompt_type;
    int prompt_index;
    int prompt_enabled;
    float prompt_hold;
    float prompt_progress;
    char prompt[128];
    int interact_key;
    float interact_progress;

    int chase_dist[GAME_MAX_CELLS];
    int path_dist[GAME_MAX_CELLS];
    int bfs_queue[GAME_MAX_CELLS];
    float chase_repath;
    int chase_tile;
    float dist_timer;
    float heart_t;
} GameState;

/* All state is caller-owned; no allocation is performed during gameplay. */
void game_init(GameState *game, int level, unsigned int seed);
void game_update(GameState *game, float dt, const GameInput *input);
void game_next_level(GameState *game);
void game_restart(GameState *game);

/* Portable helpers also used by the host-side tests and renderer. */
int game_tile_open(const GameState *game, int tile, int include_doors);
int game_tile_reachable(const GameState *game, int tile);
int game_distance_to_exit(const GameState *game);
float game_tile_x(const GameState *game, int tile);
float game_tile_y(const GameState *game, int tile);

#endif
