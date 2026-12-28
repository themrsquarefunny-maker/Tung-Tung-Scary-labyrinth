#ifndef TUNG_TUNG_PS3_RENDER_H
#define TUNG_TUNG_PS3_RENDER_H

#include <SDL.h>
#include "game.h"

void render_init(SDL_Surface *screen);
void render_frame(SDL_Surface *screen, const GameState *game, int pad_connected, Uint32 ticks);

#endif
