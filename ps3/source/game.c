#include "game.h"

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PLAYER_RADIUS 0.26f
#define WALK_SPEED 3.0f
#define SPRINT_MULTIPLIER 1.65f
#define CROUCH_MULTIPLIER 0.48f
#define CATCH_DIST 0.60f
#define PICK_DIST 0.62f
#define EXIT_DIST 0.70f
#define DIR_COUNT 4
#define TAU 6.28318530718f

static const int dirs[DIR_COUNT][2] = {
    {1, 0}, {-1, 0}, {0, 1}, {0, -1}
};

static const char *const level_names[GAME_MAX_LEVEL] = {
    "The Cellar", "Flooded Hallways", "Old Schoolhouse", "The Log Yard",
    "Nursery of Wood", "Sawmill Catacombs", "Hollow Forest", "The Bat Chapel",
    "Rotting Manor", "Tung Tung Throne"
};

static int clamp_int(int value, int low, int high)
{
    return value < low ? low : value > high ? high : value;
}

static float clamp_float(float value, float low, float high)
{
    return value < low ? low : value > high ? high : value;
}

static float random_float(void)
{
    return (float)rand() / ((float)RAND_MAX + 1.0f);
}

static int random_index(int count)
{
    return count > 0 ? rand() % count : 0;
}

static int tile_index(const GameState *game, int col, int row)
{
    return row * game->maze.cols + col;
}

static int tile_col(const GameState *game, int tile)
{
    return tile % game->maze.cols;
}

static int tile_row(const GameState *game, int tile)
{
    return tile / game->maze.cols;
}

float game_tile_x(const GameState *game, int tile)
{
    return (float)tile_col(game, tile) + 0.5f;
}

float game_tile_y(const GameState *game, int tile)
{
    return (float)tile_row(game, tile) + 0.5f;
}

static float tile_distance(const GameState *game, int a, int b)
{
    float dx = (float)(tile_col(game, a) - tile_col(game, b));
    float dy = (float)(tile_row(game, a) - tile_row(game, b));
    return sqrtf(dx * dx + dy * dy);
}

static void shuffle_ints(int *values, int count)
{
    int i;
    for (i = count - 1; i > 0; --i) {
        int j = random_index(i + 1);
        int tmp = values[i];
        values[i] = values[j];
        values[j] = tmp;
    }
}

static void set_message(GameState *game, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    vsnprintf(game->message, sizeof(game->message), format, args);
    va_end(args);
    game->message_timer = 3.0f;
    ++game->message_id;
}

static void set_event(GameState *game, const char *text)
{
    snprintf(game->event, sizeof(game->event), "%s", text);
    game->event_timer = 3.4f;
    ++game->event_id;
}

static float spawn_facing(const GameState *game);

int game_tile_open(const GameState *game, int tile, int include_doors)
{
    if (tile < 0 || tile >= game->maze.cols * game->maze.rows) return 0;
    if (include_doors) return game->maze.walls[tile] == 0;
    return game->nav[tile] == 0;
}

static void bfs_walls(const GameState *game, const uint8_t *walls,
                      const uint8_t *blocked, int from, int *dist, int *queue)
{
    int total = game->maze.cols * game->maze.rows;
    int head = 0;
    int tail = 0;
    int i;
    for (i = 0; i < total; ++i) dist[i] = -1;
    if (from < 0 || from >= total || walls[from] || (blocked && blocked[from])) return;
    dist[from] = 0;
    queue[tail++] = from;
    while (head < tail) {
        int current = queue[head++];
        int col = tile_col(game, current);
        int row = tile_row(game, current);
        int d;
        for (d = 0; d < DIR_COUNT; ++d) {
            int nc = col + dirs[d][0];
            int nr = row + dirs[d][1];
            int next;
            if (nc < 0 || nr < 0 || nc >= game->maze.cols || nr >= game->maze.rows) continue;
            next = tile_index(game, nc, nr);
            if (walls[next] || (blocked && blocked[next]) || dist[next] >= 0) continue;
            dist[next] = dist[current] + 1;
            queue[tail++] = next;
        }
    }
}

static void game_bfs(GameState *game, int from, int *dist, int *queue, int include_doors)
{
    bfs_walls(game, include_doors ? game->maze.walls : game->nav, NULL, from, dist, queue);
}

int game_tile_reachable(const GameState *game, int tile)
{
    int dist[GAME_MAX_CELLS];
    int queue[GAME_MAX_CELLS];
    GameState *mutable_game = (GameState *)game;
    game_bfs(mutable_game, game->maze.start, dist, queue, 0);
    return tile >= 0 && tile < game->maze.cols * game->maze.rows && dist[tile] >= 0;
}

int game_distance_to_exit(const GameState *game)
{
    int dist[GAME_MAX_CELLS];
    int queue[GAME_MAX_CELLS];
    int player_tile = tile_index(game, (int)game->px, (int)game->py);
    GameState *mutable_game = (GameState *)game;
    game_bfs(mutable_game, game->maze.exit, dist, queue, 0);
    return player_tile >= 0 && player_tile < game->maze.cols * game->maze.rows
        ? dist[player_tile] : -1;
}

static void generate_maze(GameState *game, int size, float braid)
{
    uint8_t visited[GAME_MAX_CELLS];
    int stack[GAME_MAX_CELLS];
    int dist[GAME_MAX_CELLS];
    int queue[GAME_MAX_CELLS];
    int sp = 0;
    int i;
    int best = -1;

    game->maze.cols = size;
    game->maze.rows = size;
    memset(game->maze.walls, 1, sizeof(game->maze.walls));
    memset(visited, 0, sizeof(visited));
    game->maze.start = tile_index(game, 1, 1);
    game->maze.walls[game->maze.start] = 0;
    visited[game->maze.start] = 1;
    stack[sp++] = game->maze.start;

    while (sp > 0) {
        int current = stack[sp - 1];
        int col = tile_col(game, current);
        int row = tile_row(game, current);
        int options[DIR_COUNT];
        int between[DIR_COUNT];
        int option_count = 0;
        int d;
        for (d = 0; d < DIR_COUNT; ++d) {
            int nc = col + dirs[d][0] * 2;
            int nr = row + dirs[d][1] * 2;
            int next;
            if (nc < 1 || nr < 1 || nc > size - 2 || nr > size - 2) continue;
            next = tile_index(game, nc, nr);
            if (visited[next]) continue;
            options[option_count] = next;
            between[option_count] = tile_index(game, col + dirs[d][0], row + dirs[d][1]);
            ++option_count;
        }
        if (option_count == 0) {
            --sp;
            continue;
        }
        {
            int pick = random_index(option_count);
            int next = options[pick];
            game->maze.walls[between[pick]] = 0;
            game->maze.walls[next] = 0;
            visited[next] = 1;
            stack[sp++] = next;
        }
    }

    for (i = 1; i < size - 1; ++i) {
        int col;
        for (col = 1; col < size - 1; ++col) {
            int tile = tile_index(game, col, i);
            int horizontal;
            int vertical;
            if (!game->maze.walls[tile]) continue;
            horizontal = !game->maze.walls[tile - 1] && !game->maze.walls[tile + 1];
            vertical = !game->maze.walls[tile - size] && !game->maze.walls[tile + size];
            if (horizontal != vertical && random_float() < braid) game->maze.walls[tile] = 0;
        }
    }

    game_bfs(game, game->maze.start, dist, queue, 1);
    game->maze.exit = game->maze.start;
    for (i = 0; i < size * size; ++i) {
        if (dist[i] > best) {
            best = dist[i];
            game->maze.exit = i;
        }
    }
}

static int open_neighbours(const GameState *game, int tile, int *out)
{
    int count = 0;
    int col = tile_col(game, tile);
    int row = tile_row(game, tile);
    int d;
    for (d = 0; d < DIR_COUNT; ++d) {
        int nc = col + dirs[d][0];
        int nr = row + dirs[d][1];
        if (nc < 0 || nr < 0 || nc >= game->maze.cols || nr >= game->maze.rows) continue;
        if (!game->maze.walls[tile_index(game, nc, nr)]) out[count++] = d;
    }
    return count;
}

/* Same spread/used-tile policy as level.ts: try wide spacing, then relax it. */
static int pick_spread(GameState *game, const int *pool, int pool_count,
                       int count, float min_sep, int *out)
{
    int scratch[GAME_MAX_CELLS];
    int out_count = 0;
    int pass;
    float separations[3];
    separations[0] = min_sep;
    separations[1] = min_sep * 0.55f;
    separations[2] = 0.0f;
    if (count <= 0 || pool_count <= 0) return 0;
    if (count > GAME_MAX_CELLS) count = GAME_MAX_CELLS;

    for (pass = 0; pass < 3 && out_count < count; ++pass) {
        int i;
        memcpy(scratch, pool, (size_t)pool_count * sizeof(int));
        shuffle_ints(scratch, pool_count);
        for (i = 0; i < pool_count && out_count < count; ++i) {
            int tile = scratch[i];
            int j;
            int too_close = 0;
            if (game->used[tile]) continue;
            for (j = 0; j < out_count; ++j) {
                int other = out[j];
                int duplicate = other == tile;
                if (duplicate || (separations[pass] > 0.0f &&
                    tile_distance(game, other, tile) < separations[pass])) {
                    too_close = 1;
                    break;
                }
            }
            if (too_close) continue;
            out[out_count++] = tile;
            game->used[tile] = 1;
        }
    }
    return out_count;
}

static int free_reachable_count(const GameState *game, const int *open, int open_count,
                                const int *reach)
{
    int count = 0;
    int i;
    for (i = 0; i < open_count; ++i) {
        int tile = open[i];
        if (reach[tile] >= 3 && !game->used[tile]) ++count;
    }
    return count;
}

static void set_item(GameState *game, GameItem *item, int tile)
{
    item->tile = tile;
    item->taken = 0;
    item->x = game_tile_x(game, tile);
    item->y = game_tile_y(game, tile);
}

static void build_level(GameState *game)
{
    int open[GAME_MAX_CELLS];
    int candidates[GAME_MAX_CELLS];
    int chosen[GAME_MAX_CELLS];
    int placed[GAME_MAX_CELLS];
    int picked[GAME_MAX_CELLS];
    int pool[GAME_MAX_CELLS];
    int far[GAME_MAX_CELLS];
    int early[GAME_MAX_CELLS];
    int dist[GAME_MAX_CELLS];
    int reach[GAME_MAX_CELLS];
    int queue[GAME_MAX_CELLS];
    uint8_t blocked[GAME_MAX_CELLS];
    uint8_t trial[GAME_MAX_CELLS];
    int open_count = 0;
    int candidate_count = 0;
    int chosen_count = 0;
    int placed_count = 0;
    int pool_count;
    int far_count = 0;
    int i;
    int max_dist = 1;

    generate_maze(game, game->cfg.size, game->cfg.braid);
    bfs_walls(game, game->maze.walls, NULL, game->maze.start, dist, queue);
    memcpy(game->start_dist, dist, (size_t)(game->maze.cols * game->maze.rows) * sizeof(int));
    for (i = 0; i < game->maze.cols * game->maze.rows; ++i) {
        if (dist[i] > max_dist) max_dist = dist[i];
        if (!game->maze.walls[i] && dist[i] >= 0) open[open_count++] = i;
    }
    game->max_dist = max_dist;

    memset(game->used, 0, sizeof(game->used));
    game->used[game->maze.start] = 1;
    game->used[game->maze.exit] = 1;
    memset(blocked, 0, sizeof(blocked));

    for (i = 0; i < open_count; ++i) {
        int tile = open[i];
        int neighbours[4];
        int ncount;
        if (tile == game->maze.start || tile == game->maze.exit) continue;
        if (dist[tile] < 5 || tile_distance(game, tile, game->maze.exit) < 3.0f) continue;
        ncount = open_neighbours(game, tile, neighbours);
        if (ncount != 2) continue;
        if (!((neighbours[0] < 2 && neighbours[1] < 2) ||
              (neighbours[0] >= 2 && neighbours[1] >= 2))) continue;
        candidates[candidate_count++] = tile;
    }
    shuffle_ints(candidates, candidate_count);
    for (i = 0; i < candidate_count && chosen_count < game->cfg.doors; ++i) {
        int tile = candidates[i];
        int j;
        int too_close = 0;
        for (j = 0; j < chosen_count; ++j) {
            if (tile_distance(game, chosen[j], tile) < 7.0f) {
                too_close = 1;
                break;
            }
        }
        if (!too_close) {
            chosen[chosen_count++] = tile;
            blocked[tile] = 1;
        }
    }
    memcpy(placed, chosen, (size_t)chosen_count * sizeof(int));
    placed_count = chosen_count;
    bfs_walls(game, game->maze.walls, blocked, game->maze.start, reach, queue);

    /* Shrink the door set until every rusty key can be in the starting region. */
    while (placed_count > 0 &&
           free_reachable_count(game, open, open_count, reach) < placed_count + 1) {
        int best_pos = -1;
        int best_gain = -1;
        int p;
        for (p = 0; p < placed_count; ++p) {
            int gain = 0;
            int t;
            memcpy(trial, blocked, (size_t)(game->maze.cols * game->maze.rows));
            trial[placed[p]] = 0;
            bfs_walls(game, game->maze.walls, trial, game->maze.start, dist, queue);
            for (t = 0; t < game->maze.cols * game->maze.rows; ++t) {
                if (dist[t] >= 0 && reach[t] < 0) ++gain;
            }
            if (gain > best_gain) {
                best_gain = gain;
                best_pos = p;
            }
        }
        if (best_pos < 0) break;
        blocked[placed[best_pos]] = 0;
        for (i = best_pos; i + 1 < placed_count; ++i) placed[i] = placed[i + 1];
        --placed_count;
        bfs_walls(game, game->maze.walls, blocked, game->maze.start, reach, queue);
    }

    pool_count = 0;
    for (i = 0; i < open_count; ++i) {
        int tile = open[i];
        if (reach[tile] >= 3 && !game->used[tile]) pool[pool_count++] = tile;
    }
    {
        int rusty_count = pick_spread(game, pool, pool_count, placed_count, 4.0f, picked);
        for (i = 0; i < rusty_count; ++i) set_item(game, &game->rusty[i], picked[i]);
        game->rusty_total = rusty_count;
        placed_count = rusty_count;
    }
    memset(blocked, 0, sizeof(blocked));
    for (i = 0; i < placed_count; ++i) {
        blocked[placed[i]] = 1;
        game->used[placed[i]] = 1;
    }
    bfs_walls(game, game->maze.walls, blocked, game->maze.start, reach, queue);

    pool_count = 0;
    for (i = 0; i < open_count; ++i) {
        int tile = open[i];
        if (!game->used[tile]) pool[pool_count++] = tile;
    }
    far_count = 0;
    for (i = 0; i < pool_count; ++i) {
        if (game->start_dist[pool[i]] >= max_dist * 0.22f) far[far_count++] = pool[i];
    }

    game->door_count = placed_count;
    game->generator_count = 0;
    game->keys_total = 0;
    game->fuses_total = 0;
    game->cells_total = 0;
    game->shards_total = 0;
    game->locker_count = 0;
    game->noise_count = 0;
    game->lamp_count = 0;

    for (i = 0; i < placed_count; ++i) {
        int tile = placed[i];
        int neighbours[4];
        int ncount = open_neighbours(game, tile, neighbours);
        GameDoor *door = &game->doors[i];
        door->tile = tile;
        door->locked = 1;
        door->horizontal = ncount > 0 && neighbours[0] < 2;
        door->x = game_tile_x(game, tile);
        door->y = game_tile_y(game, tile);
        door->open_amt = 0.0f;
        door->rattle = 0.0f;
    }

    {
        const int *generator_pool = far_count > 8 ? far : pool;
        int generator_pool_count = far_count > 8 ? far_count : pool_count;
        int count = pick_spread(game, generator_pool, generator_pool_count,
                                game->cfg.generators, 9.0f, picked);
        for (i = 0; i < count; ++i) {
            int tile = picked[i];
            GameGenerator *generator = &game->generators[i];
            generator->tile = tile;
            generator->powered = 0;
            generator->x = game_tile_x(game, tile);
            generator->y = game_tile_y(game, tile);
            generator->spin = 0.0f;
            generator->noise_t = random_float() * 2.0f;
            generator->spark_t = 0.0f;
            generator->start_flash = 0.0f;
        }
        game->generator_count = count;
    }
    {
        const int *key_pool = far_count > 8 ? far : pool;
        int key_pool_count = far_count > 8 ? far_count : pool_count;
        int count = pick_spread(game, key_pool, key_pool_count, game->cfg.keys, 5.0f, picked);
        for (i = 0; i < count; ++i) set_item(game, &game->keys[i], picked[i]);
        game->keys_total = count;
    }

    /* One fuse is guaranteed on the starting side of the locked doors. */
    pool_count = 0;
    for (i = 0; i < open_count; ++i) {
        int tile = open[i];
        if (reach[tile] >= 3 && !game->used[tile]) early[pool_count++] = tile;
    }
    if (pool_count > 0 && game->cfg.fuses > 0) {
        int tile = early[random_index(pool_count)];
        game->used[tile] = 1;
        set_item(game, &game->fuses[0], tile);
        game->fuses_total = 1;
    }
    {
        int remaining = game->cfg.fuses - game->fuses_total;
        int free_count = 0;
        int count;
        /* Rebuild the actual free pool after all prior reservations. */
        for (i = 0; i < open_count; ++i) {
            int tile = open[i];
            if (!game->used[tile]) pool[free_count++] = tile;
        }
        count = pick_spread(game, pool, free_count, remaining, 6.0f, picked);
        for (i = 0; i < count; ++i) set_item(game, &game->fuses[game->fuses_total + i], picked[i]);
        game->fuses_total += count;
    }

    /* Rebuild free after the early fuse reservation. */
    pool_count = 0;
    for (i = 0; i < open_count; ++i) {
        int tile = open[i];
        if (!game->used[tile]) pool[pool_count++] = tile;
    }
    {
        int count = pick_spread(game, pool, pool_count, game->cfg.cells, 5.0f, picked);
        for (i = 0; i < count; ++i) set_item(game, &game->cells[i], picked[i]);
        game->cells_total = count;
    }
    {
        int count = pick_spread(game, pool, pool_count, game->cfg.shards, 2.0f, picked);
        for (i = 0; i < count; ++i) set_item(game, &game->shards[i], picked[i]);
        game->shards_total = count;
    }

    /* Lockers, noise objects and lamps use the same spread rules as the web layout. */
    {
        int locker_pool[GAME_MAX_CELLS];
        int locker_pool_count = 0;
        int count;
        for (i = 0; i < pool_count; ++i) {
            int tile = pool[i];
            int j;
            int clear = 1;
            for (j = 0; j < game->door_count; ++j) {
                if (tile_distance(game, tile, game->doors[j].tile) < 2.2f) clear = 0;
            }
            for (j = 0; j < game->generator_count; ++j) {
                if (tile_distance(game, tile, game->generators[j].tile) < 2.2f) clear = 0;
            }
            if (clear) locker_pool[locker_pool_count++] = tile;
        }
        if (locker_pool_count < game->cfg.lockers) {
            memcpy(locker_pool, pool, (size_t)pool_count * sizeof(int));
            locker_pool_count = pool_count;
        }
        count = pick_spread(game, locker_pool, locker_pool_count, game->cfg.lockers, 6.0f, picked);
        for (i = 0; i < count; ++i) {
            int tile = picked[i];
            int neighbours[4];
            int ncount = open_neighbours(game, tile, neighbours);
            GameLocker *locker = &game->lockers[i];
            locker->tile = tile;
            locker->dir = 3;
            if (ncount < 4) {
                int d;
                for (d = 0; d < DIR_COUNT; ++d) {
                    int nc = tile_col(game, tile) + dirs[d][0];
                    int nr = tile_row(game, tile) + dirs[d][1];
                    if (nc < 0 || nr < 0 || nc >= game->maze.cols || nr >= game->maze.rows ||
                        game->maze.walls[tile_index(game, nc, nr)]) {
                        locker->dir = d;
                        break;
                    }
                }
            }
            locker->x = game_tile_x(game, tile);
            locker->y = game_tile_y(game, tile);
            locker->rattle = 0.0f;
        }
        game->locker_count = count;
    }
    {
        int count = pick_spread(game, pool, pool_count, game->cfg.noises, 2.5f, picked);
        for (i = 0; i < count; ++i) {
            int tile = picked[i];
            GameNoiseObject *noise = &game->noise_objects[i];
            noise->tile = tile;
            noise->kind = i % 3;
            noise->x = game_tile_x(game, tile);
            noise->y = game_tile_y(game, tile);
            noise->cool = 0.0f;
            noise->shake = 0.0f;
            noise->sprung = 0;
        }
        game->noise_count = count;
    }
    {
        int count = pick_spread(game, pool, pool_count, game->cfg.lamps, 3.0f, picked);
        for (i = 0; i < count; ++i) {
            int tile = picked[i];
            int j;
            int best_gen = 0;
            float best_distance = 1000000.0f;
            GameLamp *lamp = &game->lamps[i];
            for (j = 0; j < game->generator_count; ++j) {
                float d = tile_distance(game, tile, game->generators[j].tile);
                if (d < best_distance) {
                    best_distance = d;
                    best_gen = j;
                }
            }
            lamp->tile = tile;
            lamp->gen = best_gen;
            lamp->x = game_tile_x(game, tile);
            lamp->y = game_tile_y(game, tile);
            lamp->phase = random_float() * TAU;
            lamp->intensity = 0.0f;
        }
        game->lamp_count = count;
    }

    /* The original spawns monsters in the far half of the fully reachable maze. */
    game->open_count = 0;
    for (i = 0; i < game->maze.cols * game->maze.rows; ++i) {
        if (!game->maze.walls[i]) game->open_tiles[game->open_count++] = i;
    }
    {
        int spawn_pool[GAME_MAX_CELLS] = {0};
        int spawn_count = 0;
        for (i = 0; i < open_count; ++i) {
            int tile = open[i];
            int is_door = 0;
            int j;
            for (j = 0; j < game->door_count; ++j) if (game->doors[j].tile == tile) is_door = 1;
            if (!is_door && game->start_dist[tile] >= max_dist * 0.5f) spawn_pool[spawn_count++] = tile;
        }
        if (spawn_count < game->cfg.monsters) {
            spawn_count = 0;
            for (i = 0; i < pool_count; ++i) spawn_pool[spawn_count++] = pool[i];
        }
        shuffle_ints(spawn_pool, spawn_count);
        game->far_count = spawn_count < game->cfg.monsters ? spawn_count : game->cfg.monsters;
        for (i = 0; i < game->far_count; ++i) game->far_tiles[i] = spawn_pool[i];
    }

    game->decal_count = 0;
    {
        int decal_count = 26 + game->cfg.keys * 3;
        if (decal_count > GAME_MAX_DECALS) decal_count = GAME_MAX_DECALS;
        for (i = 0; i < decal_count && open_count > 0; ++i) {
            int tile = open[random_index(open_count)];
            GameDecal *decal = &game->decals[i];
            decal->x = (float)tile_col(game, tile) + random_float();
            decal->y = (float)tile_row(game, tile) + random_float();
            decal->r = 10.0f + random_float() * 22.0f;
            decal->rot = random_float() * 3.14159265f;
            ++game->decal_count;
        }
    }

    memcpy(game->nav, game->maze.walls, sizeof(game->nav));
    for (i = 0; i < game->door_count; ++i) game->nav[game->doors[i].tile] = 1;
}

static void place_monster(GameState *game, GameMonster *monster, int away, int index)
{
    int far[GAME_MAX_CELLS];
    int far_count = 0;
    int *pool = game->far_tiles;
    int pool_count = game->far_count;
    int tile;
    int i;

    if (away) {
        for (i = 0; i < game->open_count; ++i) {
            int candidate = game->open_tiles[i];
            float dx;
            float dy;
            if (game->nav[candidate]) continue;
            dx = game_tile_x(game, candidate) - game->px;
            dy = game_tile_y(game, candidate) - game->py;
            if (dx * dx + dy * dy > 81.0f) far[far_count++] = candidate;
        }
        if (far_count > 0) {
            pool = far;
            pool_count = far_count;
        }
    } else if (pool_count > index) {
        pool = game->far_tiles + index;
        pool_count = 1;
    }
    if (pool_count <= 0) {
        pool = game->open_tiles;
        pool_count = game->open_count;
    }
    tile = pool_count > 0 ? pool[random_index(pool_count)] : game->maze.start;
    monster->x = game_tile_x(game, tile);
    monster->y = game_tile_y(game, tile);
    monster->tx = monster->x;
    monster->ty = monster->y;
    monster->moving = 0;
    monster->dc = 0;
    monster->dr = 0;
    monster->state = GAME_MONSTER_PATROL;
    monster->chasing = 0;
    monster->sees = 0;
    monster->saw_hide = 0;
    monster->alert_t = 0.0f;
    monster->search_t = 0.0f;
    monster->goal = -1;
    monster->last_known = -1;
}

void game_init(GameState *game, int level, unsigned int seed)
{
    int L;
    int i;
    memset(game, 0, sizeof(*game));
    game->level = clamp_int(level, 1, GAME_MAX_LEVEL);
    L = game->level - 1;
    game->cfg.size = 17 + L * 4;
    if (game->cfg.size > 41) game->cfg.size = 41;
    game->cfg.monsters = 1 + L / 2;
    if (game->cfg.monsters > 4) game->cfg.monsters = 4;
    game->cfg.monster_speed = 1.95f + L * 0.20f;
    if (game->cfg.monster_speed > 3.85f) game->cfg.monster_speed = 3.85f;
    game->cfg.hearing = 7.0f + L * 1.2f;
    if (game->cfg.hearing > 16.0f) game->cfg.hearing = 16.0f;
    game->cfg.sight = 5.5f + L * 0.45f;
    if (game->cfg.sight > 10.0f) game->cfg.sight = 10.0f;
    game->cfg.flash_range = 3.9f - L * 0.16f;
    if (game->cfg.flash_range < 2.1f) game->cfg.flash_range = 2.1f;
    game->cfg.keys = 2 + game->level;
    if (game->cfg.keys > 9) game->cfg.keys = 9;
    game->cfg.shards = 8 + game->level * 2;
    game->cfg.braid = 0.06f + L * 0.03f;
    if (game->cfg.braid > 0.35f) game->cfg.braid = 0.35f;
    game->cfg.par_time = 240.0f - L * 9.0f;
    if (game->cfg.par_time < 150.0f) game->cfg.par_time = 150.0f;
    game->cfg.flicker_chance = game->level >= 3 ?
        (0.08f + L * 0.03f > 0.35f ? 0.35f : 0.08f + L * 0.03f) : 0.02f;
    game->cfg.doors = 1 + L / 2;
    if (game->cfg.doors > 4) game->cfg.doors = 4;
    game->cfg.generators = 1 + L / 3;
    if (game->cfg.generators > 3) game->cfg.generators = 3;
    game->cfg.fuses = game->cfg.generators + 1;
    game->cfg.cells = 4 + (int)(game->level * 0.8f);
    game->cfg.lockers = 4 + L / 2;
    if (game->cfg.lockers > 10) game->cfg.lockers = 10;
    game->cfg.noises = 7 + game->level * 2;
    if (game->cfg.noises > 26) game->cfg.noises = 26;
    game->cfg.lamps = 10 + game->level * 2;
    if (game->cfg.lamps > 30) game->cfg.lamps = 30;
    game->cfg.event_every = 30.0f - L * 1.6f;
    if (game->cfg.event_every < 14.0f) game->cfg.event_every = 14.0f;
    game->cfg.battery_drain = 2.5f;

    srand(seed);
    snprintf(game->name, sizeof(game->name), "%s", level_names[game->level - 1]);
    game->lives = 3;
    game->stamina = 100.0f;
    game->battery = 100.0f;
    game->light_on = 1;
    game->mode = GAME_PLAYING;
    build_level(game);

    game->exit_x = game_tile_x(game, game->maze.exit);
    game->exit_y = game_tile_y(game, game->maze.exit);
    game->start_x = game_tile_x(game, game->maze.start);
    game->start_y = game_tile_y(game, game->maze.start);
    game->px = game->start_x;
    game->py = game->start_y;
    game->facing = spawn_facing(game);
    game->chase_tile = game->maze.start;
    game->chase_repath = 0.0f;
    game->next_event = game->cfg.event_every * (0.6f + random_float() * 0.5f);

    game->monster_count = 0;
    for (i = 0; i < game->cfg.monsters; ++i) {
        GameMonster *monster = &game->monsters[i];
        place_monster(game, monster, 0, i);
        monster->speed = game->cfg.monster_speed * (0.94f + random_float() * 0.12f);
        monster->pause_t = 0.0f;
        monster->alert_flash = 0.0f;
        monster->stunned = 0.0f;
        monster->knock_t = 0.0f;
        monster->phase = random_float() * TAU;
        monster->variant = i % 2;
        ++game->monster_count;
    }
    {
        char initial_name[32];
        int j;
        snprintf(initial_name, sizeof(initial_name), "%s", game->name);
        for (j = 0; initial_name[j] != '\0'; ++j)
            initial_name[j] = (char)toupper((unsigned char)initial_name[j]);
        set_message(game, "LEVEL %d: %s - %d KEYS, %d GENERATOR%s", game->level,
                    initial_name, game->keys_total, game->generator_count,
                    game->generator_count == 1 ? "" : "S");
    }
    game->message_timer = 4.5f;
}

static float angle_diff(float a, float b)
{
    float d = fmodf(a - b, TAU);
    if (d > 3.14159265f) d -= TAU;
    if (d < -3.14159265f) d += TAU;
    return d;
}

static int tile_of(const GameState *game, float x, float y)
{
    int col = (int)floorf(x);
    int row = (int)floorf(y);
    if (col < 0) col = 0;
    if (row < 0) row = 0;
    if (col >= game->maze.cols) col = game->maze.cols - 1;
    if (row >= game->maze.rows) row = game->maze.rows - 1;
    return tile_index(game, col, row);
}

static float spawn_facing(const GameState *game)
{
    int c = (int)game->start_x;
    int r = (int)game->start_y;
    int best_dir = 0;
    int best_run = -1;
    int d;
    for (d = 0; d < DIR_COUNT; ++d) {
        int run = 0;
        while (run < 12) {
            int nc = c + dirs[d][0] * (run + 1);
            int nr = r + dirs[d][1] * (run + 1);
            if (nc < 0 || nr < 0 || nc >= game->maze.cols || nr >= game->maze.rows ||
                game->nav[tile_index(game, nc, nr)]) break;
            ++run;
        }
        if (run > best_run) {
            best_run = run;
            best_dir = d;
        }
    }
    return atan2f((float)dirs[best_dir][1], (float)dirs[best_dir][0]);
}

static int line_of_sight(const GameState *game, float x0, float y0, float x1, float y1)
{
    float dx = x1 - x0;
    float dy = y1 - y0;
    float distance = sqrtf(dx * dx + dy * dy);
    int steps = (int)ceilf(distance / 0.14f);
    int i;
    if (steps <= 1) return 1;
    for (i = 1; i < steps; ++i) {
        float t = (float)i / (float)steps;
        int col = (int)floorf(x0 + dx * t);
        int row = (int)floorf(y0 + dy * t);
        if (col < 0 || row < 0 || col >= game->maze.cols || row >= game->maze.rows) return 0;
        if (game->nav[tile_index(game, col, row)]) return 0;
    }
    return 1;
}

static int blocked(const GameState *game, float x, float y)
{
    int c0 = (int)floorf(x - PLAYER_RADIUS);
    int c1 = (int)floorf(x + PLAYER_RADIUS - 0.0001f);
    int r0 = (int)floorf(y - PLAYER_RADIUS);
    int r1 = (int)floorf(y + PLAYER_RADIUS - 0.0001f);
    int row;
    int col;
    for (row = r0; row <= r1; ++row) {
        for (col = c0; col <= c1; ++col) {
            if (col < 0 || row < 0 || col >= game->maze.cols || row >= game->maze.rows) return 1;
            if (game->nav[tile_index(game, col, row)]) return 1;
        }
    }
    return 0;
}

static void move_axis(GameState *game, float dx, float dy)
{
    float nx = game->px + dx;
    float ny = game->py + dy;
    if (!blocked(game, nx, ny)) {
        game->px = nx;
        game->py = ny;
    }
}

static void spawn_particles(GameState *game, float x, float y, int count,
                            uint32_t color, float speed)
{
    int i;
    for (i = 0; i < count; ++i) {
        GameParticle *particle;
        float angle;
        float velocity;
        float life;
        if (game->particle_count >= GAME_MAX_PARTICLES) break;
        particle = &game->particles[game->particle_count++];
        angle = random_float() * TAU;
        velocity = speed * (0.3f + random_float() * 0.7f);
        life = 0.4f + random_float() * 0.7f;
        particle->x = x;
        particle->y = y;
        particle->vx = cosf(angle) * velocity;
        particle->vy = sinf(angle) * velocity;
        particle->life = life;
        particle->max_life = life;
        particle->size = 1.0f + random_float() * 2.4f;
        particle->color = color;
    }
}

static int nearest_open_tile(GameState *game, float x, float y)
{
    int col = (int)floorf(x);
    int row = (int)floorf(y);
    int d;
    if (col < 0) col = 0;
    if (row < 0) row = 0;
    if (col >= game->maze.cols) col = game->maze.cols - 1;
    if (row >= game->maze.rows) row = game->maze.rows - 1;
    if (!game->nav[tile_index(game, col, row)]) return tile_index(game, col, row);
    for (d = 0; d < DIR_COUNT; ++d) {
        int nc = col + dirs[d][0];
        int nr = row + dirs[d][1];
        if (nc >= 0 && nr >= 0 && nc < game->maze.cols && nr < game->maze.rows &&
            !game->nav[tile_index(game, nc, nr)]) return tile_index(game, nc, nr);
    }
    return tile_of(game, game->px, game->py);
}

static void emit_noise(GameState *game, float x, float y, float radius,
                       float strength, int visual)
{
    int tile = tile_of(game, x, y);
    int i;
    if (visual) {
        if (game->ring_count >= GAME_MAX_RINGS) {
            memmove(game->rings, game->rings + 1, (GAME_MAX_RINGS - 1) * sizeof(GameRing));
            game->ring_count = GAME_MAX_RINGS - 1;
        }
        {
            GameRing *ring = &game->rings[game->ring_count++];
            ring->x = x;
            ring->y = y;
            ring->r = 0.2f;
            ring->max = radius;
            ring->life = 1.0f;
            ring->max_life = 1.0f;
            ring->strength = strength;
        }
    }
    if (game->nav[tile]) tile = nearest_open_tile(game, x, y);
    for (i = 0; i < game->monster_count; ++i) {
        GameMonster *monster = &game->monsters[i];
        float dx = monster->x - x;
        float dy = monster->y - y;
        if (monster->stunned > 0.0f) continue;
        if (dx * dx + dy * dy > radius * radius) continue;
        if (monster->state == GAME_MONSTER_CHASE && monster->alert_t > 1.5f) continue;
        if (strength < 0.3f && random_float() > strength * 2.5f) continue;
        monster->state = GAME_MONSTER_INVESTIGATE;
        monster->goal = tile;
        monster->search_t = 0.0f;
        monster->pause_t = 0.0f;
        monster->moving = 0;
    }
}

static void check_exit_unlock(GameState *game)
{
    if (game->exit_open) return;
    if (game->keys_collected >= game->keys_total && game->power_count >= game->generator_count) {
        game->exit_open = 1;
        game->surge = 1.5f;
        set_message(game, "THE EXIT IS UNSEALED... RUN!");
        game->message_timer = 3.5f;
    }
}

static void trigger_event(GameState *game)
{
    float roll = random_float();
    if (roll < 0.20f) {
        set_event(game, "A SCREAM, FAR BELOW");
        game->shake = fmaxf(game->shake, 0.18f);
    } else if (roll < 0.38f) {
        set_event(game, "THE LIGHTS SURGE AND DIE");
        game->blackout = 0.5f + random_float() * 0.5f;
        game->surge = 1.0f;
    } else if (roll < 0.55f) {
        set_event(game, "WHISPERS IN THE WALLS");
    } else if (roll < 0.72f) {
        int tile;
        float x;
        float y;
        set_event(game, "SOMETHING SLAMMED SHUT");
        game->shake = fmaxf(game->shake, 0.4f);
        if (game->open_count > 0) {
            tile = game->open_tiles[random_index(game->open_count)];
            x = game_tile_x(game, tile);
            y = game_tile_y(game, tile);
            if (hypotf(x - game->px, y - game->py) > 6.0f) emit_noise(game, x, y, 9.0f, 0.9f, 1);
        }
    } else if (roll < 0.86f) {
        float angle = random_float() * TAU;
        set_event(game, "RATS SCATTER ACROSS THE FLOOR");
        spawn_particles(game, game->px + cosf(angle) * 1.5f,
                        game->py + sinf(angle) * 1.5f, 8, 0x6b5a44, 2.6f);
    } else {
        int i;
        set_event(game, "THE BUILDING SETTLES");
        for (i = 0; i < game->monster_count; ++i) {
            if (game->monsters[i].state == GAME_MONSTER_PATROL) game->monsters[i].pause_t = 0.6f;
        }
    }
}

static void update_environment(GameState *game, float dt)
{
    int i;
    float lit = 0.0f;
    for (i = 0; i < game->door_count; ++i) {
        GameDoor *door = &game->doors[i];
        door->rattle = fmaxf(0.0f, door->rattle - dt * 2.0f);
        door->open_amt = door->locked ? fmaxf(0.0f, door->open_amt - dt * 2.0f) :
            fminf(1.0f, door->open_amt + dt * 1.6f);
    }
    for (i = 0; i < game->locker_count; ++i)
        game->lockers[i].rattle = fmaxf(0.0f, game->lockers[i].rattle - dt * 1.5f);
    for (i = 0; i < game->noise_count; ++i) {
        game->noise_objects[i].cool = fmaxf(0.0f, game->noise_objects[i].cool - dt);
        game->noise_objects[i].shake = fmaxf(0.0f, game->noise_objects[i].shake - dt * 1.8f);
    }
    for (i = 0; i < game->lamp_count; ++i) {
        GameLamp *lamp = &game->lamps[i];
        int on = lamp->gen < game->generator_count && game->generators[lamp->gen].powered;
        float flicker = 0.72f + 0.28f * sinf(game->time * 7.0f + lamp->phase) +
            (random_float() < 0.02f ? -0.6f : 0.0f);
        float target = on && game->blackout <= 0.0f ? clamp_float(flicker, 0.0f, 1.0f) : 0.0f;
        lamp->intensity += (target - lamp->intensity) * fminf(1.0f, dt * 8.0f);
        if (lamp->intensity > 0.15f) {
            float d = hypotf(lamp->x - game->px, lamp->y - game->py);
            if (d < 2.4f) lit = fmaxf(lit, (1.0f - d / 2.4f) * lamp->intensity);
        }
    }
    game->player_lit = lit;
    for (i = 0; i < game->generator_count; ++i) {
        GameGenerator *generator = &game->generators[i];
        generator->start_flash = fmaxf(0.0f, generator->start_flash - dt);
        generator->spark_t = fmaxf(0.0f, generator->spark_t - dt);
        if (!generator->powered) continue;
        generator->spin += dt * 9.0f;
        generator->noise_t -= dt;
        if (generator->noise_t <= 0.0f) {
            generator->noise_t = 2.6f;
            emit_noise(game, generator->x, generator->y, 5.5f, 0.4f, 0);
            if (random_float() < 0.5f)
                spawn_particles(game, generator->x, generator->y - 0.2f, 3, 0xffb347, 1.4f);
        }
    }
    game->next_event -= dt;
    if (game->next_event <= 0.0f) {
        game->next_event = game->cfg.event_every * (0.7f + random_float() * 0.7f);
        trigger_event(game);
    }
}

static void check_noise_objects(GameState *game)
{
    int i;
    for (i = 0; i < game->noise_count; ++i) {
        GameNoiseObject *noise = &game->noise_objects[i];
        if (noise->cool > 0.0f || hypotf(noise->x - game->px, noise->y - game->py) > 0.48f) continue;
        if (game->crouching) {
            noise->shake = fmaxf(noise->shake, 0.25f);
            continue;
        }
        noise->cool = 8.0f;
        noise->shake = 1.0f;
        noise->sprung = 1;
        if (noise->kind == GAME_NOISE_GLASS)
            spawn_particles(game, noise->x, noise->y, 16, 0xcfe9ff, 3.2f);
        else if (noise->kind == GAME_NOISE_CANS)
            spawn_particles(game, noise->x, noise->y, 10, 0xb9a06a, 2.4f);
        else
            spawn_particles(game, noise->x, noise->y, 8, 0x8a6a44, 1.8f);
        emit_noise(game, noise->x, noise->y, game->sprinting ? 13.0f : 10.0f, 1.0f, 1);
        game->noise_level = 1.0f;
        game->shake = fmaxf(game->shake, 0.35f);
        set_message(game, "THEY HEARD THAT");
        game->message_timer = 1.8f;
    }
}

static void update_player(GameState *game, float dt, const GameInput *input)
{
    float magnitude;
    float nx;
    float ny;
    float speed;
    int moving;
    float old_x = game->px;
    float old_y = game->py;

    game->invuln = fmaxf(0.0f, game->invuln - dt);
    if (input->light_pressed) {
        if (game->hidden) set_message(game, "NOT WHILE YOU ARE HIDING");
        else if (!game->light_on && game->battery < 8.0f) {
            set_message(game, "BATTERY DEAD - LET IT RECHARGE");
            game->message_timer = 2.0f;
        } else game->light_on = !game->light_on;
    }
    game->crouching = input->crouch_held && !game->hidden;
    if (game->light_on && !game->hidden) {
        game->battery = fmaxf(0.0f, game->battery - game->cfg.battery_drain * dt);
        if (game->battery <= 0.0f) {
            game->light_on = 0;
            game->blackout = fmaxf(game->blackout, 0.25f);
            set_message(game, "THE LIGHT DIED");
            game->message_timer = 2.4f;
        }
    } else {
        float rate = (game->hidden ? 3.4f : 1.7f) * (game->crouching ? 1.25f : 1.0f);
        game->battery = fminf(100.0f, game->battery + rate * dt);
    }

    magnitude = hypotf(input->move_x, input->move_y);
    moving = magnitude > 0.05f && !game->hidden;
    if (magnitude > 1.0f) {
        nx = input->move_x / magnitude;
        ny = input->move_y / magnitude;
    } else {
        nx = input->move_x;
        ny = input->move_y;
    }
    game->sprinting = input->sprint && moving && !game->crouching &&
                      !game->exhausted && game->stamina > 0.0f;
    if (game->sprinting) {
        game->stamina = fmaxf(0.0f, game->stamina - 30.0f * dt);
        if (game->stamina <= 0.0f) game->exhausted = 1;
    } else {
        float regen = (moving ? 10.0f : 22.0f) * (game->hidden ? 2.0f : 1.0f);
        game->stamina = fminf(100.0f, game->stamina + regen * dt);
        if (game->exhausted && game->stamina >= 30.0f) game->exhausted = 0;
    }
    if (game->hidden) {
        game->breath_t -= dt;
        if (game->breath_t <= 0.0f) game->breath_t = 3.2f;
        if (game->hide_index >= 0 && game->hide_index < game->locker_count)
            game->lockers[game->hide_index].rattle =
                fmaxf(game->lockers[game->hide_index].rattle, 0.12f + game->danger * 0.25f);
        return;
    }
    if (!moving) return;

    speed = WALK_SPEED * (game->crouching ? CROUCH_MULTIPLIER :
             game->sprinting ? SPRINT_MULTIPLIER : 1.0f) * fminf(1.0f, magnitude);
    if (input->aim_x * input->aim_x + input->aim_y * input->aim_y > 0.04f)
        game->facing = atan2f(input->aim_y, input->aim_x);
    else {
        float target = atan2f(ny, nx);
        game->facing += angle_diff(target, game->facing) * fminf(1.0f, dt * 14.0f);
    }
    move_axis(game, nx * speed * dt, 0.0f);
    move_axis(game, 0.0f, ny * speed * dt);
    if (hypotf(game->px - old_x, game->py - old_y) > 0.0005f) {
        game->step_noise -= dt;
        if (game->step_noise <= 0.0f) {
            if (game->crouching) {
                game->step_noise = 1.1f;
                emit_noise(game, game->px, game->py, 1.4f, 0.12f, 0);
            } else if (game->sprinting) {
                game->step_noise = 0.42f;
                emit_noise(game, game->px, game->py, 7.5f, 0.8f, 1);
                game->noise_level = fmaxf(game->noise_level, 0.8f);
            } else {
                game->step_noise = 0.75f;
                emit_noise(game, game->px, game->py, 3.4f, 0.35f, 0);
                game->noise_level = fmaxf(game->noise_level, 0.35f);
            }
        }
        check_noise_objects(game);
    }
}

static int monster_can_see(const GameState *game, const GameMonster *monster)
{
    float dx;
    float dy;
    float distance;
    float range;
    if (game->hidden || game->invuln > 0.0f) return 0;
    dx = game->px - monster->x;
    dy = game->py - monster->y;
    distance = sqrtf(dx * dx + dy * dy);
    range = game->cfg.sight;
    if (game->light_on) range *= 1.5f;
    if (game->player_lit > 0.2f) range *= 1.25f;
    if (game->crouching) range *= 0.7f;
    if (game->sprinting) range *= 1.1f;
    if (distance > range || !line_of_sight(game, monster->x, monster->y, game->px, game->py)) return 0;
    if (distance < 2.0f) return 1;
    if (game->light_on && distance < range * 0.7f) return 1;
    if (monster->dc == 0 && monster->dr == 0) return distance < 3.0f;
    return fabsf(angle_diff(atan2f(dy, dx), atan2f((float)monster->dr, (float)monster->dc))) < 1.15f;
}

static void begin_search(GameState *game, GameMonster *monster, float seconds)
{
    (void)game;
    monster->state = GAME_MONSTER_SEARCH;
    monster->search_t = seconds;
    monster->goal = -1;
    monster->pause_t = 0.5f;
    if (monster->last_known < 0) monster->last_known = tile_of(game, monster->x, monster->y);
}

static void step_monster(GameMonster *monster, int dc, int dr, int c, int r)
{
    monster->dc = dc;
    monster->dr = dr;
    monster->tx = (float)c + (float)dc + 0.5f;
    monster->ty = (float)r + (float)dr + 0.5f;
    monster->moving = 1;
}

static int step_toward(GameState *game, GameMonster *monster, const int *field,
                       int here, int c, int r)
{
    int best = field[here];
    int pick = -1;
    int d;
    if (best < 0) return 0;
    for (d = 0; d < DIR_COUNT; ++d) {
        int nc = c + dirs[d][0];
        int nr = r + dirs[d][1];
        int next;
        if (nc < 0 || nr < 0 || nc >= game->maze.cols || nr >= game->maze.rows) continue;
        next = tile_index(game, nc, nr);
        if (game->nav[next] || field[next] < 0) continue;
        if (field[next] < best) {
            best = field[next];
            pick = d;
        }
    }
    if (pick < 0) return 0;
    step_monster(monster, dirs[pick][0], dirs[pick][1], c, r);
    return 1;
}

static void decide_monster(GameState *game, GameMonster *monster)
{
    int here = tile_of(game, monster->x, monster->y);
    int c = tile_col(game, here);
    int r = tile_row(game, here);
    int d;

    if (monster->state == GAME_MONSTER_CHASE) {
        int target = monster->sees ? tile_of(game, game->px, game->py) : monster->last_known;
        if (target < 0) {
            begin_search(game, monster, 6.0f);
            return;
        }
        if (here == target) {
            if (monster->sees) {
                monster->tx = game->px;
                monster->ty = game->py;
                monster->moving = 1;
            } else begin_search(game, monster, 8.0f);
            return;
        }
        if (!monster->sees) game_bfs(game, target, game->path_dist, game->bfs_queue, 0);
        if (!step_toward(game, monster, monster->sees ? game->chase_dist : game->path_dist, here, c, r))
            begin_search(game, monster, 6.0f);
        return;
    }
    if (monster->state == GAME_MONSTER_INVESTIGATE) {
        if (monster->goal < 0) {
            monster->state = GAME_MONSTER_PATROL;
            return;
        }
        if (here == monster->goal) {
            monster->last_known = monster->goal;
            begin_search(game, monster, 5.0f);
            return;
        }
        game_bfs(game, monster->goal, game->path_dist, game->bfs_queue, 0);
        if (game->path_dist[here] < 0 ||
            !step_toward(game, monster, game->path_dist, here, c, r)) {
            monster->state = GAME_MONSTER_PATROL;
            monster->goal = -1;
        }
        return;
    }
    if (monster->state == GAME_MONSTER_SEARCH) {
        if (monster->goal < 0 || here == monster->goal) {
            int anchor = monster->last_known >= 0 ? monster->last_known : here;
            int options[GAME_MAX_CELLS];
            int option_count = 0;
            int i;
            game_bfs(game, anchor, game->path_dist, game->bfs_queue, 0);
            for (i = 0; i < game->open_count; ++i) {
                int tile = game->open_tiles[i];
                if (!game->nav[tile] && game->path_dist[tile] >= 2 && game->path_dist[tile] <= 6)
                    options[option_count++] = tile;
            }
            if (option_count == 0) {
                monster->state = GAME_MONSTER_PATROL;
                return;
            }
            monster->goal = options[random_index(option_count)];
            if (here == monster->goal) {
                monster->pause_t = 0.8f;
                monster->goal = -1;
                return;
            }
            monster->pause_t = 0.35f + random_float() * 0.6f;
        }
        game_bfs(game, monster->goal, game->path_dist, game->bfs_queue, 0);
        if (game->path_dist[here] < 0 ||
            !step_toward(game, monster, game->path_dist, here, c, r)) monster->goal = -1;
        return;
    }

    {
        int options[DIR_COUNT];
        int option_count = 0;
        int pick = -1;
        for (d = 0; d < DIR_COUNT; ++d) {
            int nc = c + dirs[d][0];
            int nr = r + dirs[d][1];
            if (nc < 0 || nr < 0 || nc >= game->maze.cols || nr >= game->maze.rows) continue;
            if (monster->dc == -dirs[d][0] && monster->dr == -dirs[d][1] &&
                (monster->dc != 0 || monster->dr != 0)) continue;
            if (!game->nav[tile_index(game, nc, nr)]) options[option_count++] = d;
        }
        if (option_count == 0) {
            int back_c = c - monster->dc;
            int back_r = r - monster->dr;
            if (back_c >= 0 && back_r >= 0 && back_c < game->maze.cols &&
                back_r < game->maze.rows && !game->nav[tile_index(game, back_c, back_r)]) {
                for (d = 0; d < DIR_COUNT; ++d)
                    if (dirs[d][0] == -monster->dc && dirs[d][1] == -monster->dr)
                        options[option_count++] = d;
            }
        }
        if (option_count == 0) return;
        for (d = 0; d < option_count; ++d) {
            int option = options[d];
            if (dirs[option][0] == monster->dc && dirs[option][1] == monster->dr) {
                pick = d;
                break;
            }
        }
        if (pick < 0 || random_float() < 0.35f) pick = random_index(option_count);
        d = options[pick];
        step_monster(monster, dirs[d][0], dirs[d][1], c, r);
    }
}

static void update_monster(GameState *game, GameMonster *monster, float dt)
{
    monster->alert_flash = fmaxf(0.0f, monster->alert_flash - dt * 1.6f);
    if (monster->stunned > 0.0f) {
        monster->stunned -= dt;
        monster->sees = 0;
        return;
    }
    monster->sees = monster_can_see(game, monster);
    if (monster->sees) {
        if (monster->state != GAME_MONSTER_CHASE) {
            monster->alert_flash = 1.0f;
            set_message(game, "IT SEES YOU");
            game->message_timer = 1.8f;
            game->shake = fmaxf(game->shake, 0.3f);
        }
        monster->state = GAME_MONSTER_CHASE;
        monster->alert_t = 5.5f;
        monster->last_known = tile_of(game, game->px, game->py);
        monster->pause_t = 0.0f;
    } else if (monster->state == GAME_MONSTER_CHASE) {
        monster->alert_t -= dt;
        if (monster->alert_t <= 0.0f) begin_search(game, monster, 9.0f);
    } else if (monster->state == GAME_MONSTER_SEARCH) {
        monster->search_t -= dt;
        if (monster->search_t <= 0.0f) {
            monster->state = GAME_MONSTER_PATROL;
            monster->goal = -1;
        }
    }
    monster->chasing = monster->state == GAME_MONSTER_CHASE;
    monster->phase += dt * (monster->chasing ? 9.0f :
             monster->state == GAME_MONSTER_PATROL ? 3.0f : 5.0f);
    if (monster->pause_t > 0.0f) {
        monster->pause_t -= dt;
        monster->dc = cosf(monster->phase * 1.5f) > 0.0f ? 1 : -1;
        monster->dr = sinf(monster->phase * 1.5f) > 0.0f ? 1 : -1;
        return;
    }
    if (!monster->moving) decide_monster(game, monster);
    if (!monster->moving) return;
    {
        float dx = monster->tx - monster->x;
        float dy = monster->ty - monster->y;
        float distance = hypotf(dx, dy);
        float mult = monster->state == GAME_MONSTER_CHASE ? 1.0f :
                     monster->state == GAME_MONSTER_INVESTIGATE ? 0.85f :
                     monster->state == GAME_MONSTER_SEARCH ? 0.72f : 0.55f;
        float step = monster->speed * mult * dt;
        if (distance <= step || distance < 0.0001f) {
            monster->x = monster->tx;
            monster->y = monster->ty;
            monster->moving = 0;
        } else {
            monster->x += dx / distance * step;
            monster->y += dy / distance * step;
        }
    }
}

static void update_monsters(GameState *game, float dt)
{
    int i;
    int player = tile_of(game, game->px, game->py);
    float min_distance = 1000000.0f;
    int spotted = 0;
    game->dist_timer -= dt;
    if (game->dist_timer <= 0.0f || game->chase_tile != player) {
        game_bfs(game, player, game->chase_dist, game->bfs_queue, 0);
        game->chase_tile = player;
        game->dist_timer = 0.2f;
        game->chase_repath = 0.25f;
    }
    for (i = 0; i < game->monster_count; ++i) {
        GameMonster *monster = &game->monsters[i];
        float distance;
        update_monster(game, monster, dt);
        distance = hypotf(monster->x - game->px, monster->y - game->py);
        if (distance < min_distance) min_distance = distance;
        if (monster->sees && monster->state == GAME_MONSTER_CHASE) spotted = 1;
    }
    game->spotted = spotted;
    {
        float proximity = clamp_float(1.0f - (min_distance - 1.0f) / 10.0f, 0.0f, 1.0f);
        game->danger = fmaxf(proximity, spotted ? 0.85f : game->danger * 0.985f);
    }
}

static void leave_hiding(GameState *game, int forced)
{
    int i;
    if (game->hide_index >= 0 && game->hide_index < game->locker_count)
        game->lockers[game->hide_index].rattle = 0.6f;
    game->hidden = 0;
    game->hide_index = -1;
    game->hide_witnessed = 0;
    for (i = 0; i < game->monster_count; ++i) game->monsters[i].saw_hide = 0;
    if (!forced) game->invuln = fmaxf(game->invuln, 0.4f);
}

static void caught(GameState *game)
{
    int i;
    if (game->hidden) leave_hiding(game, 1);
    --game->lives;
    ++game->caught_count;
    game->shake = 1.0f;
    if (game->lives <= 0) {
        game->lives = 0;
        game->mode = GAME_OVER;
        set_message(game, "GAME OVER - CROSS TO TRY AGAIN");
        return;
    }
    game->px = game->start_x;
    game->py = game->start_y;
    game->facing = spawn_facing(game);
    game->invuln = 2.5f;
    game->blackout = 0.4f;
    game->battery = fmaxf(game->battery, 35.0f);
    game->light_on = 1;
    game->chase_repath = 0.0f;
    game->dist_timer = 0.0f;
    for (i = 0; i < game->monster_count; ++i) {
        GameMonster *monster = &game->monsters[i];
        place_monster(game, monster, 1, 0);
        monster->stunned = 1.4f;
    }
    set_message(game, "IT GOT YOU! %d %s LEFT", game->lives, game->lives == 1 ? "LIFE" : "LIVES");
    game->message_timer = 3.0f;
}

static void check_catch(GameState *game)
{
    int i;
    for (i = 0; i < game->monster_count; ++i) {
        GameMonster *monster = &game->monsters[i];
        float distance;
        if (monster->stunned > 0.0f) continue;
        distance = hypotf(monster->x - game->px, monster->y - game->py);
        if (game->hidden) {
            if (monster->saw_hide && distance < 0.95f) {
                caught(game);
                return;
            }
        } else if (distance < CATCH_DIST) {
            caught(game);
            return;
        }
    }
}

static void consider_interaction(GameState *game, int type, int index, float x, float y,
                                 float range, float bias, int *best_type, int *best_index,
                                 float *best_score)
{
    float distance = hypotf(x - game->px, y - game->py);
    float score;
    if (distance > range) return;
    score = distance - bias;
    if (*best_type == GAME_PROMPT_NONE || score < *best_score) {
        *best_type = type;
        *best_index = index;
        *best_score = score;
    }
}

static void open_door(GameState *game, int index)
{
    GameDoor *door = &game->doors[index];
    if (!door->locked) return;
    door->locked = 0;
    door->rattle = 1.0f;
    --game->rusty_keys;
    ++game->doors_opened;
    game->nav[door->tile] = 0;
    game->score += 120;
    game->chase_repath = 0.0f;
    game->dist_timer = 0.0f;
    emit_noise(game, door->x, door->y, 6.5f, 0.6f, 1);
    spawn_particles(game, door->x, door->y, 10, 0xc88a3a, 2.0f);
    set_message(game, "THE RUSTY LOCK GIVES WAY");
    game->message_timer = 2.2f;
}

static void power_generator(GameState *game, int index)
{
    GameGenerator *generator = &game->generators[index];
    if (generator->powered) return;
    generator->powered = 1;
    generator->start_flash = 1.0f;
    --game->fuses_held;
    ++game->power_count;
    game->score += 250;
    spawn_particles(game, generator->x, generator->y, 22, 0xffd27a, 3.4f);
    emit_noise(game, generator->x, generator->y, 12.0f, 1.0f, 1);
    game->noise_level = 1.0f;
    game->shake = fmaxf(game->shake, 0.45f);
    game->surge = 1.2f;
    set_message(game, "GENERATOR ONLINE - POWER %d/%d. THAT WAS LOUD.",
                game->power_count, game->generator_count);
    game->message_timer = 3.2f;
    check_exit_unlock(game);
}

static void enter_hiding(GameState *game, int index)
{
    GameLocker *locker = &game->lockers[index];
    int i;
    game->hidden = 1;
    game->hide_index = index;
    game->px = locker->x;
    game->py = locker->y;
    game->light_on = 0;
    game->sprinting = 0;
    locker->rattle = 0.6f;
    game->hide_witnessed = 0;
    for (i = 0; i < game->monster_count; ++i) {
        GameMonster *monster = &game->monsters[i];
        float distance;
        if (monster->stunned > 0.0f) continue;
        distance = hypotf(monster->x - locker->x, monster->y - locker->y);
        if (distance < game->cfg.sight * 1.2f &&
            line_of_sight(game, monster->x, monster->y, locker->x, locker->y)) {
            game->hide_witnessed = 1;
            monster->saw_hide = 1;
            monster->state = GAME_MONSTER_INVESTIGATE;
            monster->goal = locker->tile;
            monster->last_known = locker->tile;
            monster->moving = 0;
            monster->alert_flash = 1.0f;
        }
    }
    if (game->hide_witnessed) {
        set_message(game, "IT SAW YOU CLIMB IN!");
        game->message_timer = 2.6f;
        game->shake = fmaxf(game->shake, 0.5f);
    } else {
        set_message(game, "HIDDEN. HOLD STILL.");
        game->message_timer = 2.0f;
    }
}

static void update_interaction(GameState *game, float dt, const GameInput *input)
{
    int best_type = GAME_PROMPT_NONE;
    int best_index = -1;
    float best_score = 1000000.0f;
    int i;

    if (game->hidden) {
        game->prompt_type = GAME_PROMPT_LOCKER;
        game->prompt_index = game->hide_index;
        game->prompt_enabled = 1;
        game->prompt_hold = 0.0f;
        game->prompt_progress = 0.0f;
        snprintf(game->prompt, sizeof(game->prompt), "LEAVE HIDING");
        if (input->interact_pressed) leave_hiding(game, 0);
        return;
    }
    for (i = 0; i < game->door_count; ++i) {
        GameDoor *door = &game->doors[i];
        if (door->locked) consider_interaction(game, GAME_PROMPT_DOOR, i, door->x, door->y,
                                                1.15f, game->rusty_keys > 0 ? 0.4f : 0.0f,
                                                &best_type, &best_index, &best_score);
    }
    for (i = 0; i < game->generator_count; ++i) {
        GameGenerator *generator = &game->generators[i];
        if (!generator->powered) consider_interaction(game, GAME_PROMPT_GENERATOR, i,
                                                generator->x, generator->y, 1.15f,
                                                game->fuses_held > 0 ? 0.4f : 0.0f,
                                                &best_type, &best_index, &best_score);
    }
    for (i = 0; i < game->locker_count; ++i)
        consider_interaction(game, GAME_PROMPT_LOCKER, i, game->lockers[i].x, game->lockers[i].y,
                             0.85f, 0.0f, &best_type, &best_index, &best_score);

    game->prompt_type = best_type;
    game->prompt_index = best_index;
    game->prompt_enabled = 0;
    game->prompt_hold = 0.0f;
    game->prompt_progress = 0.0f;
    if (best_type == GAME_PROMPT_NONE) {
        game->prompt[0] = '\0';
        game->interact_progress = 0.0f;
        game->interact_key = -1;
        return;
    }
    if (best_type == GAME_PROMPT_LOCKER) {
        snprintf(game->prompt, sizeof(game->prompt), "HIDE INSIDE");
        game->prompt_enabled = 1;
        game->interact_progress = 0.0f;
        game->interact_key = -1;
        if (input->interact_pressed) enter_hiding(game, best_index);
        return;
    }
    if (best_type == GAME_PROMPT_DOOR) {
        GameDoor *door = &game->doors[best_index];
        int can = game->rusty_keys > 0;
        int key = 1000 + best_index;
        snprintf(game->prompt, sizeof(game->prompt), "%s",
                 can ? "UNLOCK WITH RUSTY KEY" : "LOCKED - FIND A RUSTY KEY");
        game->prompt_enabled = can;
        game->prompt_hold = 0.9f;
        if (game->interact_key != key) {
            game->interact_key = key;
            game->interact_progress = 0.0f;
        }
        if (input->interact_pressed && !can) {
            door->rattle = 1.0f;
            emit_noise(game, door->x, door->y, 5.0f, 0.5f, 1);
            game->noise_level = fmaxf(game->noise_level, 0.5f);
        }
        if (can && input->interact_held) {
            game->interact_progress += dt / 0.9f;
            door->rattle = fmaxf(door->rattle, 0.4f);
            if (game->interact_progress >= 1.0f) {
                open_door(game, best_index);
                game->interact_progress = 0.0f;
            }
        } else game->interact_progress = fmaxf(0.0f, game->interact_progress - dt * 1.6f);
        game->prompt_progress = clamp_float(game->interact_progress, 0.0f, 1.0f);
        return;
    }
    {
        GameGenerator *generator = &game->generators[best_index];
        int can = game->fuses_held > 0;
        int key = 2000 + best_index;
        snprintf(game->prompt, sizeof(game->prompt), "%s",
                 can ? "INSTALL FUSE" : "GENERATOR - NEED A FUSE");
        game->prompt_enabled = can;
        game->prompt_hold = 1.6f;
        if (game->interact_key != key) {
            game->interact_key = key;
            game->interact_progress = 0.0f;
        }
        if (can && input->interact_held) {
            game->interact_progress += dt / 1.6f;
            generator->spark_t = 0.1f;
            if (game->interact_progress >= 1.0f) {
                power_generator(game, best_index);
                game->interact_progress = 0.0f;
            }
        } else game->interact_progress = fmaxf(0.0f, game->interact_progress - dt * 1.6f);
        game->prompt_progress = clamp_float(game->interact_progress, 0.0f, 1.0f);
    }
}

static void finish_level(GameState *game)
{
    int time_bonus = (int)fmaxf(0.0f, roundf((game->cfg.par_time - game->time) * 10.0f));
    int level_bonus = 300 * game->level;
    int ghost_bonus = game->caught_count == 0 ? 500 : 0;
    game->mode = GAME_LEVEL_COMPLETE;
    game->score += time_bonus + level_bonus + ghost_bonus;
    set_message(game, "LEVEL %d CLEAR - CROSS FOR NEXT LEVEL", game->level);
}

static void update_pickups(GameState *game)
{
    int i;
    for (i = 0; i < game->keys_total; ++i) {
        GameItem *item = &game->keys[i];
        if (!item->taken && hypotf(item->x - game->px, item->y - game->py) <= PICK_DIST) {
            item->taken = 1;
            ++game->keys_collected;
            game->score += 150;
            set_message(game, "KEY FOUND  %d/%d", game->keys_collected, game->keys_total);
            game->message_timer = 2.0f;
            check_exit_unlock(game);
        }
    }
    for (i = 0; i < game->rusty_total; ++i) {
        GameItem *item = &game->rusty[i];
        if (!item->taken && hypotf(item->x - game->px, item->y - game->py) <= PICK_DIST) {
            item->taken = 1;
            ++game->rusty_keys;
            game->score += 100;
            set_message(game, "RUSTY KEY - IT OPENS ONE LOCKED DOOR");
            game->message_timer = 2.4f;
        }
    }
    for (i = 0; i < game->fuses_total; ++i) {
        GameItem *item = &game->fuses[i];
        if (!item->taken && hypotf(item->x - game->px, item->y - game->py) <= PICK_DIST) {
            item->taken = 1;
            ++game->fuses_held;
            game->score += 60;
            set_message(game, "FUSE PICKED UP (%d HELD)", game->fuses_held);
            game->message_timer = 2.0f;
        }
    }
    for (i = 0; i < game->cells_total; ++i) {
        GameItem *item = &game->cells[i];
        if (!item->taken && hypotf(item->x - game->px, item->y - game->py) <= PICK_DIST) {
            item->taken = 1;
            game->battery = fminf(100.0f, game->battery + 45.0f);
            game->score += 40;
            spawn_particles(game, item->x, item->y, 8, 0x8ef0b0, 1.8f);
            set_message(game, "BATTERY CELL +45%");
            game->message_timer = 1.6f;
        }
    }
    for (i = 0; i < game->shards_total; ++i) {
        GameItem *item = &game->shards[i];
        if (!item->taken && hypotf(item->x - game->px, item->y - game->py) <= PICK_DIST) {
            item->taken = 1;
            game->score += 25;
        }
    }
    check_exit_unlock(game);
    if (hypotf(game->exit_x - game->px, game->exit_y - game->py) < EXIT_DIST) {
        if (game->exit_open) finish_level(game);
        else if (game->message_timer <= 0.0f) {
            set_message(game, "SEALED - KEYS %d/%d - POWER %d/%d", game->keys_collected,
                        game->keys_total, game->power_count, game->generator_count);
            game->message_timer = 2.0f;
        }
    }
}

static void update_effects(GameState *game, float dt)
{
    int i;
    for (i = game->ring_count - 1; i >= 0; --i) {
        GameRing *ring = &game->rings[i];
        ring->life -= dt * 0.9f;
        ring->r += (ring->max - ring->r) * fminf(1.0f, dt * 2.4f);
        if (ring->life <= 0.0f) {
            memmove(&game->rings[i], &game->rings[i + 1],
                    (size_t)(game->ring_count - i - 1) * sizeof(GameRing));
            --game->ring_count;
        }
    }
    for (i = game->particle_count - 1; i >= 0; --i) {
        GameParticle *particle = &game->particles[i];
        particle->life -= dt;
        particle->x += particle->vx * dt;
        particle->y += particle->vy * dt;
        particle->vx *= 1.0f - dt * 2.6f;
        particle->vy *= 1.0f - dt * 2.6f;
        if (particle->life <= 0.0f) {
            memmove(&game->particles[i], &game->particles[i + 1],
                    (size_t)(game->particle_count - i - 1) * sizeof(GameParticle));
            --game->particle_count;
        }
    }
}

static void update_playing(GameState *game, float dt, const GameInput *input)
{
    if (game->mode != GAME_PLAYING) return;
    dt = fminf(dt, 0.05f);
    game->time += dt;
    game->message_timer = fmaxf(0.0f, game->message_timer - dt);
    game->event_timer = fmaxf(0.0f, game->event_timer - dt);
    game->shake = fmaxf(0.0f, game->shake - dt * 2.5f);
    game->blackout = fmaxf(0.0f, game->blackout - dt);
    game->surge = fmaxf(0.0f, game->surge - dt);
    game->noise_level = fmaxf(0.0f, game->noise_level - dt * 0.85f);
    if (game->blackout <= 0.0f && random_float() < game->cfg.flicker_chance * dt)
        game->blackout = 0.12f + random_float() * 0.3f;

    update_environment(game, dt);
    update_player(game, dt, input);
    update_monsters(game, dt);
    update_pickups(game);
    update_interaction(game, dt, input);
    update_effects(game, dt);
    if (game->invuln <= 0.0f) check_catch(game);
}

void game_update(GameState *game, float dt, const GameInput *input)
{
    if (!game || !input || dt <= 0.0f) return;
    if (input->pause_pressed) {
        if (game->mode == GAME_PLAYING) {
            game->mode = GAME_PAUSED;
            return;
        }
        if (game->mode == GAME_PAUSED) {
            game->mode = GAME_PLAYING;
            return;
        }
    }
    if (game->mode == GAME_PAUSED) return;
    if (game->mode != GAME_PLAYING) {
        if (input->interact_pressed || input->pause_pressed) {
            if (game->mode == GAME_LEVEL_COMPLETE) game_next_level(game);
            else game_restart(game);
        }
        return;
    }
    if (input->map_pressed) game->map_visible = !game->map_visible;
    update_playing(game, dt, input);
}

void game_next_level(GameState *game)
{
    int score;
    int lives;
    if (game->level >= GAME_MAX_LEVEL) {
        game->mode = GAME_WON;
        set_message(game, "YOU ESCAPED - CROSS TO PLAY AGAIN");
        return;
    }
    score = game->score;
    lives = game->lives;
    game_init(game, game->level + 1, (unsigned int)rand());
    game->score = score;
    game->lives = lives;
}

void game_restart(GameState *game)
{
    game_init(game, 1, (unsigned int)rand());
}
