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

static void check_complete_level(int level, int seed);

static void check_generation(void)
{
    int level;
    int seed;
    for (level = 1; level <= GAME_MAX_LEVEL; ++level) {
        for (seed = 0; seed < 12; ++seed) {
            GameState game;
            int i;
            game_init(&game, level, (unsigned int)(seed + level * 101));
            assert(game.maze.cols >= 15 && game.maze.cols <= GAME_MAX_COLS);
            assert(game.maze.rows == game.maze.cols);
            assert(game.maze.walls[game.maze.start] == 0);
            assert(game.maze.walls[game.maze.exit] == 0);
            assert(game_tile_reachable(&game, game.maze.exit));
            assert(game.keys_total > 0);
            assert(game.generator_count > 0);
            assert(game.fuses_total >= game.generator_count);
            assert(game.rusty_total >= game.door_count);
            assert(game.fuses_held == 0);
            assert(game.rusty_keys == 0);
            assert(game.keys_collected == 0);
            assert(game.power_count == 0);
            for (i = 0; i < game.keys_total; ++i) {
                assert(game_tile_reachable(&game, game.keys[i].tile));
            }
            for (i = 0; i < game.generator_count; ++i) {
                assert(game_tile_reachable(&game, game.generators[i].tile));
            }
            for (i = 0; i < game.fuses_total; ++i) {
                assert(game_tile_reachable(&game, game.fuses[i].tile));
            }
            for (i = 0; i < game.rusty_total; ++i) {
                assert(game_tile_reachable(&game, game.rusty[i].tile));
            }
            check_complete_level(level, seed + level * 101);
        }
    }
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

    for (i = 0; i < game.keys_total; ++i) {
        stand_on(&game, game.keys[i].tile);
        game_update(&game, 0.05f, &input);
    }
    for (i = 0; i < game.fuses_total; ++i) {
        stand_on(&game, game.fuses[i].tile);
        game_update(&game, 0.05f, &input);
    }
    for (i = 0; i < game.rusty_total; ++i) {
        stand_on(&game, game.rusty[i].tile);
        game_update(&game, 0.05f, &input);
    }
    assert(game.keys_collected == game.keys_total);
    assert(game.fuses_held == game.fuses_total);
    assert(game.rusty_keys == game.rusty_total);

    for (i = 0; i < game.door_count; ++i) {
        stand_on(&game, game.doors[i].tile);
        for (frames = 0; frames < 20 && game.doors[i].locked; ++frames) tick(&game, 1, 0);
        assert(!game.doors[i].locked);
    }
    for (i = 0; i < game.generator_count; ++i) {
        stand_on(&game, game.generators[i].tile);
        for (frames = 0; frames < 35 && !game.generators[i].powered; ++frames) tick(&game, 1, 0);
        assert(game.generators[i].powered);
    }
    assert(game.power_count == game.generator_count);
    assert(game.exit_open);
    stand_on(&game, game.maze.exit);
    game_update(&game, 0.05f, &input);
    assert(game.mode == GAME_LEVEL_COMPLETE);
}

static void check_controls_and_pause(void)
{
    GameState game;
    GameInput input;
    float x;
    float y;
    game_init(&game, 1, 42);
    game.monster_count = 0;
    memset(&input, 0, sizeof(input));
    input.move_x = 1.0f;
    x = game.px;
    y = game.py;
    game_update(&game, 0.05f, &input);
    assert(game.px != x || game.py != y);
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
    check_controls_and_pause();
    puts("PS3 game core tests passed");
    return 0;
}
