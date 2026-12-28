#include "render.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SCREEN_WIDTH 1280
#define SCREEN_HEIGHT 720
#define TILE_SIZE 56
#define TEX_SIZE 56
#define TEXTURE_VARIANTS 4
#define MASK_W 640
#define MASK_H 360
#define TAU 6.28318530718f
#define CONE_HALF 0.62f
#define AMBIENT_RANGE 1.45f
#define LAMP_RANGE 2.9f

typedef struct {
    Uint32 background;
    Uint32 panel;
    Uint32 border;
    Uint32 text;
    Uint32 muted;
    Uint32 active;
    Uint32 warning;
    Uint32 safe;
    Uint32 player;
} RenderColors;

typedef struct {
    char code;
    unsigned char rows[7];
} FontGlyph;

static RenderColors colors;
static Uint32 floor_textures[TEXTURE_VARIANTS][TEX_SIZE * TEX_SIZE];
static Uint32 wall_textures[TEXTURE_VARIANTS][TEX_SIZE * TEX_SIZE];
static unsigned int texture_state = 0x13579bdfU;
static uint8_t light_mask[MASK_W * MASK_H];
static uint8_t post_factor[SCREEN_WIDTH * SCREEN_HEIGHT];
static uint8_t grain_noise[128 * 128];

/* Compact 5x7 monospace font. The PS3 has no font asset dependency. */
static const FontGlyph font_glyphs[] = {
    {' ', {0, 0, 0, 0, 0, 0, 0}},
    {'A', {0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11}},
    {'B', {0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e}},
    {'C', {0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e}},
    {'D', {0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e}},
    {'E', {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f}},
    {'F', {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10}},
    {'G', {0x0e, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0f}},
    {'H', {0x11, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11}},
    {'I', {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1f}},
    {'J', {0x07, 0x02, 0x02, 0x02, 0x12, 0x12, 0x0c}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
    {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f}},
    {'M', {0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11}},
    {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e}},
    {'P', {0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10}},
    {'Q', {0x0e, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0d}},
    {'R', {0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11}},
    {'S', {0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e}},
    {'T', {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0a, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0a}},
    {'X', {0x11, 0x11, 0x0a, 0x04, 0x0a, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x0a, 0x04, 0x04, 0x04, 0x04}},
    {'Z', {0x1f, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1f}},
    {'0', {0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e}},
    {'1', {0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e}},
    {'2', {0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f}},
    {'3', {0x1f, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0e}},
    {'4', {0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02}},
    {'5', {0x1f, 0x10, 0x1e, 0x01, 0x01, 0x11, 0x0e}},
    {'6', {0x06, 0x08, 0x10, 0x1e, 0x11, 0x11, 0x0e}},
    {'7', {0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e}},
    {'9', {0x0e, 0x11, 0x11, 0x0f, 0x01, 0x02, 0x0c}},
    {':', {0, 0, 0x04, 0, 0x04, 0, 0}},
    {'/', {0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10}},
    {'+', {0, 0x04, 0x04, 0x1f, 0x04, 0x04, 0}},
    {'-', {0, 0, 0, 0x1f, 0, 0, 0}},
    {'.', {0, 0, 0, 0, 0, 0x04, 0x04}},
    {'?', {0x0e, 0x11, 0x01, 0x02, 0x04, 0, 0x04}},
    {'%', {0x19, 0x1a, 0x02, 0x04, 0x08, 0x0b, 0x13}},
    {'!', {0x04, 0x04, 0x04, 0x04, 0x04, 0, 0x04}},
    {',', {0, 0, 0, 0, 0x04, 0x04, 0x08}},
    {'>', {0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}},
    {'<', {0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}},
    {'[', {0x0e, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0e}},
    {']', {0x0e, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0e}},
    {'*', {0, 0x15, 0x0e, 0x1f, 0x0e, 0x15, 0}},
    {'=', {0, 0, 0x1f, 0, 0x1f, 0, 0}},
    {'_', {0, 0, 0, 0, 0, 0, 0x1f}}
};

static unsigned int texture_random(void)
{
    texture_state = texture_state * 1664525U + 1013904223U;
    return texture_state;
}

static float clampf(float value, float low, float high)
{
    return value < low ? low : value > high ? high : value;
}

static int red_of(Uint32 color) { return (int)((color >> 16) & 0xffU); }
static int green_of(Uint32 color) { return (int)((color >> 8) & 0xffU); }
static int blue_of(Uint32 color) { return (int)(color & 0xffU); }

static Uint32 scale_color(Uint32 color, float factor)
{
    int r = (int)(red_of(color) * factor);
    int g = (int)(green_of(color) * factor);
    int b = (int)(blue_of(color) * factor);
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return (color & 0xff000000U) | ((Uint32)r << 16) | ((Uint32)g << 8) | (Uint32)b;
}

static Uint32 blend_colors(Uint32 destination, Uint32 source, float alpha)
{
    int r = red_of(destination) + (int)((red_of(source) - red_of(destination)) * alpha);
    int g = green_of(destination) + (int)((green_of(source) - green_of(destination)) * alpha);
    int b = blue_of(destination) + (int)((blue_of(source) - blue_of(destination)) * alpha);
    if (r < 0) r = 0;
    if (g < 0) g = 0;
    if (b < 0) b = 0;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return (destination & 0xff000000U) | ((Uint32)r << 16) | ((Uint32)g << 8) | (Uint32)b;
}

static void draw_rect(SDL_Surface *screen, int x, int y, int w, int h, Uint32 color)
{
    SDL_Rect rect;
    if (w <= 0 || h <= 0) return;
    rect.x = (Sint16)x;
    rect.y = (Sint16)y;
    rect.w = (Uint16)w;
    rect.h = (Uint16)h;
    (void)SDL_FillRect(screen, &rect, color);
}

static void draw_outline(SDL_Surface *screen, int x, int y, int w, int h, Uint32 color)
{
    draw_rect(screen, x, y, w, 2, color);
    draw_rect(screen, x, y + h - 2, w, 2, color);
    draw_rect(screen, x, y, 2, h, color);
    draw_rect(screen, x + w - 2, y, 2, h, color);
}

static void fill_rect_blend(SDL_Surface *screen, int x, int y, int w, int h,
                            Uint32 color, float alpha)
{
    int x0 = x < 0 ? 0 : x;
    int y0 = y < 0 ? 0 : y;
    int x1 = x + w > SCREEN_WIDTH ? SCREEN_WIDTH : x + w;
    int y1 = y + h > SCREEN_HEIGHT ? SCREEN_HEIGHT : y + h;
    int row;
    int col;
    if (alpha <= 0.0f || x1 <= x0 || y1 <= y0) return;
    for (row = y0; row < y1; ++row) {
        Uint32 *pixels = (Uint32 *)((Uint8 *)screen->pixels + (size_t)row * screen->pitch);
        for (col = x0; col < x1; ++col) pixels[col] = blend_colors(pixels[col], color, alpha);
    }
}

static void draw_line(SDL_Surface *screen, int x0, int y0, int x1, int y1, Uint32 color)
{
    int dx = abs(x1 - x0);
    int sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0);
    int sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        int e2;
        draw_rect(screen, x0, y0, 1, 1, color);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * error;
        if (e2 >= dy) { error += dy; x0 += sx; }
        if (e2 <= dx) { error += dx; y0 += sy; }
    }
}

static void draw_circle(SDL_Surface *screen, int cx, int cy, int radius, Uint32 color)
{
    int y;
    if (radius < 1) radius = 1;
    for (y = -radius; y <= radius; ++y) {
        int x = (int)sqrtf((float)(radius * radius - y * y));
        draw_rect(screen, cx - x, cy + y, x * 2 + 1, 1, color);
    }
}

static void fill_ellipse(SDL_Surface *screen, int cx, int cy, int rx, int ry, Uint32 color)
{
    int y;
    if (rx < 1) rx = 1;
    if (ry < 1) ry = 1;
    for (y = -ry; y <= ry; ++y) {
        float q = 1.0f - (float)(y * y) / (float)(ry * ry);
        int x = q <= 0.0f ? 0 : (int)(rx * sqrtf(q));
        draw_rect(screen, cx - x, cy + y, x * 2 + 1, 1, color);
    }
}

static void fill_ellipse_blend(SDL_Surface *screen, int cx, int cy, int rx, int ry,
                               Uint32 color, float alpha)
{
    int y;
    if (rx < 1) rx = 1;
    if (ry < 1) ry = 1;
    for (y = -ry; y <= ry; ++y) {
        float q = 1.0f - (float)(y * y) / (float)(ry * ry);
        int x = q <= 0.0f ? 0 : (int)(rx * sqrtf(q));
        fill_rect_blend(screen, cx - x, cy + y, x * 2 + 1, 1, color, alpha);
    }
}

static void fill_rotated_ellipse(SDL_Surface *screen, int cx, int cy, float rx, float ry,
                                 float angle, Uint32 color, float alpha)
{
    float c = cosf(angle);
    float s = sinf(angle);
    int bound = (int)ceilf(fmaxf(rx, ry));
    int x;
    int y;
    if (rx < 0.1f || ry < 0.1f || alpha <= 0.0f) return;
    for (y = -bound; y <= bound; ++y) for (x = -bound; x <= bound; ++x) {
        float local_x = (float)x * c + (float)y * s;
        float local_y = -(float)x * s + (float)y * c;
        if ((local_x * local_x) / (rx * rx) + (local_y * local_y) / (ry * ry) <= 1.0f) {
            if (alpha >= 0.999f) draw_rect(screen, cx + x, cy + y, 1, 1, color);
            else fill_rect_blend(screen, cx + x, cy + y, 1, 1, color, alpha);
        }
    }
}

static void fill_polygon(SDL_Surface *screen, const float *xs, const float *ys, int count,
                         Uint32 color, float alpha)
{
    float min_y = ys[0];
    float max_y = ys[0];
    int y;
    int i;
    if (count < 3) return;
    for (i = 1; i < count; ++i) {
        if (ys[i] < min_y) min_y = ys[i];
        if (ys[i] > max_y) max_y = ys[i];
    }
    for (y = (int)floorf(min_y); y <= (int)ceilf(max_y); ++y) {
        float scan = (float)y + 0.5f;
        float intersections[64];
        int intersection_count = 0;
        for (i = 0; i < count; ++i) {
            int next = (i + 1) % count;
            if ((ys[i] <= scan && ys[next] > scan) || (ys[next] <= scan && ys[i] > scan)) {
                float t = (scan - ys[i]) / (ys[next] - ys[i]);
                if (intersection_count < 64)
                    intersections[intersection_count++] = xs[i] + t * (xs[next] - xs[i]);
            }
        }
        for (i = 1; i < intersection_count; ++i) {
            float value = intersections[i];
            int j = i;
            while (j > 0 && intersections[j - 1] > value) {
                intersections[j] = intersections[j - 1];
                --j;
            }
            intersections[j] = value;
        }
        for (i = 0; i + 1 < intersection_count; i += 2) {
            int x0 = (int)floorf(intersections[i]);
            int x1 = (int)ceilf(intersections[i + 1]);
            if (alpha >= 0.999f) draw_rect(screen, x0, y, x1 - x0, 1, color);
            else fill_rect_blend(screen, x0, y, x1 - x0, 1, color, alpha);
        }
    }
}

static void draw_rotated_rect(SDL_Surface *screen, float cx, float cy, float w, float h,
                              float angle, Uint32 color, float alpha)
{
    float c = cosf(angle);
    float s = sinf(angle);
    float xs[4];
    float ys[4];
    int i;
    float corners[4][2] = {{-w / 2, -h / 2}, {w / 2, -h / 2}, {w / 2, h / 2}, {-w / 2, h / 2}};
    for (i = 0; i < 4; ++i) {
        xs[i] = cx + corners[i][0] * c - corners[i][1] * s;
        ys[i] = cy + corners[i][0] * s + corners[i][1] * c;
    }
    fill_polygon(screen, xs, ys, 4, color, alpha);
}

static const unsigned char *glyph_rows(char code)
{
    unsigned int i;
    if (code >= 'a' && code <= 'z') code = (char)(code - 'a' + 'A');
    for (i = 0; i < sizeof(font_glyphs) / sizeof(font_glyphs[0]); ++i)
        if (font_glyphs[i].code == code) return font_glyphs[i].rows;
    return font_glyphs[0].rows;
}

static void draw_char(SDL_Surface *screen, int x, int y, char code,
                      int scale_x, int scale_y, Uint32 color)
{
    const unsigned char *rows = glyph_rows(code);
    int row;
    int column;
    for (row = 0; row < 7; ++row) for (column = 0; column < 5; ++column) {
        if ((rows[row] & (1U << (4 - column))) != 0U)
            draw_rect(screen, x + column * scale_x, y + row * scale_y,
                      scale_x, scale_y, color);
    }
}

static int font_pixel_scale(int scale)
{
    /* `scale` is the glyph pixel size: body text stays compact at 720p. */
    return scale < 1 ? 1 : scale;
}

static int font_x_scale(int scale)
{
    /* Condense large display text, like the original's narrow horror font. */
    return scale >= 4 ? 3 : font_pixel_scale(scale);
}

static void draw_text(SDL_Surface *screen, int x, int y, const char *text, int scale, Uint32 color)
{
    int offset = 0;
    int pixel_scale = font_pixel_scale(scale);
    int x_scale = font_x_scale(scale);
    while (*text != '\0') {
        draw_char(screen, x + offset, y, *text, x_scale, pixel_scale, color);
        offset += 6 * x_scale;
        ++text;
    }
}

static int text_width(const char *text, int scale)
{
    int length = 0;
    int x_scale = font_x_scale(scale);
    while (text[length] != '\0') ++length;
    return length == 0 ? 0 : length * 6 * x_scale - x_scale;
}

static void draw_centered(SDL_Surface *screen, int x, int y, int w,
                          const char *text, int scale, Uint32 color)
{
    draw_text(screen, x + (w - text_width(text, scale)) / 2, y, text, scale, color);
}

static void draw_wrapped(SDL_Surface *screen, int x, int y, int width,
                         const char *text, int scale, Uint32 color)
{
    char line[160];
    int length = 0;
    int row = 0;
    int pixel_scale = font_pixel_scale(scale);
    int x_scale = font_x_scale(scale);
    int max_chars = width / (6 * x_scale);
    const char *p = text;
    if (max_chars < 2) max_chars = 2;
    if (max_chars > 159) max_chars = 159;
    while (*p != '\0') {
        const char *word;
        int word_length;
        while (*p == ' ') ++p;
        if (*p == '\0') break;
        word = p;
        while (*p != '\0' && *p != ' ') ++p;
        word_length = (int)(p - word);
        if (length > 0 && length + 1 + word_length > max_chars) {
            line[length] = '\0';
            draw_centered(screen, x, y + row * 8 * pixel_scale, width, line, scale, color);
            ++row;
            length = 0;
        }
        if (word_length > max_chars) {
            if (length > 0) {
                line[length] = '\0';
                draw_centered(screen, x, y + row * 8 * pixel_scale, width, line, scale, color);
                ++row;
                length = 0;
            }
            while (word_length > max_chars) {
                memcpy(line, word, (size_t)max_chars);
                line[max_chars] = '\0';
                draw_centered(screen, x, y + row * 8 * pixel_scale, width, line, scale, color);
                ++row;
                word += max_chars;
                word_length -= max_chars;
            }
        }
        if (length > 0) line[length++] = ' ';
        memcpy(line + length, word, (size_t)word_length);
        length += word_length;
    }
    if (length > 0) {
        line[length] = '\0';
        draw_centered(screen, x, y + row * 8 * pixel_scale, width, line, scale, color);
    }
}

static void texture_pixel(Uint32 *texture, int x, int y, Uint32 color)
{
    if (x >= 0 && y >= 0 && x < TEX_SIZE && y < TEX_SIZE) texture[y * TEX_SIZE + x] = color;
}

static void texture_line(Uint32 *texture, int x0, int y0, int x1, int y1, Uint32 color)
{
    int dx = abs(x1 - x0);
    int sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0);
    int sy = y0 < y1 ? 1 : -1;
    int error = dx + dy;
    for (;;) {
        int e2;
        texture_pixel(texture, x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * error;
        if (e2 >= dy) { error += dy; x0 += sx; }
        if (e2 <= dx) { error += dx; y0 += sy; }
    }
}

static void make_textures(SDL_Surface *screen)
{
    int variant;
    texture_state = 0x13579bdfU;
    for (variant = 0; variant < TEXTURE_VARIANTS; ++variant) {
        Uint32 *floor = floor_textures[variant];
        Uint32 *wall = wall_textures[variant];
        int x;
        int y;
        int i;
        Uint32 floor_base = SDL_MapRGB(screen->format, 59, 50, 43);
        Uint32 wall_base = SDL_MapRGB(screen->format, 36, 26, 23);
        for (y = 0; y < TEX_SIZE; ++y) for (x = 0; x < TEX_SIZE; ++x) {
            floor[y * TEX_SIZE + x] = floor_base;
            wall[y * TEX_SIZE + x] = wall_base;
        }
        for (i = 0; i < 120; ++i) {
            int px = (int)(texture_random() % TEX_SIZE);
            int py = (int)(texture_random() % TEX_SIZE);
            int w = 1 + (int)(texture_random() % 3);
            int h = 1 + (int)(texture_random() % 3);
            Uint32 color = texture_random() & 1U ? SDL_MapRGB(screen->format, 0, 0, 0) :
                           SDL_MapRGB(screen->format, 150, 116, 88);
            for (y = py; y < py + h && y < TEX_SIZE; ++y) for (x = px; x < px + w && x < TEX_SIZE; ++x)
                texture_pixel(floor, x, y, color);
        }
        for (i = 0; i < 2; ++i) {
            int px = (int)(texture_random() % TEX_SIZE);
            int py = (int)(texture_random() % TEX_SIZE);
            int k;
            for (k = 0; k < 4; ++k) {
                int nx = px + (int)(texture_random() % 17) - 8;
                int ny = py + (int)(texture_random() % 17) - 8;
                texture_line(floor, px, py, nx, ny, SDL_MapRGB(screen->format, 0, 0, 0));
                px = nx;
                py = ny;
            }
        }
        for (i = 0; i < TEX_SIZE; ++i) {
            texture_pixel(floor, i, 0, SDL_MapRGB(screen->format, 0, 0, 0));
            texture_pixel(floor, i, TEX_SIZE - 1, SDL_MapRGB(screen->format, 0, 0, 0));
            texture_pixel(floor, 0, i, SDL_MapRGB(screen->format, 0, 0, 0));
            texture_pixel(floor, TEX_SIZE - 1, i, SDL_MapRGB(screen->format, 0, 0, 0));
        }
        for (y = 0; y < 4; ++y) {
            int row_height = TEX_SIZE / 4;
            int offset = y & 1 ? TEX_SIZE / 4 : 0;
            int brick;
            for (brick = -1; brick < 3; ++brick) {
                int bx = offset + brick * (TEX_SIZE / 2);
                int value = 66 + (int)(texture_random() % 27);
                Uint32 color = SDL_MapRGB(screen->format, value + 16, value - 8, value - 6);
                int px;
                int py;
                for (py = y * row_height + 1; py < (y + 1) * row_height - 1; ++py)
                    for (px = bx + 1; px < bx + TEX_SIZE / 2 - 1; ++px) texture_pixel(wall, px, py, color);
            }
        }
        for (i = 0; i < 40; ++i) {
            int px = (int)(texture_random() % TEX_SIZE);
            int py = (int)(texture_random() % TEX_SIZE);
            texture_pixel(wall, px, py, texture_random() & 1U ? SDL_MapRGB(screen->format, 0, 0, 0) :
                          SDL_MapRGB(screen->format, 160, 120, 110));
        }
        for (i = 0; i < 3; ++i) {
            int px = (int)(texture_random() % (TEX_SIZE - 8));
            int py = (int)(texture_random() % TEX_SIZE);
            int w = 3 + (int)(texture_random() % 6);
            int h;
            for (h = 0; h < 2; ++h) for (x = px; x < px + w; ++x)
                texture_pixel(wall, x, py + h, SDL_MapRGB(screen->format, 90, 0, 0));
        }
    }
}

static void make_post_factor(void)
{
    int x;
    int y;
    for (y = 0; y < SCREEN_HEIGHT; ++y) {
        float ny = ((float)y - SCREEN_HEIGHT / 2.0f) / (SCREEN_HEIGHT / 2.0f);
        for (x = 0; x < SCREEN_WIDTH; ++x) {
            float nx = ((float)x - SCREEN_WIDTH / 2.0f) / (SCREEN_WIDTH / 2.0f);
            float edge_squared = (nx * nx + ny * ny) * 0.5f;
            float factor = 1.0f - edge_squared * 0.88f;
            if ((y & 3) == 3) factor *= 0.78f;
            factor = clampf(factor, 0.0f, 1.0f);
            post_factor[y * SCREEN_WIDTH + x] = (uint8_t)(factor * 255.0f);
        }
    }
}

static void make_grain_noise(void)
{
    int i;
    for (i = 0; i < 128 * 128; ++i)
        grain_noise[i] = (uint8_t)(texture_random() >> 24);
}

void render_init(SDL_Surface *screen)
{
    make_post_factor();
    colors.background = SDL_MapRGB(screen->format, 3, 2, 2);
    colors.panel = SDL_MapRGB(screen->format, 8, 7, 9);
    colors.border = SDL_MapRGB(screen->format, 91, 24, 28);
    colors.text = SDL_MapRGB(screen->format, 235, 225, 205);
    colors.muted = SDL_MapRGB(screen->format, 135, 125, 120);
    colors.active = SDL_MapRGB(screen->format, 240, 174, 60);
    colors.warning = SDL_MapRGB(screen->format, 235, 70, 62);
    colors.safe = SDL_MapRGB(screen->format, 80, 210, 140);
    colors.player = SDL_MapRGB(screen->format, 45, 59, 79);
    make_textures(screen);
    make_grain_noise();
}

static void blit_texture(SDL_Surface *screen, const Uint32 *texture, int x, int y)
{
    int row;
    int col;
    for (row = 0; row < TEX_SIZE; ++row) {
        int sy = y + row;
        Uint32 *pixels;
        if (sy < 0 || sy >= SCREEN_HEIGHT) continue;
        pixels = (Uint32 *)((Uint8 *)screen->pixels + (size_t)sy * screen->pitch);
        for (col = 0; col < TEX_SIZE; ++col) {
            int sx = x + col;
            if (sx >= 0 && sx < SCREEN_WIDTH) pixels[sx] = texture[row * TEX_SIZE + col];
        }
    }
}

static void camera_for(const GameState *game, float t, float *cam_x, float *cam_y)
{
    float shake_x = sinf(t * 91.0f) * game->shake * 8.0f;
    float shake_y = cosf(t * 77.0f) * game->shake * 8.0f;
    *cam_x = game->px * TILE_SIZE - SCREEN_WIDTH / 2.0f + shake_x;
    *cam_y = game->py * TILE_SIZE - SCREEN_HEIGHT / 2.0f + shake_y;
}

static int in_view(float x, float y, float cam_x, float cam_y, float pad)
{
    float sx = x * TILE_SIZE - cam_x;
    float sy = y * TILE_SIZE - cam_y;
    return sx > -pad && sy > -pad && sx < SCREEN_WIDTH + pad && sy < SCREEN_HEIGHT + pad;
}

static void draw_props(SDL_Surface *screen, const GameState *game, float cam_x, float cam_y, float t);

static void draw_world(SDL_Surface *screen, const GameState *game, float t)
{
    float cam_x;
    float cam_y;
    int c0;
    int c1;
    int r0;
    int r1;
    int c;
    int r;
    int i;
    camera_for(game, t, &cam_x, &cam_y);
    draw_rect(screen, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, colors.background);
    c0 = (int)floorf(cam_x / TILE_SIZE) - 1;
    c1 = (int)floorf((cam_x + SCREEN_WIDTH) / TILE_SIZE) + 1;
    r0 = (int)floorf(cam_y / TILE_SIZE) - 1;
    r1 = (int)floorf((cam_y + SCREEN_HEIGHT) / TILE_SIZE) + 1;
    if (c0 < 0) c0 = 0;
    if (r0 < 0) r0 = 0;
    if (c1 >= game->maze.cols) c1 = game->maze.cols - 1;
    if (r1 >= game->maze.rows) r1 = game->maze.rows - 1;
    for (r = r0; r <= r1; ++r) for (c = c0; c <= c1; ++c) {
        int tile = r * game->maze.cols + c;
        int x = (int)floorf(c * TILE_SIZE - cam_x);
        int y = (int)floorf(r * TILE_SIZE - cam_y);
        blit_texture(screen, floor_textures[(c + r) & 3], x, y);
        if (game->maze.walls[tile]) blit_texture(screen, wall_textures[(c * 3 + r) & 3], x, y);
    }
    for (i = 0; i < game->decal_count; ++i) {
        const GameDecal *decal = &game->decals[i];
        if (!in_view(decal->x, decal->y, cam_x, cam_y, 60.0f)) continue;
        fill_ellipse_blend(screen, (int)(decal->x * TILE_SIZE - cam_x),
                           (int)(decal->y * TILE_SIZE - cam_y),
                           (int)decal->r, (int)(decal->r * 0.6f),
                           SDL_MapRGB(screen->format, 80, 4, 8), 0.65f);
    }
    for (i = 0; i < game->lamp_count; ++i) {
        const GameLamp *lamp = &game->lamps[i];
        int x;
        int y;
        if (!in_view(lamp->x, lamp->y, cam_x, cam_y, 40.0f)) continue;
        x = (int)(lamp->x * TILE_SIZE - cam_x);
        y = (int)(lamp->y * TILE_SIZE - cam_y);
        draw_rect(screen, x - 5, y - 22, 10, 8, SDL_MapRGB(screen->format, 42, 38, 34));
        draw_circle(screen, x, y - 12, 4,
                    lamp->intensity > 0.1f ? colors.active : colors.muted);
    }
    draw_props(screen, game, cam_x, cam_y, t);
}

#define PLAYER_LIGHT_RAYS 56
#define STATIC_LIGHT_RAYS 24
#define MAX_FAN_POINTS (PLAYER_LIGHT_RAYS + 2)
static float cone_light_x[MAX_FAN_POINTS];
static float cone_light_y[MAX_FAN_POINTS];
static int cone_light_count;

static float light_falloff(float d)
{
    if (d >= 1.0f) return 0.0f;
    if (d < 0.55f) return 1.0f - 0.08f * (d / 0.55f);
    if (d < 0.85f) return 0.92f - 0.62f * ((d - 0.55f) / 0.30f);
    return 0.30f * (1.0f - (d - 0.85f) / 0.15f);
}

/* Cast a star-shaped visibility polygon. This is the C equivalent of castFan
 * in the Android/web renderer; locked doors are present in nav and block light. */
static int cast_light_fan(const GameState *game, float ox, float oy,
                          float a0, float a1, int ray_count, float range,
                          float *xs, float *ys)
{
    int i;
    xs[0] = ox;
    ys[0] = oy;
    for (i = 0; i <= ray_count; ++i) {
        float angle = a0 + (a1 - a0) * (float)i / (float)ray_count;
        float dx = cosf(angle);
        float dy = sinf(angle);
        float distance = 0.0f;
        while (distance < range) {
            float next = distance + 0.05f;
            int col = (int)floorf(ox + dx * next);
            int row = (int)floorf(oy + dy * next);
            if (col < 0 || row < 0 || col >= game->maze.cols || row >= game->maze.rows ||
                game->nav[row * game->maze.cols + col]) break;
            distance = next;
        }
        xs[i + 1] = ox + dx * distance;
        ys[i + 1] = oy + dy * distance;
    }
    return ray_count + 2;
}

/* Rasterize a light fan into the low-resolution light buffer. Only the fan's
 * bounding box is visited, rather than testing every lamp against every pixel. */
static void raster_light_fan(const float *world_x, const float *world_y, int count,
                             float source_x, float source_y, float range, float peak,
                             float cam_x, float cam_y)
{
    float xs[MAX_FAN_POINTS];
    float ys[MAX_FAN_POINTS];
    float source_mx;
    float source_my;
    float scale_x = (float)MASK_W / (float)SCREEN_WIDTH;
    float scale_y = (float)MASK_H / (float)SCREEN_HEIGHT;
    int min_y;
    int max_y;
    int i;
    int my;
    if (count < 3 || count > MAX_FAN_POINTS || peak <= 0.001f || range <= 0.0f) return;
    peak = clampf(peak, 0.0f, 1.0f);
    source_mx = (source_x * TILE_SIZE - cam_x) * scale_x;
    source_my = (source_y * TILE_SIZE - cam_y) * scale_y;
    /* Match the web renderer's half-resolution light buffer. */
    for (i = 0; i < count; ++i) {
        xs[i] = (world_x[i] * TILE_SIZE - cam_x) * scale_x;
        ys[i] = (world_y[i] * TILE_SIZE - cam_y) * scale_y;
    }
    min_y = (int)floorf(ys[0]);
    max_y = (int)ceilf(ys[0]);
    for (i = 1; i < count; ++i) {
        int y0 = (int)floorf(ys[i]);
        int y1 = (int)ceilf(ys[i]);
        if (y0 < min_y) min_y = y0;
        if (y1 > max_y) max_y = y1;
    }
    if (min_y < 0) min_y = 0;
    if (max_y >= MASK_H) max_y = MASK_H - 1;
    for (my = min_y; my <= max_y; ++my) {
        float scan = (float)my + 0.5f;
        float intersections[MAX_FAN_POINTS];
        int intersection_count = 0;
        for (i = 0; i < count; ++i) {
            int next = (i + 1) % count;
            if ((ys[i] <= scan && ys[next] > scan) ||
                (ys[next] <= scan && ys[i] > scan)) {
                float t = (scan - ys[i]) / (ys[next] - ys[i]);
                intersections[intersection_count++] = xs[i] + t * (xs[next] - xs[i]);
            }
        }
        /* Fans have few edges; insertion sort keeps the scanline fill small. */
        for (i = 1; i < intersection_count; ++i) {
            float value = intersections[i];
            int j = i;
            while (j > 0 && intersections[j - 1] > value) {
                intersections[j] = intersections[j - 1];
                --j;
            }
            intersections[j] = value;
        }
        for (i = 0; i + 1 < intersection_count; i += 2) {
            int x0 = (int)ceilf(intersections[i] - 0.5f);
            int x1 = (int)floorf(intersections[i + 1] - 0.5f);
            int mx;
            if (x0 < 0) x0 = 0;
            if (x1 >= MASK_W) x1 = MASK_W - 1;
            for (mx = x0; mx <= x1; ++mx) {
                float dx = ((float)mx + 0.5f - source_mx) / scale_x;
                float dy = ((float)my + 0.5f - source_my) / scale_y;
                float distance = sqrtf(dx * dx + dy * dy) / TILE_SIZE;
                float value;
                int index;
                if (distance >= range) continue;
                value = peak * light_falloff(distance / range);
                index = my * MASK_W + mx;
                if (value * 255.0f > (float)light_mask[index])
                    light_mask[index] = (uint8_t)(value * 255.0f);
            }
        }
    }
}

static void build_light_mask(const GameState *game, float cam_x, float cam_y, float t)
{
    float battery_multiplier = 0.55f + 0.45f * clampf(game->battery / 100.0f, 0.0f, 1.0f);
    float flicker = 1.0f + sinf(t * 37.0f) * 0.015f + sinf(t * 13.0f) * 0.02f;
    float cone_range = game->cfg.flash_range * battery_multiplier *
        (game->blackout > 0.0f ? 0.35f : 1.0f) * flicker;
    float ambient_range = game->hidden ? 0.95f : AMBIENT_RANGE * (game->blackout > 0.0f ? 0.6f : 1.0f);
    float ambient_x[MAX_FAN_POINTS];
    float ambient_y[MAX_FAN_POINTS];
    int ambient_count;
    int i;

    memset(light_mask, 0, sizeof(light_mask));
    cone_light_count = 0;
    ambient_count = cast_light_fan(game, game->px, game->py, 0.0f, TAU,
                                   PLAYER_LIGHT_RAYS, ambient_range, ambient_x, ambient_y);
    raster_light_fan(ambient_x, ambient_y, ambient_count, game->px, game->py,
                     ambient_range, 1.0f, cam_x, cam_y);

    if (game->light_on && !game->hidden && cone_range > 0.0f) {
        cone_light_count = cast_light_fan(game, game->px, game->py,
                                          game->facing - CONE_HALF, game->facing + CONE_HALF,
                                          PLAYER_LIGHT_RAYS, cone_range, cone_light_x, cone_light_y);
        raster_light_fan(cone_light_x, cone_light_y, cone_light_count, game->px, game->py,
                         cone_range, 0.8f + 0.2f * battery_multiplier, cam_x, cam_y);
    }

    for (i = 0; i < game->lamp_count; ++i) {
        const GameLamp *lamp = &game->lamps[i];
        float xs[STATIC_LIGHT_RAYS + 2];
        float ys[STATIC_LIGHT_RAYS + 2];
        int count;
        if (lamp->intensity <= 0.05f || !in_view(lamp->x, lamp->y, cam_x, cam_y, LAMP_RANGE * TILE_SIZE)) continue;
        count = cast_light_fan(game, lamp->x, lamp->y, 0.0f, TAU,
                               STATIC_LIGHT_RAYS, LAMP_RANGE, xs, ys);
        raster_light_fan(xs, ys, count, lamp->x, lamp->y, LAMP_RANGE,
                         lamp->intensity * 0.95f, cam_x, cam_y);
    }
    for (i = 0; i < game->generator_count; ++i) {
        const GameGenerator *generator = &game->generators[i];
        float xs[STATIC_LIGHT_RAYS + 2];
        float ys[STATIC_LIGHT_RAYS + 2];
        int count;
        if (!generator->powered || !in_view(generator->x, generator->y, cam_x, cam_y, 2.4f * TILE_SIZE)) continue;
        count = cast_light_fan(game, generator->x, generator->y, 0.0f, TAU,
                               STATIC_LIGHT_RAYS, 2.4f, xs, ys);
        raster_light_fan(xs, ys, count, generator->x, generator->y, 2.4f, 0.8f, cam_x, cam_y);
    }
}

static void apply_darkness(SDL_Surface *screen, float t)
{
    int x;
    int y;
    int tick = (int)(t * 12.0f);
    for (y = 0; y < SCREEN_HEIGHT; ++y) {
        int my = y * MASK_H / SCREEN_HEIGHT;
        Uint32 *pixels = (Uint32 *)((Uint8 *)screen->pixels + (size_t)y * screen->pitch);
        for (x = 0; x < SCREEN_WIDTH; ++x) {
            int mx = x * MASK_W / SCREEN_WIDTH;
            float light = (float)light_mask[my * MASK_W + mx] / 255.0f;
            float factor = 0.025f + 0.975f * light;
            int grain_x = (int)(((unsigned int)x + (unsigned int)tick * 37U) & 127U);
            int grain_y = (int)(((unsigned int)y + (unsigned int)tick * 61U) & 127U);
            int grain = (int)grain_noise[grain_y * 128 + grain_x] - 128;
            factor *= (float)post_factor[y * SCREEN_WIDTH + x] / 255.0f;
            factor += (float)grain * 0.00043f;
            if (factor < 0.0f) factor = 0.0f;
            if (factor > 1.0f) factor = 1.0f;
            pixels[x] = scale_color(pixels[x], factor);
        }
    }
}

static void draw_cone_tint(SDL_Surface *screen, const GameState *game, float cam_x, float cam_y, float t)
{
    float xs[MAX_FAN_POINTS];
    float ys[MAX_FAN_POINTS];
    int i;
    (void)game;
    (void)t;
    if (cone_light_count < 3) return;
    for (i = 0; i < cone_light_count; ++i) {
        xs[i] = cone_light_x[i] * TILE_SIZE - cam_x;
        ys[i] = cone_light_y[i] * TILE_SIZE - cam_y;
    }
    fill_polygon(screen, xs, ys, cone_light_count,
                 SDL_MapRGB(screen->format, 255, 170, 90), 0.16f);
}

static void draw_glows(SDL_Surface *screen, const GameState *game, float cam_x, float cam_y, float t);
static void draw_hud(SDL_Surface *screen, const GameState *game, int pad_connected);
static void draw_overlay(SDL_Surface *screen, const GameState *game);

void render_frame(SDL_Surface *screen, const GameState *game, int pad_connected, Uint32 ticks)
{
    float t = (float)ticks / 1000.0f;
    float cam_x;
    float cam_y;
    camera_for(game, t, &cam_x, &cam_y);
    draw_world(screen, game, t);
    build_light_mask(game, cam_x, cam_y, t);
    apply_darkness(screen, t);
    draw_cone_tint(screen, game, cam_x, cam_y, t);
    draw_glows(screen, game, cam_x, cam_y, t);
    draw_hud(screen, game, pad_connected);
    draw_overlay(screen, game);
}

static Uint32 rgb(SDL_Surface *screen, int r, int g, int b)
{
    return SDL_MapRGB(screen->format, (Uint8)r, (Uint8)g, (Uint8)b);
}

static int sx(float x, float cam_x) { return (int)(x * TILE_SIZE - cam_x); }
static int sy(float y, float cam_y) { return (int)(y * TILE_SIZE - cam_y); }

static void draw_key_prop(SDL_Surface *screen, float x, float y, float cam_x, float cam_y, float t, int rusty)
{
    int px = sx(x, cam_x);
    int py = sy(y + sinf(t * 2.5f + x) * 0.035f, cam_y);
    Uint32 dark = rusty ? rgb(screen, 138, 74, 22) : rgb(screen, 138, 96, 16);
    Uint32 light = rusty ? rgb(screen, 181, 101, 29) : rgb(screen, 240, 194, 74);
    draw_circle(screen, px - 5, py, 5, dark);
    draw_circle(screen, px - 5, py, 3, rusty ? rgb(screen, 70, 35, 12) : rgb(screen, 59, 50, 43));
    draw_rect(screen, px - 1, py - 1, 15, 3, light);
    draw_rect(screen, px + 8, py + 1, 3, 5, light);
    draw_rect(screen, px + 12, py + 1, 2, 4, light);
}

static void draw_fuse_prop(SDL_Surface *screen, float x, float y, float cam_x, float cam_y, float t)
{
    int px = sx(x, cam_x);
    int py = sy(y + sinf(t * 2.2f + x) * 0.025f, cam_y);
    draw_rotated_rect(screen, (float)px, (float)py, 17, 10, sinf(t + x) * 0.15f,
                      rgb(screen, 216, 205, 184), 1.0f);
    draw_rect(screen, px - 10, py - 4, 4, 9, rgb(screen, 154, 163, 168));
    draw_rect(screen, px + 7, py - 4, 4, 9, rgb(screen, 154, 163, 168));
    draw_rect(screen, px - 4, py - 2, 8, 5, rgb(screen, 40, 50, 55));
    draw_rect(screen, px - 4, py, 8, 1, colors.active);
}

static void draw_cell_prop(SDL_Surface *screen, float x, float y, float cam_x, float cam_y, float t)
{
    int px = sx(x, cam_x);
    int py = sy(y + sinf(t * 2.6f + x) * 0.025f, cam_y);
    draw_rotated_rect(screen, (float)px, (float)py, 11, 18, 0.0f, rgb(screen, 29, 58, 38), 1.0f);
    draw_rect(screen, px - 4, py - 7, 8, 11, rgb(screen, 74, 208, 122));
    draw_rect(screen, px - 2, py - 10, 4, 3, rgb(screen, 207, 216, 207));
    draw_rect(screen, px - 1, py - 3, 2, 6, rgb(screen, 11, 26, 16));
    draw_rect(screen, px - 3, py - 1, 6, 2, rgb(screen, 11, 26, 16));
}

static void draw_shard_prop(SDL_Surface *screen, float x, float y, float cam_x, float cam_y, float t)
{
    float px = (float)sx(x, cam_x);
    float py = (float)sy(y + sinf(t * 3.0f + x) * 0.025f, cam_y);
    float xs[4] = {px, px + 5, px, px - 5};
    float ys[4] = {py - 8, py, py + 8, py};
    fill_polygon(screen, xs, ys, 4, rgb(screen, 223, 241, 255), 1.0f);
    draw_line(screen, (int)px, (int)py - 7, (int)px + 4, (int)py, rgb(screen, 127, 184, 230));
}

static void draw_exit_prop(SDL_Surface *screen, const GameState *game, float cam_x, float cam_y, float t)
{
    int x = sx(game->exit_x, cam_x);
    int y = sy(game->exit_y, cam_y);
    int pulse = (int)(150.0f + 80.0f * (0.5f + 0.5f * sinf(t * 3.0f)));
    draw_rect(screen, x - 21, y - 24, 42, 48, rgb(screen, 10, 2, 2));
    draw_rect(screen, x - 16, y - 20, 32, 42,
              game->exit_open ? rgb(screen, 27, 77, 44) : rgb(screen, 43, 11, 11));
    draw_line(screen, x - 13, y - 20, x - 7, y + 22, rgb(screen, 0, 0, 0));
    draw_line(screen, x - 3, y - 20, x + 3, y + 22, rgb(screen, 0, 0, 0));
    draw_line(screen, x + 7, y - 20, x + 13, y + 22, rgb(screen, 0, 0, 0));
    if (!game->exit_open) {
        draw_line(screen, x - 16, y - 4, x + 16, y + 6, colors.muted);
        draw_line(screen, x - 16, y + 8, x + 16, y - 2, colors.muted);
    }
    draw_centered(screen, x - 28, y - 36, 56, game->exit_open ? "EXIT" : "SEALED", 1,
                  game->exit_open ? rgb(screen, pulse, 255, 190) : colors.warning);
}

static void draw_door_prop(SDL_Surface *screen, const GameDoor *door, float cam_x, float cam_y, float t)
{
    int jitter = door->rattle > 0.0f ? (int)(sinf(t * 71.0f + door->tile) * door->rattle * 3.0f) : 0;
    int x = sx(door->x, cam_x) + jitter;
    int y = sy(door->y, cam_y);
    float angle = (door->horizontal ? 0.0f : 1.57079632f) - door->open_amt * 1.35f;
    draw_rect(screen, x - 7, y - 28, 14, 6, rgb(screen, 36, 26, 20));
    draw_rect(screen, x - 7, y + 22, 14, 6, rgb(screen, 36, 26, 20));
    draw_rotated_rect(screen, (float)x, (float)y - 18.0f + door->open_amt * 8.0f,
                      12.0f, 46.0f, angle, rgb(screen, 107, 69, 38), 1.0f);
    draw_rotated_rect(screen, (float)x, (float)y - 12.0f, 14.0f, 4.0f, angle,
                      rgb(screen, 74, 74, 78), 1.0f);
    if (door->locked) {
        draw_circle(screen, x, y + 5, 5, rgb(screen, 168, 100, 42));
        draw_rect(screen, x - 1, y + 5, 2, 5, rgb(screen, 58, 30, 8));
        draw_centered(screen, x - 28, y - 37, 56, "LOCKED", 1, colors.warning);
    }
}

static void draw_locker_prop(SDL_Surface *screen, const GameLocker *locker, int occupied,
                             float cam_x, float cam_y, float t)
{
    int jitter = locker->rattle > 0.0f ? (int)(sinf(t * 67.0f + locker->tile) * locker->rattle * 3.5f) : 0;
    int vertical = locker->dir == 0 || locker->dir == 1;
    int ox = locker->dir == 0 ? 9 : locker->dir == 1 ? -9 : 0;
    int oy = locker->dir == 2 ? 9 : locker->dir == 3 ? -9 : 0;
    int w = vertical ? 26 : 42;
    int h = vertical ? 42 : 26;
    int x = sx(locker->x, cam_x) + ox + jitter;
    int y = sy(locker->y, cam_y) + oy;
    draw_rect(screen, x - w / 2 + 2, y - h / 2 + 3, w, h, rgb(screen, 0, 0, 0));
    draw_rect(screen, x - w / 2, y - h / 2, w, h, rgb(screen, 61, 82, 84));
    draw_outline(screen, x - w / 2, y - h / 2, w, h, rgb(screen, 13, 20, 20));
    draw_rect(screen, x - w / 2 + 4, y - h / 2 + 6, w - 8, 2, rgb(screen, 13, 20, 20));
    draw_rect(screen, x - w / 2 + 4, y - h / 2 + 11, w - 8, 2, rgb(screen, 13, 20, 20));
    draw_rect(screen, x + w / 2 - 6, y - 2, 3, 7, rgb(screen, 138, 147, 143));
    if (occupied) {
        draw_circle(screen, x - 3, y - h / 2 + 8, 1, colors.text);
        draw_circle(screen, x + 3, y - h / 2 + 8, 1, colors.text);
    }
}

static void draw_generator_prop(SDL_Surface *screen, const GameGenerator *generator,
                                float cam_x, float cam_y, float t)
{
    int x = sx(generator->x, cam_x) + (generator->powered ? (int)sinf(t * 40.0f) : 0);
    int y = sy(generator->y, cam_y);
    int i;
    fill_ellipse(screen, x, y + 16, 22, 7, rgb(screen, 0, 0, 0));
    draw_rect(screen, x - 20, y - 14, 40, 30, rgb(screen, 72, 85, 92));
    draw_outline(screen, x - 20, y - 14, 40, 30, rgb(screen, 12, 17, 19));
    for (i = -3; i < 8; ++i) {
        int bx = x - 20 + i * 8;
        draw_rotated_rect(screen, (float)bx, (float)y + 12, 5, 9, -0.5f,
                          i & 1 ? colors.active : rgb(screen, 26, 26, 26), 1.0f);
    }
    draw_rect(screen, x + 12, y - 24, 7, 12, rgb(screen, 43, 49, 52));
    draw_circle(screen, x - 7, y - 2, 8, rgb(screen, 14, 19, 21));
    for (i = 0; i < 3; ++i) {
        float a = generator->spin + i * TAU / 3.0f;
        draw_line(screen, x - 7, y - 2, x - 7 + (int)(cosf(a) * 7), y - 2 + (int)(sinf(a) * 7),
                  rgb(screen, 141, 154, 160));
    }
    draw_rect(screen, x + 5, y - 9, 11, 14, generator->powered ? rgb(screen, 31, 122, 58) : rgb(screen, 90, 20, 20));
    draw_rect(screen, x + 8, y - 6, 5, 8, generator->powered ? colors.safe : colors.warning);
    draw_circle(screen, x, y - 11, 2, generator->powered ? colors.safe : colors.warning);
}

static void draw_noise_prop(SDL_Surface *screen, const GameNoiseObject *noise,
                            float cam_x, float cam_y, float t)
{
    int jitter = noise->shake > 0.0f ? (int)(sinf(t * 83.0f + noise->tile) * noise->shake * 4.0f) : 0;
    int x = sx(noise->x, cam_x) + jitter;
    int y = sy(noise->y, cam_y);
    int i;
    if (noise->kind == GAME_NOISE_CANS) {
        for (i = 0; i < 3; ++i) {
            float a = i * TAU / 3.0f + (noise->sprung ? 0.8f : 0.0f);
            int cx = x + (int)(cosf(a) * 7);
            int cy = y + (int)(sinf(a) * 5);
            draw_rect(screen, cx - 3, cy - 5, 7, 10, rgb(screen, 110, 106, 90));
            draw_rect(screen, cx - 3, cy - 1, 7, 3, rgb(screen, 140, 42, 42));
        }
    } else if (noise->kind == GAME_NOISE_GLASS) {
        for (i = 0; i < 7; ++i) {
            float a = i * TAU / 7.0f + (noise->sprung ? 1.2f : 0.0f);
            int r = 4 + (i % 3) * 3;
            draw_line(screen, x + (int)(cosf(a) * r), y + (int)(sinf(a) * r),
                      x + (int)(cosf(a + 0.5f) * (r + 4)), y + (int)(sinf(a + 0.5f) * (r + 4)),
                      rgb(screen, 190, 225, 245));
        }
    } else {
        draw_rotated_rect(screen, (float)x, (float)y, 26, 5, noise->sprung ? 0.5f : 0.2f,
                          rgb(screen, 107, 77, 44), 1.0f);
        draw_rotated_rect(screen, (float)x, (float)y, 22, 4, noise->sprung ? -0.9f : -0.4f,
                          rgb(screen, 84, 57, 31), 1.0f);
    }
}

static void draw_monster_prop(SDL_Surface *screen, const GameState *game, const GameMonster *monster,
                              float cam_x, float cam_y, float t)
{
    int x = sx(monster->x, cam_x);
    int y = sy(monster->y, cam_y);
    int aggressive = monster->state == GAME_MONSTER_CHASE;
    int alert = monster->state == GAME_MONSTER_INVESTIGATE || monster->state == GAME_MONSTER_SEARCH;
    int step = monster->moving ? (int)(sinf(t * (aggressive ? 16.0f : 8.0f) + monster->phase) * 3.0f) : 0;
    Uint32 wood1 = monster->variant ? rgb(screen, 58, 20, 16) : rgb(screen, 74, 44, 22);
    Uint32 wood2 = monster->variant ? rgb(screen, 122, 42, 28) : rgb(screen, 143, 92, 46);
    Uint32 wood3 = monster->variant ? rgb(screen, 42, 12, 8) : rgb(screen, 58, 32, 16);
    float dx = game->px - monster->x;
    float dy = game->py - monster->y;
    float length = sqrtf(dx * dx + dy * dy);
    float lx = length > 0.0f ? dx / length : 0.0f;
    float ly = length > 0.0f ? dy / length : 0.0f;
    int mouth = aggressive ? 7 : alert ? 4 : 2;
    fill_ellipse(screen, x, y + 22, 15, 5, rgb(screen, 0, 0, 0));
    draw_rect(screen, x - 9, y + 10, 6, 12 + step, wood3);
    draw_rect(screen, x + 3, y + 10, 6, 12 - step, wood3);
    draw_rotated_rect(screen, (float)x, (float)y - 2, 32, 36, 0.0f, wood1, 1.0f);
    draw_rect(screen, x - 13, y - 12, 26, 3, wood2);
    draw_rect(screen, x - 13, y - 3, 26, 3, wood2);
    draw_rect(screen, x - 13, y + 6, 26, 3, wood2);
    fill_ellipse(screen, x, y - 20, 16, 6, rgb(screen, 217, 168, 102));
    fill_ellipse(screen, x - 6, y - 6, 5, 6, rgb(screen, 243, 236, 220));
    fill_ellipse(screen, x + 6, y - 6, 5, 6, rgb(screen, 243, 236, 220));
    draw_circle(screen, x - 6 + (int)(lx * 2), y - 6 + (int)(ly * 2), 3,
                aggressive ? rgb(screen, 209, 0, 0) : alert ? rgb(screen, 192, 96, 0) : rgb(screen, 74, 0, 0));
    draw_circle(screen, x + 6 + (int)(lx * 2), y - 6 + (int)(ly * 2), 3,
                aggressive ? rgb(screen, 209, 0, 0) : alert ? rgb(screen, 192, 96, 0) : rgb(screen, 74, 0, 0));
    fill_ellipse(screen, x, y + 6, 9, mouth, rgb(screen, 18, 3, 4));
    draw_line(screen, x - 12, y - 14, x - 2, y - 10, rgb(screen, 18, 8, 3));
    draw_line(screen, x + 12, y - 14, x + 2, y - 10, rgb(screen, 18, 8, 3));
    draw_line(screen, x - 14, y - 8, x - 20, y + 4, wood3);
    draw_line(screen, x + 14, y - 8, x + 16, y, wood3);
    draw_rotated_rect(screen, (float)x + 18, (float)y - 18, 9, 28,
                      aggressive ? -1.0f + sinf(t * 9.0f + monster->phase) * 0.7f : -0.35f,
                      rgb(screen, 216, 195, 150), 1.0f);
}

static void draw_player_prop(SDL_Surface *screen, const GameState *game, float cam_x, float cam_y, float t)
{
    int x = sx(game->px, cam_x);
    int y = sy(game->py, cam_y);
    float c = cosf(game->facing);
    float s = sinf(game->facing);
    float scale = game->crouching ? 0.85f : 1.0f;
    float alpha = game->invuln > 0.0f && (int)(t * 12.0f) % 2 == 0 ? 0.3f : 1.0f;
    fill_ellipse_blend(screen, x + 2, y + 3, 10, 8, rgb(screen, 0, 0, 0), 0.45f);
    draw_rotated_rect(screen, (float)x + c * 12.5f * scale, (float)y + s * 12.5f * scale,
                      17.0f * scale, 7.0f * scale, game->facing, rgb(screen, 42, 44, 51), alpha);
    draw_circle(screen, x + (int)(c * 21.0f * scale), y + (int)(s * 21.0f * scale), 3,
                game->light_on && game->blackout <= 0.0f ? rgb(screen, 255, 241, 184) : colors.muted);
    fill_rotated_ellipse(screen, x, y, 8.5f * scale, 11.5f * scale, game->facing,
                         colors.player, alpha);
    draw_circle(screen, x + (int)(-c * scale), y + (int)(-s * scale), 6,
                rgb(screen, 215, 178, 142));
    draw_circle(screen, x + (int)(-3.5f * c * scale), y + (int)(-3.5f * s * scale), 4,
                rgb(screen, 27, 18, 16));
}

static void draw_props(SDL_Surface *screen, const GameState *game, float cam_x, float cam_y, float t)
{
    int i;
    draw_exit_prop(screen, game, cam_x, cam_y, t);
    for (i = 0; i < game->noise_count; ++i)
        if (in_view(game->noise_objects[i].x, game->noise_objects[i].y, cam_x, cam_y, 40.0f))
            draw_noise_prop(screen, &game->noise_objects[i], cam_x, cam_y, t);
    for (i = 0; i < game->locker_count; ++i)
        if (in_view(game->lockers[i].x, game->lockers[i].y, cam_x, cam_y, 60.0f))
            draw_locker_prop(screen, &game->lockers[i], game->hidden && game->hide_index == i, cam_x, cam_y, t);
    for (i = 0; i < game->generator_count; ++i)
        if (in_view(game->generators[i].x, game->generators[i].y, cam_x, cam_y, 60.0f))
            draw_generator_prop(screen, &game->generators[i], cam_x, cam_y, t);
    for (i = 0; i < game->door_count; ++i)
        if (in_view(game->doors[i].x, game->doors[i].y, cam_x, cam_y, 70.0f))
            draw_door_prop(screen, &game->doors[i], cam_x, cam_y, t);
    for (i = 0; i < game->keys_total; ++i)
        if (!game->keys[i].taken && in_view(game->keys[i].x, game->keys[i].y, cam_x, cam_y, 40.0f))
            draw_key_prop(screen, game->keys[i].x, game->keys[i].y, cam_x, cam_y, t, 0);
    for (i = 0; i < game->rusty_total; ++i)
        if (!game->rusty[i].taken && in_view(game->rusty[i].x, game->rusty[i].y, cam_x, cam_y, 40.0f))
            draw_key_prop(screen, game->rusty[i].x, game->rusty[i].y, cam_x, cam_y, t, 1);
    for (i = 0; i < game->fuses_total; ++i)
        if (!game->fuses[i].taken && in_view(game->fuses[i].x, game->fuses[i].y, cam_x, cam_y, 40.0f))
            draw_fuse_prop(screen, game->fuses[i].x, game->fuses[i].y, cam_x, cam_y, t);
    for (i = 0; i < game->cells_total; ++i)
        if (!game->cells[i].taken && in_view(game->cells[i].x, game->cells[i].y, cam_x, cam_y, 40.0f))
            draw_cell_prop(screen, game->cells[i].x, game->cells[i].y, cam_x, cam_y, t);
    for (i = 0; i < game->shards_total; ++i)
        if (!game->shards[i].taken && in_view(game->shards[i].x, game->shards[i].y, cam_x, cam_y, 40.0f))
            draw_shard_prop(screen, game->shards[i].x, game->shards[i].y, cam_x, cam_y, t);
    for (i = 0; i < game->monster_count; ++i)
        if (in_view(game->monsters[i].x, game->monsters[i].y, cam_x, cam_y, 80.0f))
            draw_monster_prop(screen, game, &game->monsters[i], cam_x, cam_y, t);
    if (!game->hidden) draw_player_prop(screen, game, cam_x, cam_y, t);
}

static void radial_glow(SDL_Surface *screen, int cx, int cy, int radius,
                        Uint32 color, float alpha)
{
    int x0 = cx - radius;
    int y0 = cy - radius;
    int x1 = cx + radius;
    int y1 = cy + radius;
    int x;
    int y;
    if (radius < 1 || alpha <= 0.0f) return;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 >= SCREEN_WIDTH) x1 = SCREEN_WIDTH - 1;
    if (y1 >= SCREEN_HEIGHT) y1 = SCREEN_HEIGHT - 1;
    for (y = y0; y <= y1; ++y) {
        Uint32 *pixels = (Uint32 *)((Uint8 *)screen->pixels + (size_t)y * screen->pitch);
        for (x = x0; x <= x1; ++x) {
            float dx = (float)(x - cx);
            float dy = (float)(y - cy);
            float d = sqrtf(dx * dx + dy * dy);
            if (d < (float)radius) {
                float a = alpha * (1.0f - d / (float)radius);
                int r = red_of(pixels[x]) + (int)(red_of(color) * a);
                int g = green_of(pixels[x]) + (int)(green_of(color) * a);
                int b = blue_of(pixels[x]) + (int)(blue_of(color) * a);
                if (r > 255) r = 255;
                if (g > 255) g = 255;
                if (b > 255) b = 255;
                pixels[x] = (pixels[x] & 0xff000000U) | ((Uint32)r << 16) | ((Uint32)g << 8) | (Uint32)b;
            }
        }
    }
}

static void draw_ring(SDL_Surface *screen, int cx, int cy, float radius,
                      Uint32 color, float alpha)
{
    int r = (int)radius;
    int x;
    int y;
    for (y = -r - 2; y <= r + 2; ++y) for (x = -r - 2; x <= r + 2; ++x) {
        float d = sqrtf((float)(x * x + y * y));
        if (fabsf(d - radius) < 1.5f && cx + x >= 0 && cy + y >= 0 &&
            cx + x < SCREEN_WIDTH && cy + y < SCREEN_HEIGHT) {
            Uint32 *pixels = (Uint32 *)((Uint8 *)screen->pixels + (size_t)(cy + y) * screen->pitch);
            pixels[cx + x] = blend_colors(pixels[cx + x], color, alpha);
        }
    }
}

static void glimmer_item(SDL_Surface *screen, const GameItem *item, const GameState *game,
                         float cam_x, float cam_y, float range, Uint32 color, float peak, int radius)
{
    float distance;
    if (item->taken) return;
    distance = hypotf(item->x - game->px, item->y - game->py);
    if (distance < range)
        radial_glow(screen, sx(item->x, cam_x), sy(item->y, cam_y), radius, color,
                    (1.0f - distance / range) * peak);
}

static void draw_glows(SDL_Surface *screen, const GameState *game, float cam_x, float cam_y, float t)
{
    int i;
    for (i = 0; i < game->monster_count; ++i) {
        const GameMonster *monster = &game->monsters[i];
        float distance = hypotf(monster->x - game->px, monster->y - game->py);
        if (distance < 10.0f) {
            float a = (1.0f - distance / 10.0f) * (0.6f + 0.4f * sinf(t * 5.0f + monster->phase));
            Uint32 color;
            if (monster->stunned > 0.0f) a *= 0.4f;
            if (monster->state == GAME_MONSTER_CHASE) a = fminf(1.0f, a * 1.5f);
            color = monster->state == GAME_MONSTER_CHASE ? rgb(screen, 255, 20, 20) :
                           monster->state == GAME_MONSTER_PATROL ? rgb(screen, 200, 30, 20) :
                           rgb(screen, 255, 140, 20);
            int x = sx(monster->x, cam_x);
            int y = sy(monster->y, cam_y);
            if (a < 0.0f) a = 0.0f;
            radial_glow(screen, x - 7, y - 7, 15, color, a * 0.7f);
            radial_glow(screen, x + 7, y - 7, 15, color, a * 0.7f);
            draw_circle(screen, x - 7, y - 7, 1, colors.text);
            draw_circle(screen, x + 7, y - 7, 1, colors.text);
        }
        if (monster->alert_flash > 0.0f) {
            int x = sx(monster->x, cam_x);
            int y = sy(monster->y, cam_y);
            float progress = 1.0f - monster->alert_flash;
            draw_ring(screen, x, y, 20.0f + progress * 60.0f, colors.warning,
                      monster->alert_flash * 0.8f);
            draw_centered(screen, x - 10, y - 44 - (int)(progress * 10.0f), 20, "!", 4, colors.warning);
        }
    }
    for (i = 0; i < game->keys_total; ++i)
        glimmer_item(screen, &game->keys[i], game, cam_x, cam_y, 5.0f,
                     rgb(screen, 255, 200, 90), 0.45f, 22);
    for (i = 0; i < game->rusty_total; ++i)
        glimmer_item(screen, &game->rusty[i], game, cam_x, cam_y, 5.0f,
                     rgb(screen, 255, 130, 40), 0.45f, 22);
    for (i = 0; i < game->fuses_total; ++i)
        glimmer_item(screen, &game->fuses[i], game, cam_x, cam_y, 4.5f,
                     rgb(screen, 230, 220, 160), 0.4f, 20);
    for (i = 0; i < game->cells_total; ++i)
        glimmer_item(screen, &game->cells[i], game, cam_x, cam_y, 4.5f,
                     rgb(screen, 90, 255, 150), 0.4f, 20);
    for (i = 0; i < game->shards_total; ++i)
        glimmer_item(screen, &game->shards[i], game, cam_x, cam_y, 4.0f,
                     rgb(screen, 160, 220, 255), 0.35f, 16);
    for (i = 0; i < game->generator_count; ++i) {
        const GameGenerator *generator = &game->generators[i];
        float distance = hypotf(generator->x - game->px, generator->y - game->py);
        if (distance < 8.0f) {
            float a = (1.0f - distance / 8.0f) *
                (generator->powered ? 0.5f + 0.2f * sinf(t * 6.0f) : 0.22f + 0.12f * sinf(t * 2.0f));
            radial_glow(screen, sx(generator->x, cam_x), sy(generator->y, cam_y), 46,
                        generator->powered ? rgb(screen, 120, 255, 170) : rgb(screen, 255, 90, 60), a);
            if (generator->spark_t > 0.0f || generator->start_flash > 0.0f) {
                float flash = fmaxf(generator->spark_t, generator->start_flash);
                radial_glow(screen, sx(generator->x, cam_x), sy(generator->y, cam_y) - 8, 60,
                            rgb(screen, 255, 220, 150), flash * 0.8f);
            }
        }
    }
    for (i = 0; i < game->door_count; ++i) {
        const GameDoor *door = &game->doors[i];
        float distance = hypotf(door->x - game->px, door->y - game->py);
        if (door->locked && distance < 6.0f)
            radial_glow(screen, sx(door->x, cam_x), sy(door->y, cam_y), 30,
                        rgb(screen, 255, 60, 30), (1.0f - distance / 6.0f) * 0.4f);
    }
    for (i = 0; i < game->locker_count; ++i) {
        const GameLocker *locker = &game->lockers[i];
        float distance = hypotf(locker->x - game->px, locker->y - game->py);
        if (distance < 4.0f)
            radial_glow(screen, sx(locker->x, cam_x), sy(locker->y, cam_y), 26,
                        rgb(screen, 90, 200, 220), (1.0f - distance / 4.0f) * 0.22f);
    }
    for (i = 0; i < game->ring_count; ++i) {
        const GameRing *ring = &game->rings[i];
            float a = ring->life * ring->strength * 0.5f;
        if (a > 0.01f) draw_ring(screen, sx(ring->x, cam_x), sy(ring->y, cam_y), ring->r * TILE_SIZE,
                                 rgb(screen, 255, (int)(200.0f - ring->strength * 140.0f), 80), a);
    }
    for (i = 0; i < game->particle_count; ++i) {
        const GameParticle *particle = &game->particles[i];
        float a = clampf(particle->life / particle->max_life, 0.0f, 1.0f);
        Uint32 color = (particle->color & 0x00ffffffU) | 0xff000000U;
        fill_ellipse_blend(screen, sx(particle->x, cam_x), sy(particle->y, cam_y),
                           (int)particle->size + 1, (int)particle->size + 1, color, a);
    }
    {
        float exit_distance = hypotf(game->exit_x - game->px, game->exit_y - game->py);
        if (game->exit_open) {
            float a = fmaxf(0.0f, 1.0f - exit_distance / 10.0f) * (0.6f + 0.4f * sinf(t * 4.0f));
            radial_glow(screen, sx(game->exit_x, cam_x), sy(game->exit_y, cam_y), 70,
                        rgb(screen, 120, 255, 160), a * 0.7f);
            if (exit_distance > 2.5f) {
                float angle = atan2f(game->exit_y - game->py, game->exit_x - game->px);
                float radius = (float)(SCREEN_HEIGHT < SCREEN_WIDTH ? SCREEN_HEIGHT : SCREEN_WIDTH) * 0.34f;
                int ax = SCREEN_WIDTH / 2 + (int)(cosf(angle) * radius);
                int ay = SCREEN_HEIGHT / 2 + (int)(sinf(angle) * radius);
                float ac = cosf(angle);
                float as = sinf(angle);
                float xs[4] = {(float)ax + ac * 13.0f,
                               (float)ax - 7.0f * ac + 8.0f * as,
                               (float)ax - 3.0f * ac,
                               (float)ax - 7.0f * ac - 8.0f * as};
                float ys[4] = {(float)ay + as * 13.0f,
                               (float)ay - 7.0f * as - 8.0f * ac,
                               (float)ay - 3.0f * as,
                               (float)ay - 7.0f * as + 8.0f * ac};
                char distance_text[32];
                fill_polygon(screen, xs, ys, 4, colors.safe, 0.8f);
                snprintf(distance_text, sizeof(distance_text), "%dm", (int)exit_distance);
                draw_centered(screen, ax - 20, ay + 22, 40, distance_text, 1, colors.safe);
            }
        } else if (exit_distance < 4.0f) {
            radial_glow(screen, sx(game->exit_x, cam_x), sy(game->exit_y, cam_y), 40,
                        rgb(screen, 255, 40, 40), (1.0f - exit_distance / 4.0f) * 0.3f);
        }
    }
    if (game->hidden) {
        int y;
        int sway = (int)(sinf(t * 1.1f) * 3.0f);
        for (y = -30 + sway; y < SCREEN_HEIGHT + 30; y += 30)
            fill_rect_blend(screen, 0, y, SCREEN_WIDTH, 19, rgb(screen, 0, 0, 0), 0.9f);
    }
    if (game->danger > 0.02f) {
        float pulse = 0.65f + 0.35f * sinf(t * (2.5f + game->danger * 7.0f));
        int band;
        for (band = 0; band < 120; ++band) {
            float alpha = game->danger * pulse * (1.0f - (float)band / 120.0f) * 0.65f;
            Uint32 red = rgb(screen, 150, 0, 0);
            fill_rect_blend(screen, band, 0, 1, SCREEN_HEIGHT, red, alpha);
            fill_rect_blend(screen, SCREEN_WIDTH - 1 - band, 0, 1, SCREEN_HEIGHT, red, alpha);
            fill_rect_blend(screen, 0, band, SCREEN_WIDTH, 1, red, alpha);
            fill_rect_blend(screen, 0, SCREEN_HEIGHT - 1 - band, SCREEN_WIDTH, 1, red, alpha);
        }
    }
    if (game->surge > 0.0f)
        fill_rect_blend(screen, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, rgb(screen, 180, 220, 255),
                        fminf(0.22f, game->surge * 0.16f));
    if (game->blackout > 0.0f)
        fill_rect_blend(screen, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, rgb(screen, 0, 0, 0), 0.3f);
}

static void hud_panel(SDL_Surface *screen, int x, int y, int w, int h)
{
    fill_rect_blend(screen, x, y, w, h, colors.panel, 0.82f);
    draw_outline(screen, x, y, w, h, colors.border);
}

static void hud_bar(SDL_Surface *screen, int x, int y, int width, const char *label,
                    float value, const char *suffix, Uint32 color)
{
    char text[96];
    int percent = (int)(clampf(value, 0.0f, 1.0f) * 100.0f + 0.5f);
    snprintf(text, sizeof(text), "%s", label);
    draw_text(screen, x, y, text, 1, colors.text);
    if (suffix) draw_text(screen, x + width - text_width(suffix, 1), y, suffix, 1, color);
    else {
        snprintf(text, sizeof(text), "%d%%", percent);
        draw_text(screen, x + width - text_width(text, 1), y, text, 1, color);
    }
    draw_rect(screen, x, y + 11, width, 7, colors.background);
    draw_outline(screen, x, y + 11, width, 7, colors.muted);
    draw_rect(screen, x + 2, y + 13, (int)(value * (float)(width - 4)), 3, color);
}

static void draw_heart(SDL_Surface *screen, int x, int y)
{
    draw_circle(screen, x - 4, y - 3, 4, colors.warning);
    draw_circle(screen, x + 4, y - 3, 4, colors.warning);
    draw_rect(screen, x - 8, y - 3, 16, 6, colors.warning);
    draw_rotated_rect(screen, (float)x, (float)y + 5, 12, 10, 0.78539816f, colors.warning, 1.0f);
}

static void format_time(char *out, size_t size, float seconds)
{
    int total = (int)seconds;
    snprintf(out, size, "%02d:%02d", total / 60, total % 60);
}

static void draw_hud(SDL_Surface *screen, const GameState *game, int pad_connected)
{
    char text[160];
    char time_text[32];
    char par_text[32];
    int y;
    hud_panel(screen, 16, 16, 170, 68);
    snprintf(text, sizeof(text), "LV %d - %s", game->level, game->name);
    draw_text(screen, 30, 28, text, 1, colors.warning);
    snprintf(text, sizeof(text), "%06d", game->score);
    draw_text(screen, 30, 44, text, 4, colors.active);

    y = 100;
    hud_bar(screen, 16, y, 208, game->light_on ? "BATTERY - ON" : "BATTERY - CHARGING",
            game->battery / 100.0f, NULL, game->battery < 25.0f ? colors.warning : colors.active);
    y += 30;
    hud_bar(screen, 16, y, 208, "STAMINA", game->stamina / 100.0f, NULL,
            game->exhausted ? colors.muted : colors.safe);
    y += 30;
    hud_bar(screen, 16, y, 208, "NOISE", game->noise_level,
            game->noise_level > 0.6f ? "LOUD" : game->noise_level > 0.2f ? "AUDIBLE" : "QUIET",
            game->noise_level > 0.6f ? colors.warning : colors.active);
    y += 30;
    if (game->hidden) draw_text(screen, 16, y, game->hide_witnessed ? "IT SAW YOU HIDE" : "HIDDEN", 1,
                                game->hide_witnessed ? colors.warning : colors.safe);
    else if (game->spotted) draw_text(screen, 16, y, "SPOTTED", 1, colors.warning);
    else if (game->crouching) draw_text(screen, 16, y, "CROUCHED", 1, colors.safe);

    hud_panel(screen, 1050, 16, 112, 30);
    draw_centered(screen, 1050, 25, 112, "SOUND ON", 1, colors.text);
    hud_panel(screen, 1174, 16, 82, 30);
    draw_centered(screen, 1174, 25, 82, "PAUSE", 1, colors.text);
    hud_panel(screen, 1050, 58, 206, 124);
    for (y = 0; y < game->lives && y < 3; ++y) draw_heart(screen, 1150 + y * 30, 78);
    draw_text(screen, 1064, 96, "KEYS", 1, colors.text);
    snprintf(text, sizeof(text), "%d/%d", game->keys_collected, game->keys_total);
    draw_text(screen, 1242 - text_width(text, 1), 96, text, 1,
              game->keys_collected >= game->keys_total ? colors.safe : colors.active);
    draw_text(screen, 1064, 114, "POWER", 1, colors.text);
    snprintf(text, sizeof(text), "%d/%d", game->power_count, game->generator_count);
    draw_text(screen, 1242 - text_width(text, 1), 114, text, 1,
              game->power_count >= game->generator_count ? colors.safe : colors.warning);
    snprintf(text, sizeof(text), "RUSTY X%d", game->rusty_keys);
    draw_text(screen, 1064, 136, text, 1, colors.active);
    snprintf(text, sizeof(text), "FUSE X%d", game->fuses_held);
    draw_text(screen, 1170, 136, text, 1, colors.active);
    format_time(time_text, sizeof(time_text), game->time);
    format_time(par_text, sizeof(par_text), game->cfg.par_time);
    snprintf(text, sizeof(text), "%s / %s", time_text, par_text);
    draw_text(screen, 1064, 158, text, 1, game->time > game->cfg.par_time ? colors.warning : colors.muted);

    draw_text(screen, 480, 28, pad_connected ? "PAD 0: CONNECTED" : "PAD 0: DISCONNECTED", 1,
              pad_connected ? colors.safe : colors.warning);
    if (game->message_timer > 0.0f && game->message[0] != '\0')
        draw_wrapped(screen, 370, 115, 540, game->message, 4, colors.warning);
    if (game->event_timer > 0.0f && game->event[0] != '\0')
        draw_wrapped(screen, 340, 194, 600, game->event, 2, colors.active);
    if (game->prompt_type != GAME_PROMPT_NONE && game->mode == GAME_PLAYING) {
        hud_panel(screen, 370, 606, 540, 60);
        draw_centered(screen, 370, 620, 540, game->prompt, 1,
                      game->prompt_enabled ? colors.active : colors.warning);
        draw_centered(screen, 370, 640, 540,
                      game->prompt_hold > 0.0f ? "HOLD CROSS" : "PRESS CROSS", 1, colors.muted);
        if (game->prompt_hold > 0.0f)
            draw_rect(screen, 410, 654, (int)(460.0f * game->prompt_progress), 4, colors.active);
    }
    draw_text(screen, 16, 692,
              "LS MOVE  RS AIM  L1 RUN  L2 CROUCH  CROSS USE  TRI LIGHT  SELECT MAP  START PAUSE  PS EXIT",
              1, colors.muted);
}

static void draw_map_overlay(SDL_Surface *screen, const GameState *game)
{
    int tile = 700 / game->maze.cols;
    int x0;
    int y0;
    int c;
    int r;
    int i;
    if (tile > 22) tile = 22;
    if (tile < 8) tile = 8;
    x0 = (SCREEN_WIDTH - tile * game->maze.cols) / 2;
    y0 = (SCREEN_HEIGHT - tile * game->maze.rows) / 2 + 20;
    fill_rect_blend(screen, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, rgb(screen, 0, 0, 0), 0.88f);
    draw_centered(screen, 0, 30, SCREEN_WIDTH, "LABYRINTH MAP", 4, colors.active);
    for (r = 0; r < game->maze.rows; ++r) for (c = 0; c < game->maze.cols; ++c) {
        int tile_index = r * game->maze.cols + c;
        draw_rect(screen, x0 + c * tile, y0 + r * tile, tile, tile,
                  game->maze.walls[tile_index] ? rgb(screen, 60, 30, 30) : rgb(screen, 30, 26, 25));
    }
    for (i = 0; i < game->keys_total; ++i) if (!game->keys[i].taken) {
        int tile_index = game->keys[i].tile;
        draw_rect(screen, x0 + (tile_index % game->maze.cols) * tile + 2,
                  y0 + (tile_index / game->maze.cols) * tile + 2, 4, 4, colors.active);
    }
    for (i = 0; i < game->generator_count; ++i) {
        int tile_index = game->generators[i].tile;
        draw_rect(screen, x0 + (tile_index % game->maze.cols) * tile + 2,
                  y0 + (tile_index / game->maze.cols) * tile + 2, 5, 5,
                  game->generators[i].powered ? colors.safe : colors.warning);
    }
    draw_circle(screen, x0 + (int)(game->px * tile), y0 + (int)(game->py * tile), 4, colors.player);
    draw_centered(screen, 0, SCREEN_HEIGHT - 40, SCREEN_WIDTH, "SELECT: CLOSE MAP", 1, colors.muted);
}

static void draw_overlay(SDL_Surface *screen, const GameState *game)
{
    const char *title = NULL;
    if (game->map_visible) draw_map_overlay(screen, game);
    if (game->mode == GAME_PAUSED) title = "PAUSED";
    else if (game->mode == GAME_LEVEL_COMPLETE) title = "LEVEL CLEAR";
    else if (game->mode == GAME_OVER) title = "GAME OVER";
    else if (game->mode == GAME_WON) title = "YOU ESCAPED";
    if (!title) return;
    fill_rect_blend(screen, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, rgb(screen, 0, 0, 0), 0.68f);
    hud_panel(screen, 300, 230, 680, 220);
    draw_centered(screen, 300, 270, 680, title, 4, colors.active);
    draw_centered(screen, 300, 340, 680, "CROSS OR START TO CONTINUE", 1, colors.text);
    if (game->mode == GAME_PAUSED) draw_centered(screen, 300, 380, 680, "START TO RESUME", 1, colors.muted);
}
