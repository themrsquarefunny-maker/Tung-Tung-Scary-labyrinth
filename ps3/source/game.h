#ifndef TUNG_TUNG_PS3_GAME_H
#define TUNG_TUNG_PS3_GAME_H

#include <stdint.h>

#define GAME_MAX_COLS 31
#define GAME_MAX_ROWS 31
#define GAME_MAX_CELLS (GAME_MAX_COLS * GAME_MAX_ROWS)
#define GAME_MAX_KEYS 8
#define GAME_MAX_FUSES 8
#define GAME_MAX_RUSTY 8
#define GAME_MAX_CELLS_ITEMS 8
#define GAME_MAX_SHARDS 24
#define GAME_MAX_DOORS 8
#define GAME_MAX_GENERATORS 3
#define GAME_MAX_LOCKERS 8
#define GAME_MAX_MONSTERS 4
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
    GAME_MONSTER_CHASE
} GameMonsterState;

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
    int crouch_pressed;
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
} GameItem;

typedef struct {
    int tile;
    int locked;
    float progress;
} GameDoor;

typedef struct {
    int tile;
    int powered;
    float progress;
} GameGenerator;

typedef struct {
    int tile;
} GameLocker;

typedef struct {
    float x;
    float y;
    float tx;
    float ty;
    int state;
    int target;
    float alert;
    int moving;
    int dc;
    int dr;
} GameMonster;

typedef struct {
    GameMaze maze;
    uint8_t nav[GAME_MAX_CELLS];
    uint8_t used[GAME_MAX_CELLS];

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
    GameGenerator generators[GAME_MAX_GENERATORS];
    int generator_count;
    int power_count;
    GameLocker lockers[GAME_MAX_LOCKERS];
    int locker_count;
    GameMonster monsters[GAME_MAX_MONSTERS];
    int monster_count;

    float px;
    float py;
    float facing;
    float stamina;
    float battery;
    float invuln;
    float step_noise;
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
    int map_visible;
    int exit_open;
    int caught_count;

    GameMode mode;
    char message[128];
    float message_timer;
    GamePromptType prompt_type;
    int prompt_index;
    float prompt_progress;
    char prompt[96];

    int chase_dist[GAME_MAX_CELLS];
    int path_dist[GAME_MAX_CELLS];
    int bfs_queue[GAME_MAX_CELLS];
    float chase_repath;
    int chase_tile;
} GameState;

/* All state is caller-owned; no allocation is performed during gameplay. */
void game_init(GameState *game, int level, unsigned int seed);
void game_update(GameState *game, float dt, const GameInput *input);
void game_next_level(GameState *game);
void game_restart(GameState *game);

/* Portable helpers also used by the host-side tests. */
int game_tile_open(const GameState *game, int tile, int include_doors);
int game_tile_reachable(const GameState *game, int tile);
int game_distance_to_exit(const GameState *game);

#endif
