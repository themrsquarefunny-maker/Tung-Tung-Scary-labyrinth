/* PS3 presentation, DualShock 3 input and the main loop. Game rules are in game.c. */
#define SDL_MAIN_HANDLED

#include <stdio.h>
#include <string.h>

#include <SDL.h>
#include <io/pad.h>
#include <rsx/gcm_sys.h>
#include <sys/process.h>
#include <sysutil/sysutil.h>

#include "game.h"
#include "render.h"

#define SCREEN_WIDTH 1280
#define SCREEN_HEIGHT 720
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

static padInfo padinfo;
static padData paddata;
static SDL_Event sdl_event;
static PadState pad;
static GameState game;
static int pad_initialized = 0;
static volatile int running = 1;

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

/* An empty PSL1GHT packet is not a button release; retain the last packet. */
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
    memset(input, 0, sizeof(*input));
    if (pad.buttons & INPUT_LEFT) lx -= 1.0f;
    if (pad.buttons & INPUT_RIGHT) lx += 1.0f;
    if (pad.buttons & INPUT_UP) ly -= 1.0f;
    if (pad.buttons & INPUT_DOWN) ly += 1.0f;
    input->move_x = lx < -1.0f ? -1.0f : lx > 1.0f ? 1.0f : lx;
    input->move_y = ly < -1.0f ? -1.0f : ly > 1.0f ? 1.0f : ly;
    input->aim_x = analog_axis(pad.ana_r_h);
    input->aim_y = analog_axis(pad.ana_r_v);
    input->sprint = (pad.buttons & (INPUT_L1 | INPUT_R1)) != 0U;
    input->crouch_held = (pad.buttons & INPUT_L2) != 0U;
    input->interact_held = (pad.buttons & INPUT_CROSS) != 0U;
    input->interact_pressed = (pressed & INPUT_CROSS) != 0U;
    input->light_pressed = (pressed & INPUT_TRIANGLE) != 0U;
    input->map_pressed = (pressed & INPUT_SELECT) != 0U;
    input->pause_pressed = (pressed & (INPUT_START | INPUT_R3)) != 0U;
    pad.previous_buttons = pad.buttons;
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
    render_init(screen);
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
    if (sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, system_callback, NULL) == SYSUTIL_OK)
        callback_registered = 1;
    else
        fprintf(stderr, "sysUtilRegisterCallback failed\n");

    running = 1;
    previous_ticks = SDL_GetTicks();
    while (running) {
        Uint32 now;
        float dt;
        GameInput input;
        sysUtilCheckCallback();
        if (!running) break;
        while (SDL_PollEvent(&sdl_event)) if (sdl_event.type == SDL_QUIT) running = 0;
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
        render_frame(screen, &game, pad.connected, now);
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
