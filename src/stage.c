#include "stage.h"

#include <string.h>

#define ART_TABLES
#include "opl.h"
#include "text.h"
#include "xram.h"

static uint16_t mix(uint16_t from, uint16_t to, uint8_t n, uint8_t of) {
    uint8_t c[3];
    static const uint8_t shift[3] = {0, 6, 11};
    for (uint8_t i = 0; i < 3; ++i) {
        uint8_t a = from >> shift[i] & 31, b = to >> shift[i] & 31;
        c[i] = (uint8_t)((a * (of - n) + b * n + of / 2) / of);
    }
    return RGB(c[0], c[1], c[2]);
}

static void place(unsigned config, uint8_t depth, int16_t y, int16_t width, int16_t height, unsigned data, unsigned palette,
                  int16_t x, uint8_t plane, int16_t begin, int16_t end) {
    mode3_config_t c = {
        .y_wrap = true,
        .x_pos_px = x,
        .y_pos_px = y,
        .width_px = width,
        .height_px = height,
        .xram_data_ptr = data,
        .xram_palette_ptr = palette,
    };
    xram0_write(config, &c, sizeof(c));
    xreg_vga_mode3(depth, config, plane, begin, end);
}

// ---- The title ----

#define TITLE_X 12
#define TITLE_TOP 5
#define TITLE_END 628

static char title[102];
static const char *title_next = "";
static uint16_t title_x;
static bool title_clear;

static uint16_t title_width(const char *s) {
    uint16_t w = 0;
    for (; *s; ++s) w += title_advance[*s - 32];
    return w;
}

void stage_title(const char *s) {
    strncpy(title, s, sizeof(title) - 1);
    for (char *c = title; *c; ++c)
        if (*c < 32 || *c > 126) *c = '?';
    if (title_width(title) > TITLE_END - TITLE_X) {
        uint8_t n = strlen(title);
        do title[--n] = '\0';
        while (title_width(title) > TITLE_END - TITLE_X - 3 * 7);
        while (n && title[n - 1] == ' ') title[--n] = '\0';
        strcpy(title + n, "...");
    }
    title_next = title;
    title_x = TITLE_X;
    title_clear = true;
}

bool stage_draw_title(void) {
    static uint8_t glyph[6 * TITLE_FONT_LINES];
    if (title_clear) {
        title_clear = false;
        xram0_set(XRAM(title), 0, TITLE_LINES * TITLE_STRIDE);
        return true;
    }
    if (!*title_next) return false;
    uint8_t c = *title_next++ - 32, columns = title_columns[c], shift = (title_x & 3) * 2;
    xram0_read(glyph, XRAM_TITLE_FONT + title_at[c], columns * TITLE_FONT_LINES);
    unsigned to = XRAM(title) + TITLE_TOP * TITLE_STRIDE + title_x / 4;
    const uint8_t *from = glyph;
    for (uint8_t y = TITLE_FONT_LINES; y; --y, to += TITLE_STRIDE) {
        // The letters overlap by up to a byte or two, so they're added to what's there
        RIA.addr0 = to;
        RIA.step0 = 1;
        RIA.addr1 = to;
        RIA.step1 = 1;
        uint8_t rest = 0;
        for (uint8_t x = columns; x; --x) {
            uint8_t b = *from++;
            uint8_t v = RIA.rw0 | rest | b >> shift;
            RIA.rw1 = v;
            rest = shift ? b << (8 - shift) : 0;
        }
        if (rest) {
            uint8_t v = RIA.rw0 | rest;
            RIA.rw1 = v;
        }
    }
    title_x += title_advance[c];
    return true;
}

// ---- The roll and the piano ----

#define FIRST_KEY 21 // The lowest A
#define NO_KEY 255
#define LOW 3        // Levels under this can't be heard

static uint8_t empty[ROLL_STRIDE]; // A line of the roll
static uint8_t roll_line;
static uint8_t lit[VOICES];
static uint8_t flash[VOICES];

#define KEY_WHITE RGB(28, 28, 29)
#define KEY_BLACK RGB(4, 4, 6)

static uint8_t key_of(uint8_t note) {
    while (note < FIRST_KEY) note += 12;
    while (note >= FIRST_KEY + 88) note -= 12;
    return note - FIRST_KEY;
}

static void color_key(uint8_t key, uint16_t color) {
    xram0_poke16(XRAM(piano_palette) + key * 2, color);
}

void stage_frame(bool scroll) {
    uint8_t shown[VOICES];
    for (uint8_t v = 0; v < VOICES; ++v) {
        shown[v] = voices[v].level >= LOW ? key_of(voices[v].note) : NO_KEY;
        if (voices[v].struck) flash[v] = 3;
        else if (flash[v]) --flash[v];
    }

    if (scroll) {
        // The oldest line, at the top, becomes the newest, at the bottom
        unsigned to = XRAM(roll) + roll_line * (unsigned)ROLL_STRIDE;
        xram0_write(to, empty, sizeof(empty));
        for (uint8_t v = 0; v < VOICES; ++v) {
            uint8_t key = shown[v];
            if (key == NO_KEY) continue;
            uint8_t color = flash[v] ? BRIGHT : VOICE_1 + v;
            color |= color << 4;
            RIA.addr0 = to + key_at[key];
            RIA.step0 = 1;
            RIA.rw0 = color;
            RIA.rw0 = color;
            RIA.rw0 = color;
            RIA.rw0 = color;
            if (key_white[key]) RIA.rw0 = color;
        }
        int16_t y = PIANO_Y - 1 - roll_line;
        for (uint8_t i = 0; i < ROLL_SLICES; ++i)
            xram0_poke16(XRAM(roll_config) + i * sizeof(mode3_config_t) + offsetof(mode3_config_t, y_pos_px), y);
        if (++roll_line == ROLL_LINES) roll_line = 0;
    }

    for (uint8_t v = 0; v < VOICES; ++v)
        if (lit[v] != NO_KEY && lit[v] != shown[v]) color_key(lit[v], key_white[lit[v]] ? KEY_WHITE : KEY_BLACK);
    for (uint8_t v = 0; v < VOICES; ++v) {
        lit[v] = shown[v];
        if (lit[v] != NO_KEY) color_key(lit[v], colors[VOICE_1 + v]);
    }
}

// ---- The progress bar ----

static uint16_t bar_done, bar_loop;

// Two bits a pixel: 1 if it's done, 2 if it's in the loop
static uint8_t bar_byte(uint8_t i) {
    uint8_t b = 0;
    uint16_t x = i * 4;
    for (uint8_t n = 4; n; --n, ++x) b = b << 2 | (x < bar_done) | (x >= bar_loop) << 1;
    return b;
}

void stage_bar(uint16_t done, uint16_t loop) {
    uint8_t from = 0, to = BAR_STRIDE - 1;
    if (loop == bar_loop) {
        if (done == bar_done) return;
        from = (done < bar_done ? done : bar_done) / 4;
        to = (done < bar_done ? bar_done : done) / 4;
        if (to > BAR_STRIDE - 1) to = BAR_STRIDE - 1;
    }
    bar_done = done;
    bar_loop = loop;
    for (;; ++from) {
        xram0_poke8(XRAM(bar) + from, bar_byte(from));
        if (from == to) break;
    }
}

// ---- All of it ----

static void palettes(void) {
    uint16_t row[16];
    // The title goes from white to amber
    for (uint8_t i = 0; i < TITLE_SLICES; ++i) {
        uint16_t ink = mix(RGB(31, 31, 31), RGB(31, 20, 6), i, TITLE_SLICES - 1);
        for (uint8_t n = 0; n < 4; ++n) row[n] = mix(colors[BACK], ink, n, 3);
        xram0_write(XRAM(title_palette[0]) + i * 8, row, 8);
    }
    // The roll fades as it goes up
    for (uint8_t i = 0; i < ROLL_SLICES; ++i) {
        for (uint8_t n = 0; n < 16; ++n) row[n] = mix(colors[BACK], colors[n], i + 1, ROLL_SLICES);
        xram0_write(XRAM(roll_palette[0]) + i * 32, row, 32);
    }
    for (uint8_t key = 0; key < 88; ++key) color_key(key, key_white[key] ? KEY_WHITE : KEY_BLACK);
    color_key(PIANO_FELT, RGB(14, 3, 5));
    color_key(PIANO_GAP, RGB(7, 7, 9));
    color_key(PIANO_EDGE, RGB(1, 1, 2));
    color_key(PIANO_FRONT, RGB(9, 9, 12));
    color_key(PIANO_LIP, RGB(18, 18, 21));
    row[0] = RGB(6, 7, 12);
    row[1] = colors[ACCENT];
    row[2] = RGB(9, 11, 19);
    row[3] = RGB(31, 17, 6);
    xram0_write(XRAM(bar_palette), row, 8);
}

void stage_init(void) {
    static const uint8_t bands[PIANO_LINES + 2] = {0, 2, 24, 27, 36, 39, 40}; // Lines of the piano, from the top
    palettes();
    xram0_set(XRAM(title), 0, TITLE_LINES * TITLE_STRIDE);
    memset(lit, NO_KEY, sizeof(lit));

    // A faint line to the left of each C
    for (uint8_t key = 3; key < 88; key += 12) empty[key_at[key] - 1] = CURSOR;
    for (uint8_t y = 0; y < ROLL_LINES; ++y) xram0_write(XRAM(roll) + y * (unsigned)ROLL_STRIDE, empty, sizeof(empty));

    for (uint8_t i = 0; i < TITLE_SLICES; ++i)
        place(XRAM(title_config[0]) + i * sizeof(mode3_config_t), MODE3_2BPP, TITLE_Y, 640, TITLE_LINES, XRAM(title),
              XRAM(title_palette[0]) + i * 8, 0, 0, TITLE_Y + i * 4, TITLE_Y + i * 4 + 4);
    for (uint8_t i = 0; i < ROLL_SLICES; ++i)
        place(XRAM(roll_config[0]) + i * sizeof(mode3_config_t), MODE3_4BPP, ROLL_Y, 640, ROLL_LINES, XRAM(roll),
              XRAM(roll_palette[0]) + i * 32, 0, 0, ROLL_Y + i * 12, ROLL_Y + i * 12 + 12);
    for (uint8_t i = 0; i < PIANO_LINES + 1; ++i) {
        // Each is one line high, repeated. The first one is at the bottom too
        uint8_t n = i % PIANO_LINES;
        place(XRAM(piano_config[0]) + n * sizeof(mode3_config_t), MODE3_8BPP, 0, 640, 1, XRAM(piano[0]) + n * 640,
              XRAM(piano_palette), 0, 0, PIANO_Y + bands[i], PIANO_Y + bands[i + 1]);
    }
    bar_loop = 1; // Not what it will be
    stage_bar(0, BAR_WIDTH);
    place(XRAM(bar_config), MODE3_2BPP, 0, BAR_WIDTH, 1, XRAM(bar), XRAM(bar_palette), 80, 1, INFO_Y + 21, INFO_Y + 27);
}
