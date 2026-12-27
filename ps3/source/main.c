/*
 * Tung Tung Scary - PS3 labyrinth.
 *
 * PSL1GHT + SDL 1.2 presentation and DualShock 3 input only. The playable
 * rules live in game.c so they can be tested independently on the host.
 */

#define SDL_MAIN_HANDLED

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>
#include <io/pad.h>
#include <rsx/gcm_sys.h>
#include <sys/process.h>
#include <sysutil/sysutil.h>

#include "game.h"

#define SCREEN_WIDTH 1280
#define SCREEN_HEIGHT 720
#define VIEW_X 24
#define VIEW_Y 104
#define VIEW_W 944
#define VIEW_H 584
#define SIDE_X 988
#define SIDE_Y 104
#define SIDE_W 268
#define SIDE_H 584
#define ANALOG_CENTER 128
#define ANALOG_DEADZONE 15

#define INPUT_UP       (1U << 0)
#define INPUT_DOWN     (1U << 1)
#define INPUT_LEFT     (1U << 2)
#define INPUT_RIGHT    (1U << 3)
#define INPUT_CROSS    (1U << 4)
#define INPUT_CIRCLE   (1U << 5)
#define INPUT_SQUARE   (1U << 6)
#define INPUT_TRIANGLE (1U << 7)
#define INPUT_L1       (1U << 8)
#define INPUT_R1       (1U << 9)
#define INPUT_L2       (1U << 10)
#define INPUT_R2       (1U << 11)
#define INPUT_L3       (1U << 12)
#define INPUT_R3       (1U << 13)
#define INPUT_START    (1U << 14)
#define INPUT_SELECT   (1U << 15)

SYS_PROCESS_PARAM(1001, 0x100000);

typedef struct {
    unsigned int buttons;
    unsigned int ana_l_h;
    unsigned int ana_l_v;
    unsigned int ana_r_h;
    unsigned int ana_r_v;
    int connected;
    unsigned int previous_buttons;
} PadState;

typedef struct {
    int tile;
    int ox;
    int oy;
    int w;
    int h;
} GameView;

typedef struct {
    char code;
    unsigned char rows[5];
} FontGlyph;

static const FontGlyph font_glyphs[] = {
    {' ', {0, 0, 0, 0, 0}},
    {'A', {2, 5, 7, 5, 5}}, {'B', {6, 5, 6, 5, 6}},
    {'C', {3, 4, 4, 4, 3}}, {'D', {6, 5, 5, 5, 6}},
    {'E', {7, 4, 6, 4, 7}}, {'F', {7, 4, 6, 4, 4}},
    {'G', {3, 4, 5, 5, 3}}, {'H', {5, 5, 7, 5, 5}},
    {'I', {7, 2, 2, 2, 7}}, {'J', {1, 1, 1, 5, 2}},
    {'K', {5, 5, 6, 5, 5}}, {'L', {4, 4, 4, 4, 7}},
    {'M', {5, 7, 7, 5, 5}}, {'N', {6, 5, 5, 5, 5}},
    {'O', {2, 5, 5, 5, 2}}, {'P', {6, 5, 6, 4, 4}},
    {'Q', {2, 5, 5, 7, 3}}, {'R', {6, 5, 6, 5, 5}},
    {'S', {3, 4, 2, 1, 6}}, {'T', {7, 2, 2, 2, 2}},
    {'U', {5, 5, 5, 5, 7}}, {'V', {5, 5, 5, 5, 2}},
    {'W', {5, 5, 7, 7, 5}}, {'X', {5, 5, 2, 5, 5}},
    {'Y', {5, 5, 2, 2, 2}}, {'Z', {7, 1, 2, 4, 7}},
    {'0', {7, 5, 5, 5, 7}}, {'1', {2, 6, 2, 2, 7}},
    {'2', {6, 1, 2, 4, 7}}, {'3', {6, 1, 2, 1, 6}},
    {'4', {5, 5, 7, 1, 1}}, {'5', {7, 4, 6, 1, 6}},
    {'6', {3, 4, 7, 5, 7}}, {'7', {7, 1, 2, 2, 2}},
    {'8', {7, 5, 7, 5, 7}}, {'9', {7, 5, 7, 1, 6}},
    {':', {0, 2, 0, 2, 0}}, {'/', {1, 1, 2, 4, 4}},
    {'+', {0, 2, 7, 2, 0}}, {'-', {0, 0, 7, 0, 0}},
    {'.', {0, 0, 0, 0, 2}}, {'?', {6, 1, 2, 0, 2}},
    {'%', {5, 1, 2, 4, 5}}, {'!', {2, 2, 2, 0, 2}},
    {',', {0, 0, 0, 2, 4}}, {'>', {4, 2, 1, 2, 4}},
    {'<', {1, 2, 4, 2, 1}}, {'[', {3, 2, 2, 2, 3}},
    {']', {6, 2, 2, 2, 6}}, {'*', {0, 5, 2, 5, 0}}
};

static padInfo padinfo;
static padData paddata;
static SDL_Event sdl_event;
static PadState pad;
static GameState game;
static int pad_initialized = 0;
static volatile int running = 1;

static Uint32 color_background;
static Uint32 color_panel;
static Uint32 color_grid;
static Uint32 color_border;
static Uint32 color_text;
static Uint32 color_muted;
static Uint32 color_active;
static Uint32 color_warning;
static Uint32 color_safe;
static Uint32 color_floor;
static Uint32 color_wall;
static Uint32 color_player;

static const unsigned char *glyph_rows(char code)
{
    unsigned int i;
    if (code >= 'a' && code <= 'z') code = (char)(code - 'a' + 'A');
    for (i = 0; i < sizeof(font_glyphs) / sizeof(font_glyphs[0]); ++i) {
        if (font_glyphs[i].code == code) return font_glyphs[i].rows;
    }
    return font_glyphs[0].rows;
}

static void draw_rect(SDL_Surface *surface, int x, int y, int w, int h, Uint32 color)
{
    SDL_Rect rect;
    if (w <= 0 || h <= 0) return;
    rect.x = (Sint16)x;
    rect.y = (Sint16)y;
    rect.w = (Uint16)w;
    rect.h = (Uint16)h;
    (void)SDL_FillRect(surface, &rect, color);
}

static void draw_outline(SDL_Surface *surface, int x, int y, int w, int h, Uint32 color)
{
    draw_rect(surface, x, y, w, 2, color);
    draw_rect(surface, x, y + h - 2, w, 2, color);
    draw_rect(surface, x, y, 2, h, color);
    draw_rect(surface, x + w - 2, y, 2, h, color);
}

static void draw_char(SDL_Surface *surface, int x, int y, char code, int scale, Uint32 color)
{
    const unsigned char *rows = glyph_rows(code);
    int row;
    int column;
    for (row = 0; row < 5; ++row) {
        for (column = 0; column < 3; ++column) {
            if ((rows[row] & (1U << (2 - column))) != 0U) {
                draw_rect(surface, x + column * scale, y + row * scale, scale, scale, color);
            }
        }
    }
}

static void draw_text(SDL_Surface *surface, int x, int y, const char *text, int scale, Uint32 color)
{
    int offset = 0;
    while (*text != '\0') {
        draw_char(surface, x + offset, y, *text, scale, color);
        offset += 4 * scale;
        ++text;
    }
}

static int text_width(const char *text, int scale)
{
    int length = 0;
    while (text[length] != '\0') ++length;
    return length == 0 ? 0 : length * 4 * scale - scale;
}

static void draw_wrapped(SDL_Surface *surface, int x, int y, int width,
                         const char *text, int scale, Uint32 color)
{
    char line[128];
    int line_length = 0;
    int max_chars = width / (4 * scale);
    int row = 0;
    const char *p = text;
    if (max_chars < 1) max_chars = 1;
    while (*p != '\0') {
        if (*p == ' ' && line_length >= max_chars) {
            line[line_length] = '\0';
            draw_text(surface, x, y + row * 6 * scale, line, scale, color);
            ++row;
            line_length = 0;
            ++p;
            continue;
        }
        if (line_length >= max_chars - 1) {
            line[line_length++] = '-';
            line[line_length] = '\0';
            draw_text(surface, x, y + row * 6 * scale, line, scale, color);
            ++row;
            line_length = 0;
            continue;
        }
        line[line_length++] = *p++;
    }
    line[line_length] = '\0';
    if (line_length > 0) draw_text(surface, x, y + row * 6 * scale, line, scale, color);
}

static void draw_centered(SDL_Surface *surface, int x, int y, int w,
                          const char *text, int scale, Uint32 color)
{
    draw_text(surface, x + (w - text_width(text, scale)) / 2, y, text, scale, color);
}

static void draw_line(SDL_Surface *surface, int x0, int y0, int x1, int y1, Uint32 color)
{
    int dx = abs(x1 - x0);
    int sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0);
    int sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        int e2;
        draw_rect(surface, x0, y0, 1, 1, color);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * error;
        if (e2 >= dy) { error += dy; x0 += sx; }
        if (e2 <= dx) { error += dx; y0 += sy; }
    }
}

static void draw_circle(SDL_Surface *surface, int cx, int cy, int radius, Uint32 color)
{
    int y;
    for (y = -radius; y <= radius; ++y) {
        int x = (int)sqrtf((float)(radius * radius - y * y));
        draw_rect(surface, cx - x, cy + y, x * 2 + 1, 1, color);
    }
}

static void init_colors(SDL_Surface *screen)
{
    color_background = SDL_MapRGB(screen->format, 5, 6, 10);
    color_panel = SDL_MapRGB(screen->format, 17, 18, 25);
    color_grid = SDL_MapRGB(screen->format, 30, 32, 40);
    color_border = SDL_MapRGB(screen->format, 91, 40, 52);
    color_text = SDL_MapRGB(screen->format, 235, 225, 205);
    color_muted = SDL_MapRGB(screen->format, 135, 125, 120);
    color_active = SDL_MapRGB(screen->format, 240, 174, 60);
    color_warning = SDL_MapRGB(screen->format, 235, 70, 62);
    color_safe = SDL_MapRGB(screen->format, 80, 210, 140);
    color_floor = SDL_MapRGB(screen->format, 30, 26, 25);
    color_wall = SDL_MapRGB(screen->format, 60, 30, 30);
    color_player = SDL_MapRGB(screen->format, 245, 235, 190);
}

static void clear_input(PadState *state)
{
    state->buttons = 0U;
    state->ana_l_h = ANALOG_CENTER;
    state->ana_l_v = ANALOG_CENTER;
    state->ana_r_h = ANALOG_CENTER;
    state->ana_r_v = ANALOG_CENTER;
    state->previous_buttons = 0U;
}

static void controller_disconnected(PadState *state)
{
    state->connected = 0;
    clear_input(state);
}

/* Keep the prototype's packet handling: an empty packet is not a release. */
static void read_controller(PadState *state)
{
    if (!pad_initialized || ioPadGetInfo(&padinfo) != PAD_OK || padinfo.status[0] == 0) {
        controller_disconnected(state);
        return;
    }
    if (ioPadGetData(0, &paddata) != PAD_OK) {
        controller_disconnected(state);
        return;
    }
    if (paddata.len <= 0) return;

    state->connected = 1;
    state->buttons = 0U;
    if (paddata.BTN_UP) state->buttons |= INPUT_UP;
    if (paddata.BTN_DOWN) state->buttons |= INPUT_DOWN;
    if (paddata.BTN_LEFT) state->buttons |= INPUT_LEFT;
    if (paddata.BTN_RIGHT) state->buttons |= INPUT_RIGHT;
    if (paddata.BTN_CROSS) state->buttons |= INPUT_CROSS;
    if (paddata.BTN_CIRCLE) state->buttons |= INPUT_CIRCLE;
    if (paddata.BTN_SQUARE) state->buttons |= INPUT_SQUARE;
    if (paddata.BTN_TRIANGLE) state->buttons |= INPUT_TRIANGLE;
    if (paddata.BTN_L1) state->buttons |= INPUT_L1;
    if (paddata.BTN_R1) state->buttons |= INPUT_R1;
    if (paddata.BTN_L2) state->buttons |= INPUT_L2;
    if (paddata.BTN_R2) state->buttons |= INPUT_R2;
    if (paddata.BTN_L3) state->buttons |= INPUT_L3;
    if (paddata.BTN_R3) state->buttons |= INPUT_R3;
    if (paddata.BTN_START) state->buttons |= INPUT_START;
    if (paddata.BTN_SELECT) state->buttons |= INPUT_SELECT;
    state->ana_l_h = (unsigned int)paddata.ANA_L_H;
    state->ana_l_v = (unsigned int)paddata.ANA_L_V;
    state->ana_r_h = (unsigned int)paddata.ANA_R_H;
    state->ana_r_v = (unsigned int)paddata.ANA_R_V;
}

static float analog_axis(unsigned int raw)
{
    int delta = (int)(raw & 0xffU) - ANALOG_CENTER;
    if (delta > ANALOG_DEADZONE) return (float)(delta - ANALOG_DEADZONE) / 112.0f;
    if (delta < -ANALOG_DEADZONE) return (float)(delta + ANALOG_DEADZONE) / 113.0f;
    return 0.0f;
}

static void make_game_input(GameInput *input)
{
    unsigned int pressed = pad.buttons & ~pad.previous_buttons;
    float lx = analog_axis(pad.ana_l_h);
    float ly = analog_axis(pad.ana_l_v);
    float rx = analog_axis(pad.ana_r_h);
    float ry = analog_axis(pad.ana_r_v);
    memset(input, 0, sizeof(*input));
    if (pad.buttons & INPUT_LEFT) lx -= 1.0f;
    if (pad.buttons & INPUT_RIGHT) lx += 1.0f;
    if (pad.buttons & INPUT_UP) ly -= 1.0f;
    if (pad.buttons & INPUT_DOWN) ly += 1.0f;
    input->move_x = lx < -1.0f ? -1.0f : lx > 1.0f ? 1.0f : lx;
    input->move_y = ly < -1.0f ? -1.0f : ly > 1.0f ? 1.0f : ly;
    input->aim_x = rx;
    input->aim_y = ry;
    input->sprint = (pad.buttons & (INPUT_L1 | INPUT_R1)) != 0U;
    input->crouch_held = (pad.buttons & INPUT_L2) != 0U;
    input->interact_held = (pad.buttons & INPUT_CROSS) != 0U;
    input->interact_pressed = (pressed & INPUT_CROSS) != 0U;
    input->light_pressed = (pressed & INPUT_TRIANGLE) != 0U;
    input->map_pressed = (pressed & INPUT_SELECT) != 0U;
    input->pause_pressed = (pressed & (INPUT_START | INPUT_R3)) != 0U;
    pad.previous_buttons = pad.buttons;
}

static GameView make_view(const GameState *state)
{
    GameView view;
    int tile_w = VIEW_W / state->maze.cols;
    int tile_h = VIEW_H / state->maze.rows;
    view.tile = tile_w < tile_h ? tile_w : tile_h;
    if (view.tile > 34) view.tile = 34;
    if (view.tile < 8) view.tile = 8;
    view.w = view.tile * state->maze.cols;
    view.h = view.tile * state->maze.rows;
    view.ox = VIEW_X + (VIEW_W - view.w) / 2;
    view.oy = VIEW_Y + (VIEW_H - view.h) / 2;
    return view;
}

static int world_pixel(const GameView *view, float coordinate)
{
    return (int)(coordinate * (float)view->tile);
}

static void draw_item_markers(SDL_Surface *screen, const GameState *state, const GameView *view)
{
    int i;
    for (i = 0; i < state->keys_total; ++i) {
        if (!state->keys[i].taken) {
            int x = view->ox + world_pixel(view, (float)(state->keys[i].tile % state->maze.cols) + 0.5f);
            int y = view->oy + world_pixel(view, (float)(state->keys[i].tile / state->maze.cols) + 0.5f);
            draw_circle(screen, x, y, view->tile / 5, color_active);
            draw_text(screen, x - 2, y - 5, "K", 1, color_background);
        }
    }
    for (i = 0; i < GAME_MAX_FUSES; ++i) {
        if (state->fuses[i].tile && !state->fuses[i].taken) {
            int x = view->ox + world_pixel(view, (float)(state->fuses[i].tile % state->maze.cols) + 0.5f);
            int y = view->oy + world_pixel(view, (float)(state->fuses[i].tile / state->maze.cols) + 0.5f);
            draw_rect(screen, x - 4, y - 6, 8, 12, color_warning);
            draw_text(screen, x - 2, y - 2, "F", 1, color_background);
        }
    }
    for (i = 0; i < GAME_MAX_RUSTY; ++i) {
        if (state->rusty[i].tile && !state->rusty[i].taken) {
            int x = view->ox + world_pixel(view, (float)(state->rusty[i].tile % state->maze.cols) + 0.5f);
            int y = view->oy + world_pixel(view, (float)(state->rusty[i].tile / state->maze.cols) + 0.5f);
            draw_circle(screen, x, y, view->tile / 6, color_muted);
            draw_text(screen, x - 2, y - 2, "R", 1, color_background);
        }
    }
    for (i = 0; i < state->cells_total; ++i) {
        if (!state->cells[i].taken) {
            int x = view->ox + world_pixel(view, (float)(state->cells[i].tile % state->maze.cols) + 0.5f);
            int y = view->oy + world_pixel(view, (float)(state->cells[i].tile / state->maze.cols) + 0.5f);
            draw_rect(screen, x - 3, y - 5, 6, 10, color_safe);
        }
    }
    for (i = 0; i < state->shards_total; ++i) {
        if (!state->shards[i].taken) {
            int x = view->ox + world_pixel(view, (float)(state->shards[i].tile % state->maze.cols) + 0.5f);
            int y = view->oy + world_pixel(view, (float)(state->shards[i].tile / state->maze.cols) + 0.5f);
            draw_rect(screen, x - 2, y - 2, 4, 4, color_text);
        }
    }
}

static void draw_world(SDL_Surface *screen, const GameState *state, const GameView *view)
{
    int row;
    int col;
    int i;
    SDL_Rect clip;
    clip.x = VIEW_X;
    clip.y = VIEW_Y;
    clip.w = VIEW_W;
    clip.h = VIEW_H;
    SDL_SetClipRect(screen, &clip);
    draw_rect(screen, VIEW_X, VIEW_Y, VIEW_W, VIEW_H, color_background);

    for (row = 0; row < state->maze.rows; ++row) {
        for (col = 0; col < state->maze.cols; ++col) {
            int tile = row * state->maze.cols + col;
            int x = view->ox + col * view->tile;
            int y = view->oy + row * view->tile;
            if (state->maze.walls[tile]) {
                draw_rect(screen, x, y, view->tile, view->tile, color_wall);
                draw_outline(screen, x + 1, y + 1, view->tile - 2, view->tile - 2, color_grid);
            } else {
                draw_rect(screen, x + 1, y + 1, view->tile - 2, view->tile - 2, color_floor);
                if ((row + col) % 2 == 0) draw_rect(screen, x + 2, y + 2, 2, 2, color_grid);
            }
        }
    }

    /* Flashlight rays stop at the same navigation grid used by the game. */
    if (state->light_on && !state->hidden) {
        for (i = -12; i <= 12; ++i) {
            float angle = state->facing + i * 0.052f;
            float distance = 0.0f;
            while (distance < 6.0f) {
                float nx = state->px + cosf(angle) * (distance + 0.16f);
                float ny = state->py + sinf(angle) * (distance + 0.16f);
                int c = (int)floorf(nx);
                int r = (int)floorf(ny);
                if (c < 0 || r < 0 || c >= state->maze.cols || r >= state->maze.rows ||
                    state->nav[r * state->maze.cols + c]) break;
                distance += 0.16f;
            }
            draw_line(screen,
                      view->ox + world_pixel(view, state->px),
                      view->oy + world_pixel(view, state->py),
                      view->ox + world_pixel(view, state->px + cosf(angle) * distance),
                      view->oy + world_pixel(view, state->py + sinf(angle) * distance),
                      color_active);
        }
    }

    for (i = 0; i < state->door_count; ++i) {
        int tile = state->doors[i].tile;
        int x = view->ox + (tile % state->maze.cols) * view->tile;
        int y = view->oy + (tile / state->maze.cols) * view->tile;
        if (!state->doors[i].locked) {
            draw_rect(screen, x + 2, y + 2, view->tile - 4, view->tile - 4, color_floor);
        } else {
            draw_rect(screen, x + 2, y + 2, view->tile - 4, view->tile - 4, color_active);
            draw_outline(screen, x + 3, y + 3, view->tile - 6, view->tile - 6, color_warning);
        }
    }
    for (i = 0; i < state->generator_count; ++i) {
        int tile = state->generators[i].tile;
        int x = view->ox + (tile % state->maze.cols) * view->tile + view->tile / 2;
        int y = view->oy + (tile / state->maze.cols) * view->tile + view->tile / 2;
        draw_rect(screen, x - view->tile / 4, y - view->tile / 4,
                  view->tile / 2, view->tile / 2,
                  state->generators[i].powered ? color_safe : color_warning);
        draw_text(screen, x - 2, y - 2, "G", 1, color_background);
    }
    for (i = 0; i < state->locker_count; ++i) {
        int tile = state->lockers[i].tile;
        int x = view->ox + (tile % state->maze.cols) * view->tile + 3;
        int y = view->oy + (tile / state->maze.cols) * view->tile + 3;
        draw_outline(screen, x, y, view->tile - 6, view->tile - 6, color_muted);
        draw_text(screen, x + 3, y + 3, "L", 1, color_muted);
    }

    {
        int tile = state->maze.exit;
        int x = view->ox + (tile % state->maze.cols) * view->tile + 3;
        int y = view->oy + (tile / state->maze.cols) * view->tile + 3;
        draw_rect(screen, x, y, view->tile - 6, view->tile - 6,
                  state->exit_open ? color_safe : color_warning);
        draw_text(screen, x + 2, y + 2, state->exit_open ? "EXIT" : "SEALED", 1, color_background);
    }
    draw_item_markers(screen, state, view);

    for (i = 0; i < state->monster_count; ++i) {
        int x = view->ox + world_pixel(view, state->monsters[i].x);
        int y = view->oy + world_pixel(view, state->monsters[i].y);
        draw_circle(screen, x, y, view->tile / 3, color_warning);
        draw_rect(screen, x - 3, y - 2, 2, 2, color_background);
        draw_rect(screen, x + 2, y - 2, 2, 2, color_background);
    }
    if (!state->hidden) {
        int x = view->ox + world_pixel(view, state->px);
        int y = view->oy + world_pixel(view, state->py);
        draw_circle(screen, x, y, view->tile / 4 + 2, color_player);
        draw_line(screen, x, y,
                  x + (int)(cosf(state->facing) * view->tile),
                  y + (int)(sinf(state->facing) * view->tile), color_background);
    } else {
        int tile = state->lockers[state->hide_index].tile;
        int x = view->ox + (tile % state->maze.cols) * view->tile + view->tile / 2;
        int y = view->oy + (tile / state->maze.cols) * view->tile + view->tile / 2;
        draw_circle(screen, x, y, view->tile / 5, color_player);
    }
    SDL_SetClipRect(screen, NULL);
    draw_outline(screen, VIEW_X, VIEW_Y, VIEW_W, VIEW_H, color_border);
}

static void draw_map(SDL_Surface *screen, const GameState *state, const GameView *view)
{
    int row;
    int col;
    int i;
    SDL_Rect clip;
    clip.x = VIEW_X;
    clip.y = VIEW_Y;
    clip.w = VIEW_W;
    clip.h = VIEW_H;
    SDL_SetClipRect(screen, &clip);
    draw_rect(screen, VIEW_X, VIEW_Y, VIEW_W, VIEW_H, color_background);
    draw_centered(screen, VIEW_X, VIEW_Y + 8, VIEW_W, "LABYRINTH MAP", 2, color_active);
    for (row = 0; row < state->maze.rows; ++row) {
        for (col = 0; col < state->maze.cols; ++col) {
            int tile = row * state->maze.cols + col;
            int x = view->ox + col * view->tile;
            int y = view->oy + row * view->tile + 20;
            if (state->maze.walls[tile]) draw_rect(screen, x, y, view->tile, view->tile, color_wall);
            else draw_rect(screen, x + 1, y + 1, view->tile - 2, view->tile - 2, color_floor);
        }
    }
    for (i = 0; i < state->keys_total; ++i) {
        if (!state->keys[i].taken) {
            int tile = state->keys[i].tile;
            draw_rect(screen, view->ox + (tile % state->maze.cols) * view->tile + 2,
                      view->oy + (tile / state->maze.cols) * view->tile + 22, 4, 4, color_active);
        }
    }
    for (i = 0; i < state->generator_count; ++i) {
        int tile = state->generators[i].tile;
        draw_rect(screen, view->ox + (tile % state->maze.cols) * view->tile + 2,
                  view->oy + (tile / state->maze.cols) * view->tile + 22, 5, 5,
                  state->generators[i].powered ? color_safe : color_warning);
    }
    {
        int tile = state->maze.exit;
        draw_outline(screen, view->ox + (tile % state->maze.cols) * view->tile + 1,
                     view->oy + (tile / state->maze.cols) * view->tile + 21,
                     view->tile - 2, view->tile - 2, state->exit_open ? color_safe : color_warning);
    }
    {
        int x = view->ox + world_pixel(view, state->px);
        int y = view->oy + world_pixel(view, state->py) + 20;
        draw_circle(screen, x, y, 4, color_player);
    }
    SDL_SetClipRect(screen, NULL);
    draw_outline(screen, VIEW_X, VIEW_Y, VIEW_W, VIEW_H, color_border);
    draw_text(screen, VIEW_X + 12, VIEW_Y + VIEW_H - 22, "SELECT: CLOSE MAP", 1, color_muted);
}

static void draw_bar(SDL_Surface *screen, int x, int y, int width,
                     const char *label, float value, Uint32 color)
{
    char text[64];
    int filled = (int)(value * (float)(width - 4));
    if (filled < 0) filled = 0;
    if (filled > width - 4) filled = width - 4;
    snprintf(text, sizeof(text), "%s %d%%", label, (int)(value * 100.0f + 0.5f));
    draw_text(screen, x, y, text, 1, color_text);
    draw_rect(screen, x, y + 10, width, 7, color_background);
    draw_outline(screen, x, y + 10, width, 7, color_border);
    draw_rect(screen, x + 2, y + 12, filled, 3, color);
}

static void draw_hud(SDL_Surface *screen, const GameState *state)
{
    char text[160];
    int y = SIDE_Y + 18;
    draw_rect(screen, SIDE_X, SIDE_Y, SIDE_W, SIDE_H, color_panel);
    draw_outline(screen, SIDE_X, SIDE_Y, SIDE_W, SIDE_H, color_border);
    draw_text(screen, SIDE_X + 16, y, "TUNG TUNG", 2, color_warning); y += 24;
    draw_text(screen, SIDE_X + 16, y, "SCARY LABYRINTH", 1, color_active); y += 28;
    snprintf(text, sizeof(text), "LEVEL %d  SCORE %d", state->level, state->score);
    draw_text(screen, SIDE_X + 16, y, text, 1, color_text); y += 22;
    snprintf(text, sizeof(text), "LIVES %d  TIME %d", state->lives, (int)state->time);
    draw_text(screen, SIDE_X + 16, y, text, 1, color_text); y += 28;
    snprintf(text, sizeof(text), "KEYS %d/%d", state->keys_collected, state->keys_total);
    draw_text(screen, SIDE_X + 16, y, text, 1, state->keys_collected >= state->keys_total ? color_safe : color_active); y += 20;
    snprintf(text, sizeof(text), "POWER %d/%d", state->power_count, state->generator_count);
    draw_text(screen, SIDE_X + 16, y, text, 1, state->power_count >= state->generator_count ? color_safe : color_warning); y += 20;
    snprintf(text, sizeof(text), "RUSTY %d  FUSE %d/%d", state->rusty_keys, state->fuses_held, state->fuses_total);
    draw_text(screen, SIDE_X + 16, y, text, 1, color_text); y += 28;
    draw_bar(screen, SIDE_X + 16, y, SIDE_W - 32, "BATTERY", state->battery / 100.0f,
             state->light_on ? color_active : color_muted); y += 32;
    draw_bar(screen, SIDE_X + 16, y, SIDE_W - 32, "STAMINA", state->stamina / 100.0f,
             state->exhausted ? color_muted : color_safe); y += 32;
    draw_text(screen, SIDE_X + 16, y, state->light_on ? "LIGHT ON" : "LIGHT OFF", 1, color_active); y += 20;
    if (state->hidden) draw_text(screen, SIDE_X + 16, y, "HIDDEN", 1, color_safe);
    else if (state->crouching) draw_text(screen, SIDE_X + 16, y, "CROUCHED", 1, color_safe);
    y += 30;
    if (state->prompt_type != GAME_PROMPT_NONE && state->mode == GAME_PLAYING) {
        draw_wrapped(screen, SIDE_X + 16, y, SIDE_W - 32, state->prompt, 1, color_active);
        y += 34;
        if (state->prompt_progress > 0.0f) {
            draw_bar(screen, SIDE_X + 16, y, SIDE_W - 32, "USE", state->prompt_progress, color_active);
            y += 32;
        }
    }
    if (state->message_timer > 0.0f && state->message[0] != '\0') {
        draw_wrapped(screen, SIDE_X + 16, SIDE_Y + SIDE_H - 100, SIDE_W - 32,
                     state->message, 1, color_text);
    }
    draw_text(screen, SIDE_X + 16, SIDE_Y + SIDE_H - 48, pad.connected ? "PAD 0: CONNECTED" : "PAD 0: DISCONNECTED", 1,
              pad.connected ? color_safe : color_warning);
}

static void draw_frame(SDL_Surface *screen)
{
    GameView view = make_view(&game);
    draw_rect(screen, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, color_background);
    draw_text(screen, VIEW_X, 24, "TUNG TUNG SCARY - PS3 LABYRINTH", 2, color_text);
    draw_text(screen, VIEW_X, 60, pad.connected ? "DUALSHOCK 3 READY" : "CONNECT DUALSHOCK 3 TO PORT 0", 1,
              pad.connected ? color_safe : color_warning);
    if (game.map_visible) draw_map(screen, &game, &view);
    else draw_world(screen, &game, &view);
    draw_hud(screen, &game);

    if (game.mode == GAME_PAUSED) {
        draw_rect(screen, VIEW_X + 180, VIEW_Y + 220, 580, 140, color_panel);
        draw_outline(screen, VIEW_X + 180, VIEW_Y + 220, 580, 140, color_active);
        draw_centered(screen, VIEW_X + 180, VIEW_Y + 250, 580, "PAUSED", 3, color_active);
        draw_centered(screen, VIEW_X + 180, VIEW_Y + 300, 580, "START TO RESUME", 1, color_text);
    } else if (game.mode == GAME_LEVEL_COMPLETE || game.mode == GAME_OVER || game.mode == GAME_WON) {
        const char *title = game.mode == GAME_LEVEL_COMPLETE ? "LEVEL CLEAR" :
                            game.mode == GAME_WON ? "YOU ESCAPED" : "GAME OVER";
        draw_rect(screen, VIEW_X + 150, VIEW_Y + 210, 640, 170, color_panel);
        draw_outline(screen, VIEW_X + 150, VIEW_Y + 210, 640, 170, color_active);
        draw_centered(screen, VIEW_X + 150, VIEW_Y + 240, 640, title, 3, color_active);
        draw_centered(screen, VIEW_X + 150, VIEW_Y + 300, 640, "CROSS OR START TO CONTINUE", 1, color_text);
    }
    draw_text(screen, VIEW_X, SCREEN_HEIGHT - 60, "LS MOVE  RS AIM  L1 RUN  L2 CROUCH  CROSS USE  TRI LIGHT  SELECT MAP  START PAUSE  PS EXIT", 1, color_muted);
}

static void system_callback(u64 status, u64 param, void *user_data)
{
    (void)param;
    (void)user_data;
    if (status == SYSUTIL_EXIT_GAME) running = 0;
}

int main(int argc, char **argv)
{
    SDL_Surface *screen;
    int callback_registered = 0;
    int pad_ready = 0;
    Uint32 previous_ticks;
    (void)argc;
    (void)argv;

    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    screen = SDL_SetVideoMode(SCREEN_WIDTH, SCREEN_HEIGHT, 32,
                              SDL_FULLSCREEN | SDL_HWSURFACE | SDL_DOUBLEBUF);
    if (screen == NULL) {
        fprintf(stderr, "SDL_SetVideoMode failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }
    gcmSetFlipMode(GCM_FLIP_VSYNC);
    init_colors(screen);
    game_init(&game, 1, (unsigned int)SDL_GetTicks());
    memset(&padinfo, 0, sizeof(padinfo));
    memset(&paddata, 0, sizeof(paddata));
    clear_input(&pad);
    if (ioPadInit(7) == PAD_OK) {
        pad_ready = 1;
        pad_initialized = 1;
    } else {
        fprintf(stderr, "ioPadInit(7) failed\n");
    }
    if (sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, system_callback, NULL) == SYSUTIL_OK) {
        callback_registered = 1;
    } else {
        fprintf(stderr, "sysUtilRegisterCallback failed\n");
    }
    running = 1;
    previous_ticks = SDL_GetTicks();
    while (running) {
        Uint32 now;
        float dt;
        GameInput input;
        sysUtilCheckCallback();
        if (!running) break;
        while (SDL_PollEvent(&sdl_event)) {
            if (sdl_event.type == SDL_QUIT) running = 0;
        }
        if (!running) break;
        read_controller(&pad);
        make_game_input(&input);
        now = SDL_GetTicks();
        dt = (float)(now - previous_ticks) / 1000.0f;
        previous_ticks = now;
        if (dt <= 0.0f || dt > 0.25f) dt = 1.0f / 60.0f;
        game_update(&game, dt, &input);
        if (SDL_LockSurface(screen) < 0) {
            fprintf(stderr, "SDL_LockSurface failed: %s\n", SDL_GetError());
            running = 0;
            break;
        }
        draw_frame(screen);
        SDL_UnlockSurface(screen);
        if (SDL_Flip(screen) != 0) {
            fprintf(stderr, "SDL_Flip failed: %s\n", SDL_GetError());
            running = 0;
            break;
        }
    }
    if (callback_registered) (void)sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);
    if (pad_ready) (void)ioPadEnd();
    pad_initialized = 0;
    SDL_Quit();
    return 0;
}
