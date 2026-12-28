#include "../source/game.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static float center_x(const GameState *game, int tile)
{
    return (float)(tile % game->maze.cols) + 0.5f;
}

static float center_y(const GameState *game, int tile)
{
    return (float)(tile / game->maze.cols) + 0.5f;
}

static void stand_on(GameState *game, int tile)
{
    game->px = center_x(game, tile);
    game->py = center_y(game, tile);
}

static void tick(GameState *game, int held, int pressed)
{
    GameInput input;
    memset(&input, 0, sizeof(input));
    input.interact_held = held;
    input.interact_pressed = pressed;
    game_update(game, 0.05f, &input);
}

static void collect(GameState *game, GameItem *item)
{
    GameInput input;
    stand_on(game, item->tile);
    memset(&input, 0, sizeof(input));
    game_update(game, 0.05f, &input);
    assert(item->taken);
}

static void check_complete_level(int level, int seed)
{
    GameState game;
    GameInput input;
    int i;
    int frames;
    game_init(&game, level, (unsigned int)seed);
    /* Isolate objective rules from pursuit in this deterministic test. */
    game.monster_count = 0;
    memset(&input, 0, sizeof(input));

    assert(game.keys_total > 0);
    assert(game.generator_count > 0);
    assert(game.fuses_total >= game.generator_count);
    assert(game.rusty_total == game.door_count);
    assert(game.fuses_held == 0);
    assert(game.rusty_keys == 0);
    assert(game.keys_collected == 0);
    assert(game.power_count == 0);

    /* The original layout guarantees every rusty key in the starting region. */
    for (i = 0; i < game.rusty_total; ++i) {
        assert(game_tile_reachable(&game, game.rusty[i].tile));
        collect(&game, &game.rusty[i]);
    }
    assert(game.rusty_keys == game.door_count);

    /* Open every door using the same held-Cross interaction as the controller. */
    for (i = 0; i < game.door_count; ++i) {
        stand_on(&game, game.doors[i].tile);
        for (frames = 0; frames < 30 && game.doors[i].locked; ++frames) tick(&game, 1, 0);
        assert(!game.doors[i].locked);
    }
    assert(game_tile_reachable(&game, game.maze.exit));

    for (i = 0; i < game.keys_total; ++i) collect(&game, &game.keys[i]);
    for (i = 0; i < game.fuses_total; ++i) collect(&game, &game.fuses[i]);
    for (i = 0; i < game.cells_total; ++i) collect(&game, &game.cells[i]);
    for (i = 0; i < game.shards_total; ++i) collect(&game, &game.shards[i]);
    assert(game.keys_collected == game.keys_total);
    assert(game.fuses_held == game.fuses_total);

    for (i = 0; i < game.generator_count; ++i) {
        stand_on(&game, game.generators[i].tile);
        for (frames = 0; frames < 40 && !game.generators[i].powered; ++frames) tick(&game, 1, 0);
        assert(game.generators[i].powered);
    }
    assert(game.power_count == game.generator_count);
    assert(game.exit_open);
    stand_on(&game, game.maze.exit);
    game_update(&game, 0.05f, &input);
    assert(game.mode == GAME_LEVEL_COMPLETE);
}

static void check_generation(void)
{
    int level;
    int seed;
    for (level = 1; level <= GAME_MAX_LEVEL; ++level) {
        for (seed = 0; seed < 6; ++seed) {
            GameState game;
            int expected_size = 17 + (level - 1) * 4;
            if (expected_size > 41) expected_size = 41;
            game_init(&game, level, (unsigned int)(seed + level * 101));
            assert(game.maze.cols == expected_size);
            assert(game.maze.rows == expected_size);
            assert(game.maze.walls[game.maze.start] == 0);
            assert(game.maze.walls[game.maze.exit] == 0);
            assert(game.keys_total == game.cfg.keys);
            assert(game.generator_count == game.cfg.generators);
            assert(game.fuses_total == game.cfg.fuses);
            assert(game.rusty_total == game.door_count);
            if (level == 1) {
                assert(game.cfg.par_time == 240.0f);
                assert(strcmp(game.name, "The Cellar") == 0);
            }
            check_complete_level(level, seed + level * 101);
        }
    }
}

static void check_monster_reset(void)
{
    GameState game;
    GameInput input;
    int i;
    game_init(&game, 1, 42);
    for (i = 0; i < game.monster_count; ++i) {
        const GameMonster *monster = &game.monsters[i];
        assert(monster->state == GAME_MONSTER_PATROL);
        assert(monster->goal == -1);
        assert(monster->last_known == -1);
        assert(!monster->moving);
        assert(monster->dc == 0 && monster->dr == 0);
        assert(!monster->sees && !monster->saw_hide);
    }

    /* A catch must respawn and reset the monster, not leave it on the player. */
    game.monster_count = 1;
    game.monsters[0].x = game.px;
    game.monsters[0].y = game.py;
    game.monsters[0].tx = game.px;
    game.monsters[0].ty = game.py;
    game.monsters[0].moving = 0;
    game.monsters[0].stunned = 0.0f;
    game.monsters[0].pause_t = 0.0f;
    game.invuln = 0.0f;
    memset(&input, 0, sizeof(input));
    game_update(&game, 0.01f, &input);
    assert(game.lives == 2);
    assert(game.monsters[0].goal == -1);
    assert(game.monsters[0].last_known == -1);
    assert(game.monsters[0].dc == 0 && game.monsters[0].dr == 0);
    assert(game.monsters[0].stunned > 0.0f);
    assert(hypotf(game.monsters[0].x - game.px, game.monsters[0].y - game.py) > 0.6f);
}

static void check_controls_and_pause(void)
{
    static const int directions[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    GameState game;
    GameInput input;
    float x;
    float y;
    int moved = 0;
    int i;
    game_init(&game, 1, 42);
    game.monster_count = 0;
    memset(&input, 0, sizeof(input));
    x = game.px;
    y = game.py;
    for (i = 0; i < 4; ++i) {
        int col = (int)game.px + directions[i][0];
        int row = (int)game.py + directions[i][1];
        if (col >= 0 && row >= 0 && col < game.maze.cols && row < game.maze.rows &&
            !game.nav[row * game.maze.cols + col]) {
            input.move_x = (float)directions[i][0];
            input.move_y = (float)directions[i][1];
            game_update(&game, 0.05f, &input);
            assert(game.px != x || game.py != y);
            moved = 1;
            break;
        }
    }
    assert(moved);

    memset(&input, 0, sizeof(input));
    input.crouch_held = 1;
    game_update(&game, 0.05f, &input);
    assert(game.crouching);
    memset(&input, 0, sizeof(input));
    game_update(&game, 0.05f, &input);
    assert(!game.crouching);

    input.light_pressed = 1;
    game_update(&game, 0.05f, &input);
    assert(!game.light_on);
    memset(&input, 0, sizeof(input));
    input.pause_pressed = 1;
    game_update(&game, 0.05f, &input);
    assert(game.mode == GAME_PAUSED);
    x = game.time;
    memset(&input, 0, sizeof(input));
    game_update(&game, 0.05f, &input);
    assert(game.time == x);
    input.pause_pressed = 1;
    game_update(&game, 0.05f, &input);
    assert(game.mode == GAME_PLAYING);
}

int main(void)
{
    check_generation();
    check_monster_reset();
    check_controls_and_pause();
    puts("PS3 game core tests passed");
    return 0;
}
