/*
 * PS3 DualShock 3 input prototype for PSL1GHT + SDL 1.2 (2D).
 *
 * The Android application is deliberately not involved in this file. All
 * controller state and drawing state is static; no heap allocation is needed
 * by the frame loop. The left stick/D-pad move the main object, the right
 * stick moves the target, and the buttons change visible object properties.
 */

#define SDL_MAIN_HANDLED

#include <stdio.h>
#include <string.h>

#include <SDL.h>
#include <io/pad.h>
#include <rsx/gcm_sys.h>
#include <sys/process.h>
#include <sysutil/sysutil.h>

#define SCREEN_WIDTH 1280
#define SCREEN_HEIGHT 720

#define PLAYFIELD_X 32
#define PLAYFIELD_Y 120
#define PLAYFIELD_W 780
#define PLAYFIELD_H 285

#define SIDE_X 836
#define SIDE_Y 120
#define SIDE_W 412
#define SIDE_H 285

#define GRID_X 32
#define GRID_Y 425
#define GRID_CELL_W 160
#define GRID_CELL_H 38
#define GRID_GAP_X 16
#define GRID_GAP_Y 12
#define GRID_COLUMNS 7

#define ANALOG_CENTER 128
#define ANALOG_DEADZONE 15
#define OBJECT_BASE_SIZE 24
#define TARGET_SIZE 20

/* Digital input bits are kept separate from the PSL1GHT bitfield names. */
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

/* Required process parameters for a PSL1GHT PPU executable. */
SYS_PROCESS_PARAM(1001, 0x100000);

typedef struct {
    unsigned int buttons;
    unsigned int ana_l_h;
    unsigned int ana_l_v;
    unsigned int ana_r_h;
    unsigned int ana_r_v;
} InputState;

typedef struct {
    int x;
    int y;
    int target_x;
    int target_y;
    int size_index;
    int color_index;
    int shade;
    int speed;
    int paused;
    int show_target;
    int jump_ticks;
    int was_touching;
    int pad_ready;
    int pad_connected;
    unsigned int previous_buttons;
    InputState input;
    const char *last_action;
    char scratch[32];
} AppState;

typedef struct {
    unsigned int mask;
    const char *label;
} ButtonIndicator;

/* PSL1GHT buffers are reused on every frame, just like the application state. */
static padInfo padinfo;
static padData paddata;
static SDL_Event sdl_event;
static AppState app;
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
static Uint32 color_target;
static Uint32 object_colors[4][4];

/* A small 3x5 font keeps the prototype self-contained (no font asset or TTF). */
typedef struct {
    char code;
    unsigned char rows[5];
} FontGlyph;

static const FontGlyph font_glyphs[] = {
    {' ', {0, 0, 0, 0, 0}},
    {'A', {2, 5, 7, 5, 5}},
    {'B', {6, 5, 6, 5, 6}},
    {'C', {3, 4, 4, 4, 3}},
    {'D', {6, 5, 5, 5, 6}},
    {'E', {7, 4, 6, 4, 7}},
    {'F', {7, 4, 6, 4, 4}},
    {'G', {3, 4, 5, 5, 3}},
    {'H', {5, 5, 7, 5, 5}},
    {'I', {7, 2, 2, 2, 7}},
    {'J', {1, 1, 1, 5, 2}},
    {'K', {5, 5, 6, 5, 5}},
    {'L', {4, 4, 4, 4, 7}},
    {'M', {5, 7, 7, 5, 5}},
    {'N', {6, 5, 5, 5, 5}},
    {'O', {2, 5, 5, 5, 2}},
    {'P', {6, 5, 6, 4, 4}},
    {'Q', {2, 5, 5, 7, 3}},
    {'R', {6, 5, 6, 5, 5}},
    {'S', {3, 4, 2, 1, 6}},
    {'T', {7, 2, 2, 2, 2}},
    {'U', {5, 5, 5, 5, 7}},
    {'V', {5, 5, 5, 5, 2}},
    {'W', {5, 5, 7, 7, 5}},
    {'X', {5, 5, 2, 5, 5}},
    {'Y', {5, 5, 2, 2, 2}},
    {'Z', {7, 1, 2, 4, 7}},
    {'0', {7, 5, 5, 5, 7}},
    {'1', {2, 6, 2, 2, 7}},
    {'2', {6, 1, 2, 4, 7}},
    {'3', {6, 1, 2, 1, 6}},
    {'4', {5, 5, 7, 1, 1}},
    {'5', {7, 4, 6, 1, 6}},
    {'6', {3, 4, 7, 5, 7}},
    {'7', {7, 1, 2, 2, 2}},
    {'8', {7, 5, 7, 5, 7}},
    {'9', {7, 5, 7, 1, 6}},
    {':', {0, 2, 0, 2, 0}},
    {'/', {1, 1, 2, 4, 4}},
    {'+', {0, 2, 7, 2, 0}},
    {'-', {0, 0, 7, 0, 0}},
    {'.', {0, 0, 0, 0, 2}},
    {'?', {6, 1, 2, 0, 2}}
};

static const ButtonIndicator button_indicators[] = {
    {INPUT_UP, "UP"},
    {INPUT_DOWN, "DOWN"},
    {INPUT_LEFT, "LEFT"},
    {INPUT_RIGHT, "RIGHT"},
    {INPUT_CROSS, "CROSS"},
    {INPUT_CIRCLE, "CIRCLE"},
    {INPUT_SQUARE, "SQUARE"},
    {INPUT_TRIANGLE, "TRIANGLE"},
    {INPUT_L1, "L1"},
    {INPUT_R1, "R1"},
    {INPUT_L2, "L2"},
    {INPUT_R2, "R2"},
    {INPUT_L3, "L3"},
    {INPUT_R3, "R3"},
    {INPUT_START, "START"},
    {INPUT_SELECT, "SELECT"}
};

static const unsigned char *glyph_rows(char code)
{
    unsigned int i;

    if (code >= 'a' && code <= 'z') {
        code = (char)(code - 'a' + 'A');
    }
    for (i = 0; i < sizeof(font_glyphs) / sizeof(font_glyphs[0]); ++i) {
        if (font_glyphs[i].code == code) {
            return font_glyphs[i].rows;
        }
    }
    return font_glyphs[0].rows;
}

static void draw_rect(SDL_Surface *surface, int x, int y, int w, int h,
                      Uint32 color)
{
    SDL_Rect rect;

    rect.x = (Sint16)x;
    rect.y = (Sint16)y;
    rect.w = (Uint16)w;
    rect.h = (Uint16)h;
    (void)SDL_FillRect(surface, &rect, color);
}

static void draw_outline(SDL_Surface *surface, int x, int y, int w, int h,
                         Uint32 color)
{
    draw_rect(surface, x, y, w, 2, color);
    draw_rect(surface, x, y + h - 2, w, 2, color);
    draw_rect(surface, x, y, 2, h, color);
    draw_rect(surface, x + w - 2, y, 2, h, color);
}

static void draw_char(SDL_Surface *surface, int x, int y, char code,
                      int scale, Uint32 color)
{
    const unsigned char *rows = glyph_rows(code);
    int row;
    int column;

    for (row = 0; row < 5; ++row) {
        for (column = 0; column < 3; ++column) {
            if ((rows[row] & (1U << (2 - column))) != 0U) {
                draw_rect(surface, x + column * scale, y + row * scale,
                          scale, scale, color);
            }
        }
    }
}

static void draw_text(SDL_Surface *surface, int x, int y, const char *text,
                      int scale, Uint32 color)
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

    while (text[length] != '\0') {
        ++length;
    }
    if (length == 0) {
        return 0;
    }
    return length * 4 * scale - scale;
}

static void draw_text_centered(SDL_Surface *surface, int x, int y, int w,
                               int h, const char *text, int scale,
                               Uint32 color)
{
    int text_w = text_width(text, scale);
    int text_h = 5 * scale;

    draw_text(surface, x + (w - text_w) / 2, y + (h - text_h) / 2,
              text, scale, color);
}

/* Format small non-negative integers without snprintf or a heap buffer. */
static void format_uint(unsigned int value, char *out)
{
    char reversed[10];
    unsigned int count = 0;
    unsigned int i = 0;

    do {
        reversed[count++] = (char)('0' + (value % 10U));
        value /= 10U;
    } while (value != 0U && count < sizeof(reversed));

    while (count > 0U) {
        out[i++] = reversed[--count];
    }
    out[i] = '\0';
}

static int clamp_int(int value, int minimum, int maximum)
{
    if (value < minimum) {
        return minimum;
    }
    if (value > maximum) {
        return maximum;
    }
    return value;
}

static int object_size(const AppState *state)
{
    return OBJECT_BASE_SIZE + state->size_index * 12;
}

static void clamp_object_position(AppState *state)
{
    int size = object_size(state);
    int minimum_x = PLAYFIELD_X + 4;
    int minimum_y = PLAYFIELD_Y + 4;
    int maximum_x = PLAYFIELD_X + PLAYFIELD_W - size - 4;
    int maximum_y = PLAYFIELD_Y + PLAYFIELD_H - size - 4;

    state->x = clamp_int(state->x, minimum_x, maximum_x);
    state->y = clamp_int(state->y, minimum_y, maximum_y);
}

static void reset_object(AppState *state)
{
    int size = object_size(state);

    state->x = PLAYFIELD_X + (PLAYFIELD_W - size) / 2;
    state->y = PLAYFIELD_Y + (PLAYFIELD_H - size) / 2;
    state->jump_ticks = 0;
}

static void reset_target(AppState *state)
{
    state->target_x = PLAYFIELD_X + PLAYFIELD_W / 2 - TARGET_SIZE / 2 + 170;
    state->target_y = PLAYFIELD_Y + PLAYFIELD_H / 2 - TARGET_SIZE / 2;
    state->target_x = clamp_int(state->target_x, PLAYFIELD_X + 4,
                                PLAYFIELD_X + PLAYFIELD_W - TARGET_SIZE - 4);
    state->target_y = clamp_int(state->target_y, PLAYFIELD_Y + 4,
                                PLAYFIELD_Y + PLAYFIELD_H - TARGET_SIZE - 4);
}

static void init_colors(SDL_Surface *screen)
{
    static const unsigned char base_colors[4][3] = {
        {240, 80, 80},
        {80, 200, 255},
        {240, 200, 80},
        {180, 100, 240}
    };
    int color;
    int shade;

    color_background = SDL_MapRGB(screen->format, 8, 12, 24);
    color_panel = SDL_MapRGB(screen->format, 24, 34, 52);
    color_grid = SDL_MapRGB(screen->format, 38, 52, 72);
    color_border = SDL_MapRGB(screen->format, 60, 80, 105);
    color_text = SDL_MapRGB(screen->format, 235, 240, 248);
    color_muted = SDL_MapRGB(screen->format, 130, 150, 170);
    color_active = SDL_MapRGB(screen->format, 240, 180, 40);
    color_warning = SDL_MapRGB(screen->format, 240, 90, 90);
    color_target = SDL_MapRGB(screen->format, 80, 240, 160);

    /* Four hues times four brightness levels, prepared before the loop. */
    for (color = 0; color < 4; ++color) {
        for (shade = 0; shade < 4; ++shade) {
            unsigned int factor = 64U + (unsigned int)shade * 64U;
            unsigned int red = (unsigned int)base_colors[color][0] * factor / 255U;
            unsigned int green = (unsigned int)base_colors[color][1] * factor / 255U;
            unsigned int blue = (unsigned int)base_colors[color][2] * factor / 255U;

            if (red > 255U) red = 255U;
            if (green > 255U) green = 255U;
            if (blue > 255U) blue = 255U;
            object_colors[color][shade] = SDL_MapRGB(screen->format,
                                                     (Uint8)red, (Uint8)green,
                                                     (Uint8)blue);
        }
    }
}

static void clear_input(InputState *input)
{
    input->buttons = 0U;
    input->ana_l_h = ANALOG_CENTER;
    input->ana_l_v = ANALOG_CENTER;
    input->ana_r_h = ANALOG_CENTER;
    input->ana_r_v = ANALOG_CENTER;
}

static void init_app(AppState *state, SDL_Surface *screen)
{
    memset(state, 0, sizeof(*state));
    init_colors(screen);
    clear_input(&state->input);
    state->speed = 1;
    state->shade = 2;
    state->show_target = 1;
    state->last_action = "READY: PRESS A CONTROL";
    reset_object(state);
    reset_target(state);
}

static void controller_disconnected(AppState *state)
{
    state->pad_connected = 0;
    clear_input(&state->input);
    state->previous_buttons = 0U;
}

/*
 * Read port 0 only after checking its status. PSL1GHT zero-fills padData when
 * there is no new input, so a zero-length packet deliberately retains the
 * previous state instead of making a held button appear released.
 */
static void read_controller(AppState *state)
{
    if (!pad_initialized) {
        controller_disconnected(state);
        return;
    }
    if (ioPadGetInfo(&padinfo) != PAD_OK) {
        controller_disconnected(state);
        return;
    }
    if (padinfo.status[0] == 0) {
        controller_disconnected(state);
        return;
    }

    state->pad_connected = 1;
    if (ioPadGetData(0, &paddata) != PAD_OK) {
        controller_disconnected(state);
        return;
    }
    if (paddata.len <= 0) {
        return;
    }

    state->input.buttons = 0U;
    if (paddata.BTN_UP) state->input.buttons |= INPUT_UP;
    if (paddata.BTN_DOWN) state->input.buttons |= INPUT_DOWN;
    if (paddata.BTN_LEFT) state->input.buttons |= INPUT_LEFT;
    if (paddata.BTN_RIGHT) state->input.buttons |= INPUT_RIGHT;
    if (paddata.BTN_CROSS) state->input.buttons |= INPUT_CROSS;
    if (paddata.BTN_CIRCLE) state->input.buttons |= INPUT_CIRCLE;
    if (paddata.BTN_SQUARE) state->input.buttons |= INPUT_SQUARE;
    if (paddata.BTN_TRIANGLE) state->input.buttons |= INPUT_TRIANGLE;
    if (paddata.BTN_L1) state->input.buttons |= INPUT_L1;
    if (paddata.BTN_R1) state->input.buttons |= INPUT_R1;
    if (paddata.BTN_L2) state->input.buttons |= INPUT_L2;
    if (paddata.BTN_R2) state->input.buttons |= INPUT_R2;
    if (paddata.BTN_L3) state->input.buttons |= INPUT_L3;
    if (paddata.BTN_R3) state->input.buttons |= INPUT_R3;
    if (paddata.BTN_START) state->input.buttons |= INPUT_START;
    if (paddata.BTN_SELECT) state->input.buttons |= INPUT_SELECT;

    state->input.ana_l_h = (unsigned int)paddata.ANA_L_H;
    state->input.ana_l_v = (unsigned int)paddata.ANA_L_V;
    state->input.ana_r_h = (unsigned int)paddata.ANA_R_H;
    state->input.ana_r_v = (unsigned int)paddata.ANA_R_V;
}

/* Convert a raw stick value to -100..100 with a +/-15 center deadzone. */
static int analog_axis(unsigned int raw)
{
    int delta = (int)(raw & 0xffU) - ANALOG_CENTER;

    if (delta > ANALOG_DEADZONE) {
        return 1 + (((delta - ANALOG_DEADZONE - 1) * 99) /
                    (127 - ANALOG_DEADZONE - 1));
    }
    if (delta < -ANALOG_DEADZONE) {
        return -1 - (((-delta - ANALOG_DEADZONE - 1) * 99) /
                     (128 - ANALOG_DEADZONE - 1));
    }
    return 0;
}

static int analog_step(unsigned int raw, int speed)
{
    int axis = analog_axis(raw);
    int step;

    if (axis == 0) {
        return 0;
    }
    step = (axis * speed) / 100;
    if (step == 0) {
        step = (axis > 0 ? 1 : -1) * speed;
    }
    return step;
}

static void handle_actions(AppState *state)
{
    unsigned int pressed = state->input.buttons & ~state->previous_buttons;

    /* Pause controls remain responsive while the game is paused. */
    if ((pressed & INPUT_START) != 0U) {
        state->paused = !state->paused;
        state->last_action = state->paused ? "START: PAUSED" : "START: RESUMED";
    } else if ((pressed & INPUT_R3) != 0U) {
        state->paused = !state->paused;
        state->last_action = state->paused ? "R3: PAUSED" : "R3: RESUMED";
    }

    if ((pressed & INPUT_L3) != 0U) {
        state->show_target = !state->show_target;
        state->last_action = state->show_target ? "L3: TARGET SHOWN" :
                                                  "L3: TARGET HIDDEN";
    }
    if ((pressed & INPUT_SELECT) != 0U) {
        reset_target(state);
        state->last_action = "SELECT: TARGET RESET";
    }

    if (!state->paused) {
        if ((pressed & INPUT_CROSS) != 0U) {
            state->jump_ticks = 12;
            state->last_action = "CROSS: JUMP";
        }
        if ((pressed & INPUT_CIRCLE) != 0U) {
            reset_object(state);
            state->last_action = "CIRCLE: RESET";
        }
        if ((pressed & INPUT_SQUARE) != 0U) {
            state->size_index = (state->size_index + 1) % 3;
            clamp_object_position(state);
            state->last_action = "SQUARE: SIZE";
        }
        if ((pressed & INPUT_TRIANGLE) != 0U) {
            state->color_index = (state->color_index + 1) % 4;
            state->last_action = "TRIANGLE: COLOR";
        }
        if ((pressed & INPUT_L1) != 0U && state->speed > 1) {
            --state->speed;
            state->last_action = "L1: SLOWER";
        }
        if ((pressed & INPUT_R1) != 0U && state->speed < 4) {
            ++state->speed;
            state->last_action = "R1: FASTER";
        }
        if ((pressed & INPUT_L2) != 0U && state->shade > 0) {
            --state->shade;
            state->last_action = "L2: DARKER";
        }
        if ((pressed & INPUT_R2) != 0U && state->shade < 3) {
            ++state->shade;
            state->last_action = "R2: BRIGHTER";
        }
    }

    state->previous_buttons = state->input.buttons;
}

static void update_movement(AppState *state)
{
    int dx = 0;
    int dy = 0;
    int size = object_size(state);
    int maximum_x;
    int maximum_y;

    if (state->paused) {
        return;
    }

    if ((state->input.buttons & INPUT_LEFT) != 0U) dx -= state->speed;
    if ((state->input.buttons & INPUT_RIGHT) != 0U) dx += state->speed;
    if ((state->input.buttons & INPUT_UP) != 0U) dy -= state->speed;
    if ((state->input.buttons & INPUT_DOWN) != 0U) dy += state->speed;

    dx += analog_step(state->input.ana_l_h, state->speed);
    dy += analog_step(state->input.ana_l_v, state->speed);

    maximum_x = PLAYFIELD_X + PLAYFIELD_W - size - 4;
    maximum_y = PLAYFIELD_Y + PLAYFIELD_H - size - 4;
    state->x = clamp_int(state->x + dx, PLAYFIELD_X + 4, maximum_x);
    state->y = clamp_int(state->y + dy, PLAYFIELD_Y + 4, maximum_y);

    if (state->show_target) {
        state->target_x += analog_step(state->input.ana_r_h, state->speed);
        state->target_y += analog_step(state->input.ana_r_v, state->speed);
        state->target_x = clamp_int(state->target_x, PLAYFIELD_X + 4,
                                    PLAYFIELD_X + PLAYFIELD_W - TARGET_SIZE - 4);
        state->target_y = clamp_int(state->target_y, PLAYFIELD_Y + 4,
                                    PLAYFIELD_Y + PLAYFIELD_H - TARGET_SIZE - 4);
    }

    if (state->jump_ticks > 0) {
        --state->jump_ticks;
    }
}

static int rectangles_overlap(int ax, int ay, int aw, int ah,
                              int bx, int by, int bw, int bh)
{
    return ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by;
}

static void update_touch(AppState *state)
{
    int touching = 0;

    if (state->show_target) {
        touching = rectangles_overlap(state->x, state->y, object_size(state),
                                      object_size(state), state->target_x,
                                      state->target_y, TARGET_SIZE, TARGET_SIZE);
    }
    if (touching && !state->was_touching) {
        state->last_action = "TOUCH: TARGET HIT";
    }
    state->was_touching = touching;
}

static int jump_offset(const AppState *state)
{
    int phase;

    if (state->jump_ticks <= 0) {
        return 0;
    }
    phase = 12 - state->jump_ticks;
    if (phase <= 6) {
        return phase * 4;
    }
    return (12 - phase) * 4;
}

static void draw_playfield(SDL_Surface *screen, AppState *state)
{
    int i;
    int size = object_size(state);
    int object_y = state->y - jump_offset(state);
    Uint32 object_color = object_colors[state->color_index][state->shade];

    /* Keep the jump animation inside the playfield as well as the base position. */
    if (object_y < PLAYFIELD_Y + 4) {
        object_y = PLAYFIELD_Y + 4;
    }

    draw_rect(screen, PLAYFIELD_X, PLAYFIELD_Y, PLAYFIELD_W, PLAYFIELD_H,
              color_panel);
    for (i = 1; i < 8; ++i) {
        draw_rect(screen, PLAYFIELD_X + i * PLAYFIELD_W / 8, PLAYFIELD_Y,
                  1, PLAYFIELD_H, color_grid);
    }
    for (i = 1; i < 4; ++i) {
        draw_rect(screen, PLAYFIELD_X, PLAYFIELD_Y + i * PLAYFIELD_H / 4,
                  PLAYFIELD_W, 1, color_grid);
    }
    draw_outline(screen, PLAYFIELD_X, PLAYFIELD_Y, PLAYFIELD_W, PLAYFIELD_H,
                 color_border);
    draw_text(screen, PLAYFIELD_X + 16, PLAYFIELD_Y + 12,
              "LEFT STICK + D-PAD: MOVE", 2, color_muted);

    if (state->show_target) {
        draw_rect(screen, state->target_x, state->target_y,
                  TARGET_SIZE, TARGET_SIZE, color_target);
        draw_outline(screen, state->target_x, state->target_y,
                     TARGET_SIZE, TARGET_SIZE,
                     state->was_touching ? color_active : color_text);
    }

    draw_rect(screen, state->x, object_y, size, size, object_color);
    draw_outline(screen, state->x, object_y, size, size, color_text);
}

static void draw_analog_row(SDL_Surface *screen, AppState *state, int x, int y,
                            const char *label, unsigned int value)
{
    int bar_width;

    if (value > 255U) {
        value = 255U;
    }
    draw_text(screen, x, y, label, 3, color_text);
    format_uint(value, state->scratch);
    draw_text(screen, x + 48, y, state->scratch, 3, color_text);
    draw_rect(screen, x + 120, y + 3, 260, 12, color_border);
    bar_width = (int)(value * 260U / 255U);
    if (bar_width > 0) {
        draw_rect(screen, x + 120, y + 3, bar_width, 12, color_active);
    }
}

static void draw_side_panel(SDL_Surface *screen, AppState *state)
{
    int x = SIDE_X + 20;

    draw_rect(screen, SIDE_X, SIDE_Y, SIDE_W, SIDE_H, color_panel);
    draw_outline(screen, SIDE_X, SIDE_Y, SIDE_W, SIDE_H, color_border);
    draw_text(screen, x, SIDE_Y + 18, "ANALOG INPUT", 3, color_text);

    draw_analog_row(screen, state, x, SIDE_Y + 60, "LX", state->input.ana_l_h);
    draw_analog_row(screen, state, x, SIDE_Y + 105, "LY", state->input.ana_l_v);
    draw_analog_row(screen, state, x, SIDE_Y + 150, "RX", state->input.ana_r_h);
    draw_analog_row(screen, state, x, SIDE_Y + 195, "RY", state->input.ana_r_v);

    draw_text(screen, x, SIDE_Y + 230, "SIZE", 2, color_muted);
    format_uint((unsigned int)(state->size_index + 1), state->scratch);
    draw_text(screen, x + 42, SIDE_Y + 230, state->scratch, 2, color_text);
    draw_text(screen, x + 112, SIDE_Y + 230, "SPEED", 2, color_muted);
    format_uint((unsigned int)state->speed, state->scratch);
    draw_text(screen, x + 166, SIDE_Y + 230, state->scratch, 2, color_text);
    draw_text(screen, x + 236, SIDE_Y + 230, "LIGHT", 2, color_muted);
    format_uint((unsigned int)(state->shade + 1), state->scratch);
    draw_text(screen, x + 292, SIDE_Y + 230, state->scratch, 2, color_text);
    draw_text(screen, x, SIDE_Y + 252, "DEADZONE 15", 2, color_muted);
}

static void draw_indicator(SDL_Surface *screen, int index, AppState *state)
{
    int column = index % GRID_COLUMNS;
    int row = index / GRID_COLUMNS;
    int x = GRID_X + column * (GRID_CELL_W + GRID_GAP_X);
    int y = GRID_Y + row * (GRID_CELL_H + GRID_GAP_Y);
    int pressed = state->pad_connected &&
                  (state->input.buttons & button_indicators[index].mask) != 0U;
    Uint32 fill = pressed ? color_active : color_panel;
    Uint32 border = pressed ? color_active : color_border;
    Uint32 text = pressed ? color_background : color_text;

    draw_rect(screen, x, y, GRID_CELL_W, GRID_CELL_H, fill);
    draw_outline(screen, x, y, GRID_CELL_W, GRID_CELL_H, border);
    draw_text_centered(screen, x, y, GRID_CELL_W, GRID_CELL_H,
                       button_indicators[index].label, 2, text);
}

static void draw_grid(SDL_Surface *screen, AppState *state)
{
    unsigned int i;
    int ps_x = GRID_X + 2 * (GRID_CELL_W + GRID_GAP_X);
    int ps_y = GRID_Y + 2 * (GRID_CELL_H + GRID_GAP_Y);

    for (i = 0; i < sizeof(button_indicators) / sizeof(button_indicators[0]); ++i) {
        draw_indicator(screen, (int)i, state);
    }

    /* The PS button is a system event, not a padData digital bit. */
    draw_rect(screen, ps_x, ps_y, GRID_CELL_W, GRID_CELL_H, color_panel);
    draw_outline(screen, ps_x, ps_y, GRID_CELL_W, GRID_CELL_H, color_border);
    draw_text_centered(screen, ps_x, ps_y, GRID_CELL_W, GRID_CELL_H,
                       "PS: EXIT", 2, color_muted);
}

static void draw_status(SDL_Surface *screen, AppState *state)
{
    const char *status;
    Uint32 color = color_text;

    if (!state->pad_ready) {
        status = "PAD INIT ERROR";
        color = color_warning;
    } else if (!state->pad_connected) {
        status = "PAD 0: DISCONNECTED";
        color = color_warning;
    } else if (state->paused) {
        status = "PAD 0: CONNECTED - PAUSED";
    } else {
        status = "PAD 0: CONNECTED";
    }
    draw_text(screen, 32, 76, status, 3, color);
}

static void draw_frame(SDL_Surface *screen, AppState *state)
{
    (void)SDL_FillRect(screen, NULL, color_background);
    draw_text(screen, 32, 22, "PS3 DUALSHOCK 3 TEST", 4, color_text);
    draw_status(screen, state);
    draw_playfield(screen, state);
    draw_side_panel(screen, state);
    draw_grid(screen, state);

    draw_text(screen, 32, 590, state->last_action, 3, color_active);
    draw_text(screen, 32, 625,
              "LEFT STICK/D-PAD: MOVE   RIGHT STICK: TARGET", 2, color_muted);
    draw_text(screen, 32, 650,
              "CROSS: JUMP  CIRCLE: RESET  SQUARE: SIZE  TRIANGLE: COLOR",
              2, color_muted);
    draw_text(screen, 32, 675,
              "L1/R1: SPEED  L2/R2: LIGHT  START: PAUSE  PS: EXIT",
              2, color_muted);
}

static void system_callback(u64 status, u64 param, void *user_data)
{
    (void)param;
    (void)user_data;

    /* Pressing PS on the console produces SYSUTIL_EXIT_GAME. */
    if (status == SYSUTIL_EXIT_GAME) {
        running = 0;
    }
}

int main(int argc, char **argv)
{
    SDL_Surface *screen;
    int callback_registered = 0;
    int pad_ready = 0;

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

    /* SDL's PS3 backend flips through GCM; request vertical-sync flips. */
    gcmSetFlipMode(GCM_FLIP_VSYNC);
    init_app(&app, screen);

    memset(&padinfo, 0, sizeof(padinfo));
    memset(&paddata, 0, sizeof(paddata));

    if (ioPadInit(7) == PAD_OK) {
        pad_ready = 1;
        pad_initialized = 1;
        app.pad_ready = 1;
    } else {
        fprintf(stderr, "ioPadInit(7) failed\n");
    }

    if (sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, system_callback, NULL) ==
        SYSUTIL_OK) {
        callback_registered = 1;
    } else {
        fprintf(stderr, "sysUtilRegisterCallback failed\n");
    }

    running = 1;
    while (running) {
        /* Pump PS/XMB events before reading the controller every frame. */
        sysUtilCheckCallback();
        if (!running) {
            break;
        }

        while (SDL_PollEvent(&sdl_event)) {
            if (sdl_event.type == SDL_QUIT) {
                running = 0;
            }
        }
        if (!running) {
            break;
        }

        read_controller(&app);
        handle_actions(&app);
        update_movement(&app);
        update_touch(&app);

        if (SDL_LockSurface(screen) < 0) {
            fprintf(stderr, "SDL_LockSurface failed: %s\n", SDL_GetError());
            running = 0;
            break;
        }
        draw_frame(screen, &app);
        SDL_UnlockSurface(screen);

        /* Double buffering plus GCM_FLIP_VSYNC keeps presentation tearing-free. */
        if (SDL_Flip(screen) != 0) {
            fprintf(stderr, "SDL_Flip failed: %s\n", SDL_GetError());
            running = 0;
            break;
        }
    }

    if (callback_registered) {
        (void)sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);
    }
    if (pad_ready) {
        (void)ioPadEnd();
    }
    pad_initialized = 0;
    SDL_Quit();
    return 0;
}
