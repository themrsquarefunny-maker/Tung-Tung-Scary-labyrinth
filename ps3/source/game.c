#include "game.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PLAYER_RADIUS 0.24f
#define WALK_SPEED 3.0f
#define SPRINT_MULTIPLIER 1.65f
#define CROUCH_MULTIPLIER 0.48f
#define PICKUP_DISTANCE 0.58f
#define EXIT_DISTANCE 0.68f
#define DIR_COUNT 4

static const int dirs[DIR_COUNT][2] = {
    {1, 0}, {-1, 0}, {0, 1}, {0, -1}
};

static int clamp_int(int value, int low, int high)
{
    return value < low ? low : value > high ? high : value;
}

static float clamp_float(float value, float low, float high)
{
    return value < low ? low : value > high ? high : value;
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

static float tile_center_x(const GameState *game, int tile)
{
    return (float)tile_col(game, tile) + 0.5f;
}

static float tile_center_y(const GameState *game, int tile)
{
    return (float)tile_row(game, tile) + 0.5f;
}

static int random_index(int count)
{
    return count > 0 ? rand() % count : 0;
}

static float random_float(void)
{
    return (float)rand() / ((float)RAND_MAX + 1.0f);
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
}

int game_tile_open(const GameState *game, int tile, int include_doors)
{
    if (tile < 0 || tile >= game->maze.cols * game->maze.rows) return 0;
    if (include_doors) return game->maze.walls[tile] == 0;
    return game->nav[tile] == 0;
}

static void bfs(GameState *game, int from, int *dist, int *queue, int include_doors)
{
    int total = game->maze.cols * game->maze.rows;
    int head = 0;
    int tail = 0;
    int i;
    for (i = 0; i < total; ++i) dist[i] = -1;
    if (from < 0 || from >= total || !game_tile_open(game, from, include_doors)) return;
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
            if (!game_tile_open(game, next, include_doors) || dist[next] >= 0) continue;
            dist[next] = dist[current] + 1;
            queue[tail++] = next;
        }
    }
}

int game_tile_reachable(const GameState *game, int tile)
{
    int dist[GAME_MAX_CELLS];
    int queue[GAME_MAX_CELLS];
    GameState *mutable_game = (GameState *)game;
    bfs(mutable_game, game->maze.start, dist, queue, 0);
    return tile >= 0 && tile < game->maze.cols * game->maze.rows && dist[tile] >= 0;
}

int game_distance_to_exit(const GameState *game)
{
    int dist[GAME_MAX_CELLS];
    int queue[GAME_MAX_CELLS];
    int player_tile = tile_index(game, (int)game->px, (int)game->py);
    GameState *mutable_game = (GameState *)game;
    bfs(mutable_game, game->maze.exit, dist, queue, 0);
    return player_tile >= 0 && player_tile < game->maze.cols * game->maze.rows
        ? dist[player_tile] : -1;
}

static void generate_maze(GameState *game, int size)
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

    /* A few loops make chases less predictable without making the maze open. */
    for (i = 1; i < size - 1; ++i) {
        int col;
        for (col = 1; col < size - 1; ++col) {
            int tile = tile_index(game, col, i);
            int horizontal;
            int vertical;
            if (!game->maze.walls[tile]) continue;
            horizontal = !game->maze.walls[tile - 1] && !game->maze.walls[tile + 1];
            vertical = !game->maze.walls[tile - size] && !game->maze.walls[tile + size];
            if (horizontal != vertical && random_float() < 0.04f + game->level * 0.008f) {
                game->maze.walls[tile] = 0;
            }
        }
    }

    bfs(game, game->maze.start, dist, queue, 1);
    game->maze.exit = game->maze.start;
    for (i = 0; i < size * size; ++i) {
        if (dist[i] > best) {
            best = dist[i];
            game->maze.exit = i;
        }
    }
}

static int corridor_tile(const GameState *game, int tile)
{
    int col = tile_col(game, tile);
    int row = tile_row(game, tile);
    int left = col > 0 && !game->maze.walls[tile - 1];
    int right = col + 1 < game->maze.cols && !game->maze.walls[tile + 1];
    int up = row > 0 && !game->maze.walls[tile - game->maze.cols];
    int down = row + 1 < game->maze.rows && !game->maze.walls[tile + game->maze.cols];
    int count = left + right + up + down;
    return count == 2 && ((left && right) || (up && down));
}

static void choose_doors(GameState *game, int desired)
{
    int candidates[GAME_MAX_CELLS];
    int candidate_count = 0;
    int dist[GAME_MAX_CELLS];
    int queue[GAME_MAX_CELLS];
    int i;
    bfs(game, game->maze.start, dist, queue, 1);
    for (i = 0; i < game->maze.cols * game->maze.rows; ++i) {
        if (i == game->maze.start || i == game->maze.exit) continue;
        if (dist[i] < 4 || !corridor_tile(game, i)) continue;
        candidates[candidate_count++] = i;
    }
    shuffle_ints(candidates, candidate_count);
    for (i = 0; i < candidate_count && game->door_count < desired; ++i) {
        int tile = candidates[i];
        int j;
        int reachable = 0;
        int too_close = 0;
        if (game->used[tile]) continue;
        for (j = 0; j < game->door_count; ++j) {
            int other = game->doors[j].tile;
            int dc = abs(tile_col(game, tile) - tile_col(game, other));
            int dr = abs(tile_row(game, tile) - tile_row(game, other));
            if (dc + dr < 4) too_close = 1;
        }
        if (too_close) continue;
        game->nav[tile] = 1;
        bfs(game, game->maze.start, dist, queue, 0);
        for (j = 0; j < game->maze.cols * game->maze.rows; ++j) {
            if (dist[j] >= 0) ++reachable;
        }
        if (dist[game->maze.exit] >= 0 && reachable >= 40) {
            game->doors[game->door_count].tile = tile;
            game->doors[game->door_count].locked = 1;
            game->doors[game->door_count].progress = 0.0f;
            ++game->door_count;
            game->used[tile] = 1;
        } else {
            game->nav[tile] = game->maze.walls[tile];
        }
    }
}

static int take_pool_tile(GameState *game, int *pool, int count, int *position)
{
    while (*position < count) {
        int tile = pool[(*position)++];
        if (!game->used[tile]) {
            game->used[tile] = 1;
            return tile;
        }
    }
    return -1;
}

static int build_item_pool(GameState *game, int *pool, int *dist, int *queue)
{
    int count = 0;
    int i;
    bfs(game, game->maze.start, dist, queue, 0);
    for (i = 0; i < game->maze.cols * game->maze.rows; ++i) {
        if (i == game->maze.start || i == game->maze.exit) continue;
        if (dist[i] < 0 || game->nav[i] || game->used[i]) continue;
        pool[count++] = i;
    }
    shuffle_ints(pool, count);
    return count;
}

static void place_items(GameState *game, int *pool, int count)
{
    int position = 0;
    int i;
    int wanted;
    int tile;
    int max_distance = 1;
    int dist[GAME_MAX_CELLS];
    int queue[GAME_MAX_CELLS];

    wanted = clamp_int(2 + game->level, 1, GAME_MAX_KEYS);
    /* Keep the original objective rule: every key and generator is required. */
    for (i = 0; i < wanted; ++i) {
        tile = take_pool_tile(game, pool, count, &position);
        if (tile < 0) break;
        game->keys[game->keys_total].tile = tile;
        game->keys[game->keys_total].taken = 0;
        ++game->keys_total;
    }

    wanted = clamp_int(1 + (game->level - 1) / 3, 1, GAME_MAX_GENERATORS);
    for (i = 0; i < wanted; ++i) {
        tile = take_pool_tile(game, pool, count, &position);
        if (tile < 0) break;
        game->generators[game->generator_count].tile = tile;
        game->generators[game->generator_count].powered = 0;
        game->generators[game->generator_count].progress = 0.0f;
        ++game->generator_count;
    }

    wanted = game->generator_count + 1;
    for (i = 0; i < wanted && i < GAME_MAX_FUSES; ++i) {
        tile = take_pool_tile(game, pool, count, &position);
        if (tile < 0) break;
        game->fuses[i].tile = tile;
        game->fuses[i].taken = 0;
        ++game->fuses_total;
    }

    wanted = game->door_count;
    for (i = 0; i < wanted && i < GAME_MAX_RUSTY; ++i) {
        tile = take_pool_tile(game, pool, count, &position);
        if (tile < 0) break;
        game->rusty[i].tile = tile;
        game->rusty[i].taken = 0;
        ++game->rusty_total;
    }

    wanted = 4;
    for (i = 0; i < wanted && i < GAME_MAX_CELLS_ITEMS; ++i) {
        tile = take_pool_tile(game, pool, count, &position);
        if (tile < 0) break;
        game->cells[i].tile = tile;
        game->cells[i].taken = 0;
        ++game->cells_total;
    }

    wanted = clamp_int(8 + game->level, 1, GAME_MAX_SHARDS);
    for (i = 0; i < wanted; ++i) {
        tile = take_pool_tile(game, pool, count, &position);
        if (tile < 0) break;
        game->shards[i].tile = tile;
        game->shards[i].taken = 0;
        ++game->shards_total;
    }

    wanted = clamp_int(4 + game->level / 2, 1, GAME_MAX_LOCKERS);
    for (i = 0; i < wanted; ++i) {
        tile = take_pool_tile(game, pool, count, &position);
        if (tile < 0) break;
        game->lockers[game->locker_count++].tile = tile;
    }

    bfs(game, game->maze.start, dist, queue, 0);
    for (i = 0; i < game->maze.cols * game->maze.rows; ++i) {
        if (dist[i] > max_distance) max_distance = dist[i];
    }
    wanted = clamp_int(1 + (game->level - 1) / 2, 1, GAME_MAX_MONSTERS);
    for (i = 0; i < wanted; ++i) {
        int attempts;
        int spawn = -1;
        for (attempts = 0; attempts < 160; ++attempts) {
            int candidate = pool[random_index(count > 0 ? count : 1)];
            if (candidate < 0 || game->used[candidate]) continue;
            if (dist[candidate] < max_distance * 0.40f) continue;
            spawn = candidate;
            break;
        }
        if (spawn < 0) {
            int p;
            for (p = 0; p < count; ++p) {
                if (!game->used[pool[p]] && pool[p] != game->maze.start) {
                    spawn = pool[p];
                    break;
                }
            }
        }
        if (spawn < 0) break;
        game->used[spawn] = 1;
        game->monsters[i].x = tile_center_x(game, spawn);
        game->monsters[i].y = tile_center_y(game, spawn);
        game->monsters[i].tx = game->monsters[i].x;
        game->monsters[i].ty = game->monsters[i].y;
        game->monsters[i].state = GAME_MONSTER_PATROL;
        game->monsters[i].target = spawn;
        game->monsters[i].alert = 0.0f;
        game->monsters[i].moving = 0;
        game->monsters[i].dc = dirs[random_index(DIR_COUNT)][0];
        game->monsters[i].dr = dirs[random_index(DIR_COUNT)][1];
        ++game->monster_count;
    }
}

void game_init(GameState *game, int level, unsigned int seed)
{
    int pool[GAME_MAX_CELLS];
    int pool_count;
    int dist[GAME_MAX_CELLS];
    int queue[GAME_MAX_CELLS];
    int size;

    memset(game, 0, sizeof(*game));
    game->level = clamp_int(level, 1, GAME_MAX_LEVEL);
    game->lives = 3;
    game->stamina = 100.0f;
    game->battery = 100.0f;
    game->light_on = 1;
    game->mode = GAME_PLAYING;
    srand(seed);

    size = 15 + (game->level - 1) * 2;
    if (size > GAME_MAX_COLS) size = GAME_MAX_COLS;
    if ((size & 1) == 0) ++size;
    generate_maze(game, size);
    memcpy(game->nav, game->maze.walls, sizeof(game->nav));
    choose_doors(game, clamp_int(2 + (game->level - 1) / 2, 1, GAME_MAX_DOORS));
    pool_count = build_item_pool(game, pool, dist, queue);
    place_items(game, pool, pool_count);

    game->px = tile_center_x(game, game->maze.start);
    game->py = tile_center_y(game, game->maze.start);
    game->facing = -1.57079632f;
    game->chase_tile = game->maze.start;
    game->chase_repath = 0.0f;
    set_message(game, "LEVEL %d - FIND KEYS AND RESTORE POWER", game->level);
}

static int player_tile(const GameState *game)
{
    int col = (int)game->px;
    int row = (int)game->py;
    if (col < 0) col = 0;
    if (row < 0) row = 0;
    if (col >= game->maze.cols) col = game->maze.cols - 1;
    if (row >= game->maze.rows) row = game->maze.rows - 1;
    return tile_index(game, col, row);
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

static void emit_noise(GameState *game, float x, float y, float radius)
{
    int i;
    int target = player_tile(game);
    for (i = 0; i < game->monster_count; ++i) {
        GameMonster *monster = &game->monsters[i];
        float dx = monster->x - x;
        float dy = monster->y - y;
        if (dx * dx + dy * dy > radius * radius) continue;
        if (monster->state == GAME_MONSTER_CHASE && monster->alert > 1.5f) continue;
        monster->state = GAME_MONSTER_INVESTIGATE;
        monster->target = target;
        monster->alert = 4.0f;
        monster->moving = 0;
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

    game->crouching = input->crouch_held;
    magnitude = sqrtf(input->move_x * input->move_x + input->move_y * input->move_y);
    moving = magnitude > 0.08f && !game->hidden;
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
        game->stamina = fmaxf(0.0f, game->stamina - 28.0f * dt);
        if (game->stamina <= 0.0f) game->exhausted = 1;
    } else {
        game->stamina = fminf(100.0f, game->stamina + (moving ? 10.0f : 20.0f) * dt);
        if (game->exhausted && game->stamina >= 30.0f) game->exhausted = 0;
    }

    if (game->light_on && !game->hidden) {
        game->battery = fmaxf(0.0f, game->battery - 1.15f * dt);
        if (game->battery <= 0.0f) {
            game->light_on = 0;
            set_message(game, "THE LIGHT DIED - FIND A CELL");
        }
    } else {
        game->battery = fminf(100.0f, game->battery + (game->hidden ? 3.4f : 2.0f) * dt);
    }

    if (input->aim_x * input->aim_x + input->aim_y * input->aim_y > 0.04f) {
        game->facing = atan2f(input->aim_y, input->aim_x);
    } else if (moving) {
        game->facing = atan2f(ny, nx);
    }
    if (!moving || game->hidden) return;

    speed = WALK_SPEED * (game->crouching ? CROUCH_MULTIPLIER :
             game->sprinting ? SPRINT_MULTIPLIER : 1.0f) * fminf(1.0f, magnitude);
    move_axis(game, nx * speed * dt, 0.0f);
    move_axis(game, 0.0f, ny * speed * dt);

    if (fabsf(game->px - old_x) + fabsf(game->py - old_y) > 0.0005f) {
        game->step_noise -= dt;
        if (game->step_noise <= 0.0f) {
            if (game->crouching) {
                game->step_noise = 1.1f;
                emit_noise(game, game->px, game->py, 1.4f);
            } else if (game->sprinting) {
                game->step_noise = 0.42f;
                emit_noise(game, game->px, game->py, 7.5f);
            } else {
                game->step_noise = 0.75f;
                emit_noise(game, game->px, game->py, 3.4f);
            }
        }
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
    range = 5.5f + game->level * 0.25f;
    if (game->light_on) range *= 1.35f;
    if (game->crouching) range *= 0.65f;
    if (distance > range) return 0;
    return line_of_sight(game, monster->x, monster->y, game->px, game->py);
}

static void choose_monster_step(GameState *game, GameMonster *monster)
{
    int here = player_tile(game);
    int col = tile_col(game, here);
    int row = tile_row(game, here);
    int here_monster = tile_index(game, (int)monster->x, (int)monster->y);
    int best = 0x7fffffff;
    int pick = -1;
    int d;

    if (here_monster < 0 || here_monster >= game->maze.cols * game->maze.rows ||
        !game_tile_open(game, here_monster, 0)) {
        here_monster = game->maze.start;
        monster->x = tile_center_x(game, here_monster);
        monster->y = tile_center_y(game, here_monster);
    }
    col = tile_col(game, here_monster);
    row = tile_row(game, here_monster);

    if (monster->state == GAME_MONSTER_CHASE) {
        int player = player_tile(game);
        if (here_monster == player) {
            monster->tx = game->px;
            monster->ty = game->py;
            monster->moving = 1;
            return;
        }
        for (d = 0; d < DIR_COUNT; ++d) {
            int nc = col + dirs[d][0];
            int nr = row + dirs[d][1];
            int next;
            if (nc < 0 || nr < 0 || nc >= game->maze.cols || nr >= game->maze.rows) continue;
            next = tile_index(game, nc, nr);
            if (!game_tile_open(game, next, 0) || game->chase_dist[next] < 0) continue;
            if (game->chase_dist[next] < best) {
                best = game->chase_dist[next];
                pick = next;
            }
        }
    } else if (monster->state == GAME_MONSTER_INVESTIGATE) {
        if (here_monster == monster->target) {
            monster->state = GAME_MONSTER_PATROL;
            monster->moving = 0;
            return;
        }
        bfs(game, monster->target, game->path_dist, game->bfs_queue, 0);
        for (d = 0; d < DIR_COUNT; ++d) {
            int nc = col + dirs[d][0];
            int nr = row + dirs[d][1];
            int next;
            if (nc < 0 || nr < 0 || nc >= game->maze.cols || nr >= game->maze.rows) continue;
            next = tile_index(game, nc, nr);
            if (!game_tile_open(game, next, 0) || game->path_dist[next] < 0) continue;
            if (game->path_dist[next] < best) {
                best = game->path_dist[next];
                pick = next;
            }
        }
    } else {
        int options[DIR_COUNT];
        int option_count = 0;
        for (d = 0; d < DIR_COUNT; ++d) {
            int nc = col + dirs[d][0];
            int nr = row + dirs[d][1];
            int next;
            if (nc < 0 || nr < 0 || nc >= game->maze.cols || nr >= game->maze.rows) continue;
            next = tile_index(game, nc, nr);
            if (!game_tile_open(game, next, 0)) continue;
            if (dirs[d][0] == -monster->dc && dirs[d][1] == -monster->dr && option_count > 0) continue;
            options[option_count++] = next;
        }
        if (option_count > 0) pick = options[random_index(option_count)];
    }

    if (pick < 0) {
        monster->moving = 0;
        if (monster->state != GAME_MONSTER_PATROL) monster->state = GAME_MONSTER_PATROL;
        return;
    }
    monster->dc = tile_col(game, pick) - col;
    monster->dr = tile_row(game, pick) - row;
    monster->target = pick;
    monster->tx = tile_center_x(game, pick);
    monster->ty = tile_center_y(game, pick);
    monster->moving = 1;
}

static void reposition_monsters(GameState *game)
{
    int i;
    for (i = 0; i < game->monster_count; ++i) {
        GameMonster *monster = &game->monsters[i];
        int attempts;
        for (attempts = 0; attempts < 100; ++attempts) {
            int tile = random_index(game->maze.cols * game->maze.rows);
            float dx;
            float dy;
            if (!game_tile_open(game, tile, 0) || tile == game->maze.start) continue;
            dx = tile_center_x(game, tile) - game->px;
            dy = tile_center_y(game, tile) - game->py;
            if (dx * dx + dy * dy < 25.0f) continue;
            monster->x = tile_center_x(game, tile);
            monster->y = tile_center_y(game, tile);
            monster->tx = monster->x;
            monster->ty = monster->y;
            monster->target = tile;
            monster->state = GAME_MONSTER_PATROL;
            monster->alert = 0.0f;
            monster->moving = 0;
            break;
        }
    }
}

static void caught(GameState *game)
{
    if (game->invuln > 0.0f || game->mode != GAME_PLAYING) return;
    --game->lives;
    ++game->caught_count;
    if (game->lives <= 0) {
        game->lives = 0;
        game->mode = GAME_OVER;
        set_message(game, "GAME OVER - CROSS TO TRY AGAIN");
        return;
    }
    game->px = tile_center_x(game, game->maze.start);
    game->py = tile_center_y(game, game->maze.start);
    game->invuln = 2.5f;
    game->battery = fmaxf(game->battery, 35.0f);
    game->light_on = 1;
    game->hidden = 0;
    game->chase_repath = 0.0f;
    reposition_monsters(game);
    set_message(game, "IT GOT YOU - %d LIVES LEFT", game->lives);
}

static void update_monsters(GameState *game, float dt)
{
    int i;
    int player = player_tile(game);
    game->chase_repath -= dt;
    if (game->chase_repath <= 0.0f || game->chase_tile != player) {
        bfs(game, player, game->chase_dist, game->bfs_queue, 0);
        game->chase_tile = player;
        game->chase_repath = 0.25f;
    }

    for (i = 0; i < game->monster_count; ++i) {
        GameMonster *monster = &game->monsters[i];
        float dx;
        float dy;
        float distance;
        float speed;
        monster->alert -= dt;
        if (monster_can_see(game, monster)) {
            monster->state = GAME_MONSTER_CHASE;
            monster->alert = 5.0f;
            monster->target = player;
        } else if (monster->state == GAME_MONSTER_CHASE && monster->alert <= 0.0f) {
            monster->state = GAME_MONSTER_INVESTIGATE;
            monster->alert = 3.0f;
        } else if (monster->state == GAME_MONSTER_INVESTIGATE && monster->alert <= 0.0f) {
            monster->state = GAME_MONSTER_PATROL;
            monster->target = -1;
        }

        if (!monster->moving) choose_monster_step(game, monster);
        if (monster->moving) {
            float mx = monster->tx - monster->x;
            float my = monster->ty - monster->y;
            float d = sqrtf(mx * mx + my * my);
            speed = 1.15f + game->level * 0.07f;
            if (monster->state == GAME_MONSTER_CHASE) speed *= 1.25f;
            else if (monster->state == GAME_MONSTER_INVESTIGATE) speed *= 0.85f;
            else speed *= 0.65f;
            if (d <= speed * dt || d < 0.0001f) {
                monster->x = monster->tx;
                monster->y = monster->ty;
                monster->moving = 0;
            } else {
                monster->x += mx / d * speed * dt;
                monster->y += my / d * speed * dt;
            }
        }
        dx = monster->x - game->px;
        dy = monster->y - game->py;
        distance = sqrtf(dx * dx + dy * dy);
        if (distance < 0.58f && !game->hidden) {
            caught(game);
            return;
        }
        if (distance < 0.9f && game->hidden && monster->state == GAME_MONSTER_CHASE) {
            game->hidden = 0;
            caught(game);
            return;
        }
    }
}

static void pickup_item(GameState *game, GameItem *item, int *counter, int points, const char *message)
{
    if (item->taken) return;
    item->taken = 1;
    if (counter) ++*counter;
    game->score += points;
    set_message(game, "%s", message);
}

static void update_pickups(GameState *game)
{
    int i;
    for (i = 0; i < game->keys_total; ++i) {
        GameItem *item = &game->keys[i];
        float dx;
        float dy;
        if (item->taken) continue;
        dx = tile_center_x(game, item->tile) - game->px;
        dy = tile_center_y(game, item->tile) - game->py;
        if (dx * dx + dy * dy <= PICKUP_DISTANCE * PICKUP_DISTANCE) {
            pickup_item(game, item, &game->keys_collected, 150, "KEY FOUND");
        }
    }
    for (i = 0; i < GAME_MAX_FUSES; ++i) {
        GameItem *item = &game->fuses[i];
        float dx;
        float dy;
        if (!item->tile || item->taken) continue;
        dx = tile_center_x(game, item->tile) - game->px;
        dy = tile_center_y(game, item->tile) - game->py;
        if (dx * dx + dy * dy <= PICKUP_DISTANCE * PICKUP_DISTANCE) {
            pickup_item(game, item, &game->fuses_held, 60, "FUSE PICKED UP");
        }
    }
    for (i = 0; i < GAME_MAX_RUSTY; ++i) {
        GameItem *item = &game->rusty[i];
        float dx;
        float dy;
        if (!item->tile || item->taken) continue;
        dx = tile_center_x(game, item->tile) - game->px;
        dy = tile_center_y(game, item->tile) - game->py;
        if (dx * dx + dy * dy <= PICKUP_DISTANCE * PICKUP_DISTANCE) {
            pickup_item(game, item, &game->rusty_keys, 100, "RUSTY KEY - OPENS ONE DOOR");
        }
    }
    for (i = 0; i < game->cells_total; ++i) {
        GameItem *item = &game->cells[i];
        float dx;
        float dy;
        if (item->taken) continue;
        dx = tile_center_x(game, item->tile) - game->px;
        dy = tile_center_y(game, item->tile) - game->py;
        if (dx * dx + dy * dy <= PICKUP_DISTANCE * PICKUP_DISTANCE) {
            item->taken = 1;
            game->battery = fminf(100.0f, game->battery + 45.0f);
            game->score += 40;
            set_message(game, "BATTERY CELL +45%");
        }
    }
    for (i = 0; i < game->shards_total; ++i) {
        GameItem *item = &game->shards[i];
        float dx;
        float dy;
        if (item->taken) continue;
        dx = tile_center_x(game, item->tile) - game->px;
        dy = tile_center_y(game, item->tile) - game->py;
        if (dx * dx + dy * dy <= PICKUP_DISTANCE * PICKUP_DISTANCE) {
            pickup_item(game, item, NULL, 25, "SHARD +25");
        }
    }
}

static void open_door(GameState *game, int index)
{
    GameDoor *door = &game->doors[index];
    if (!door->locked) return;
    door->locked = 0;
    door->progress = 0.0f;
    game->nav[door->tile] = 0;
    --game->rusty_keys;
    game->score += 120;
    game->chase_repath = 0.0f;
    set_message(game, "THE RUSTY LOCK GIVES WAY");
}

static void power_generator(GameState *game, int index)
{
    GameGenerator *generator = &game->generators[index];
    if (generator->powered) return;
    generator->powered = 1;
    generator->progress = 0.0f;
    --game->fuses_held;
    ++game->power_count;
    game->score += 250;
    emit_noise(game, tile_center_x(game, generator->tile), tile_center_y(game, generator->tile), 10.0f);
    set_message(game, "GENERATOR ONLINE - POWER %d/%d", game->power_count, game->generator_count);
}

static void update_interaction(GameState *game, float dt, const GameInput *input)
{
    int best_type = GAME_PROMPT_NONE;
    int best_index = -1;
    float best_distance = 1000.0f;
    int i;

    if (game->hidden) {
        game->prompt_type = GAME_PROMPT_LOCKER;
        game->prompt_index = game->hide_index;
        snprintf(game->prompt, sizeof(game->prompt), "CROSS: LEAVE HIDING");
        game->prompt_progress = 0.0f;
        if (input->interact_pressed) {
            game->hidden = 0;
            game->hide_index = -1;
            game->invuln = fmaxf(game->invuln, 0.4f);
            set_message(game, "YOU LEAVE THE LOCKER");
        }
        return;
    }

    for (i = 0; i < game->door_count; ++i) {
        GameDoor *door = &game->doors[i];
        float dx;
        float dy;
        float distance;
        if (!door->locked) continue;
        dx = tile_center_x(game, door->tile) - game->px;
        dy = tile_center_y(game, door->tile) - game->py;
        distance = sqrtf(dx * dx + dy * dy);
        if (distance < 1.15f && distance < best_distance) {
            best_distance = distance;
            best_type = GAME_PROMPT_DOOR;
            best_index = i;
        }
    }
    for (i = 0; i < game->generator_count; ++i) {
        GameGenerator *generator = &game->generators[i];
        float dx;
        float dy;
        float distance;
        if (generator->powered) continue;
        dx = tile_center_x(game, generator->tile) - game->px;
        dy = tile_center_y(game, generator->tile) - game->py;
        distance = sqrtf(dx * dx + dy * dy);
        if (distance < 1.15f && distance < best_distance) {
            best_distance = distance;
            best_type = GAME_PROMPT_GENERATOR;
            best_index = i;
        }
    }
    for (i = 0; i < game->locker_count; ++i) {
        float dx = tile_center_x(game, game->lockers[i].tile) - game->px;
        float dy = tile_center_y(game, game->lockers[i].tile) - game->py;
        float distance = sqrtf(dx * dx + dy * dy);
        if (distance < 0.85f && distance < best_distance) {
            best_distance = distance;
            best_type = GAME_PROMPT_LOCKER;
            best_index = i;
        }
    }

    game->prompt_type = best_type;
    game->prompt_index = best_index;
    game->prompt_progress = 0.0f;
    if (best_type == GAME_PROMPT_NONE) {
        game->prompt[0] = '\0';
        return;
    }

    if (best_type == GAME_PROMPT_LOCKER) {
        snprintf(game->prompt, sizeof(game->prompt), "CROSS: HIDE INSIDE");
        if (input->interact_pressed) {
            game->hidden = 1;
            game->hide_index = best_index;
            game->px = tile_center_x(game, game->lockers[best_index].tile);
            game->py = tile_center_y(game, game->lockers[best_index].tile);
            game->light_on = 0;
            set_message(game, "HIDDEN - CROSS TO LEAVE");
        }
        return;
    }

    if (best_type == GAME_PROMPT_DOOR) {
        GameDoor *door = &game->doors[best_index];
        if (game->rusty_keys <= 0) {
            snprintf(game->prompt, sizeof(game->prompt), "LOCKED - FIND A RUSTY KEY");
            if (input->interact_pressed) set_message(game, "YOU NEED A RUSTY KEY");
            door->progress = 0.0f;
            return;
        }
        snprintf(game->prompt, sizeof(game->prompt), "HOLD CROSS: UNLOCK DOOR");
        if (input->interact_held) {
            door->progress += dt / 0.8f;
            if (door->progress >= 1.0f) open_door(game, best_index);
        } else {
            door->progress = fmaxf(0.0f, door->progress - dt * 1.5f);
        }
        game->prompt_progress = clamp_float(door->progress, 0.0f, 1.0f);
        return;
    }

    {
        GameGenerator *generator = &game->generators[best_index];
        if (game->fuses_held <= 0) {
            snprintf(game->prompt, sizeof(game->prompt), "GENERATOR - NEED A FUSE");
            if (input->interact_pressed) set_message(game, "YOU NEED A FUSE");
            generator->progress = 0.0f;
            return;
        }
        snprintf(game->prompt, sizeof(game->prompt), "HOLD CROSS: INSTALL FUSE");
        if (input->interact_held) {
            generator->progress += dt / 1.2f;
            if (generator->progress >= 1.0f) power_generator(game, best_index);
        } else {
            generator->progress = fmaxf(0.0f, generator->progress - dt * 1.5f);
        }
        game->prompt_progress = clamp_float(generator->progress, 0.0f, 1.0f);
    }
}

static void check_exit(GameState *game)
{
    float dx;
    float dy;
    game->exit_open = game->keys_collected >= game->keys_total &&
                      game->power_count >= game->generator_count;
    dx = tile_center_x(game, game->maze.exit) - game->px;
    dy = tile_center_y(game, game->maze.exit) - game->py;
    if (dx * dx + dy * dy > EXIT_DISTANCE * EXIT_DISTANCE) return;
    if (game->exit_open) {
        int time_bonus = (int)fmaxf(0.0f, 180.0f + game->level * 20.0f - game->time) * 10;
        game->score += time_bonus + game->level * 300;
        if (game->caught_count == 0) game->score += 500;
        game->mode = GAME_LEVEL_COMPLETE;
        set_message(game, "LEVEL %d CLEAR - CROSS FOR NEXT LEVEL", game->level);
    } else if (game->message_timer <= 0.0f) {
        set_message(game, "SEALED - KEYS %d/%d - POWER %d/%d",
                    game->keys_collected, game->keys_total,
                    game->power_count, game->generator_count);
    }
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

    dt = fminf(dt, 0.05f);
    game->time += dt;
    game->message_timer = fmaxf(0.0f, game->message_timer - dt);
    game->invuln = fmaxf(0.0f, game->invuln - dt);

    if (input->light_pressed && !game->hidden) {
        if (!game->light_on && game->battery < 8.0f) set_message(game, "BATTERY TOO LOW");
        else game->light_on = !game->light_on;
    }
    if (input->map_pressed) game->map_visible = !game->map_visible;

    if (!game->hidden) update_player(game, dt, input);
    else {
        game->sprinting = 0;
        game->battery = fminf(100.0f, game->battery + 3.4f * dt);
    }
    update_monsters(game, dt);
    if (game->mode != GAME_PLAYING) return;
    update_pickups(game);
    update_interaction(game, dt, input);
    check_exit(game);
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
