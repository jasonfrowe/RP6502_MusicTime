#ifndef XRAM_H
#define XRAM_H

// The map of XRAM. The names XRAM_... are used by CMakeLists.txt too, to load the art.
// Structures and macros of the hardware are from https://picocomputer.github.io/vga.html and ria.html.

#include <rp6502.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "art.h"

#define xreg_vga_canvas(...) xreg(0x1, 0x0, 0x00, __VA_ARGS__)
#define xreg_vga_mode1(...) xreg(0x1, 0x0, 0x01, 1, __VA_ARGS__)
#define xreg_vga_mode3(...) xreg(0x1, 0x0, 0x01, 3, __VA_ARGS__)
#define CANVAS_640X480 3
#define MODE1_4BPP 0x02
#define MODE1_8X16 0x08
#define MODE3_2BPP 0x01
#define MODE3_4BPP 0x02
#define MODE3_8BPP 0x03

typedef struct {
    bool x_wrap;
    bool y_wrap;
    int16_t x_pos_px;
    int16_t y_pos_px;
    int16_t width_chars;
    int16_t height_chars;
    uint16_t xram_data_ptr;
    uint16_t xram_palette_ptr;
    uint16_t xram_font_ptr;
} mode1_config_t;

typedef struct {
    bool x_wrap;
    bool y_wrap;
    int16_t x_pos_px;
    int16_t y_pos_px;
    int16_t width_px;
    int16_t height_px;
    uint16_t xram_data_ptr;
    uint16_t xram_palette_ptr;
} mode3_config_t;

// RGB555, opaque. Each is 0-31.
#define RGB(r, g, b) ((uint16_t)((unsigned)(b) << 11 | (unsigned)(g) << 6 | 0x20 | (r)))

// The screen, from the top. Text has 19 rows, in three pieces.
#define COLS        80
#define TITLE_Y     16
#define TITLE_LINES 40
#define INFO_Y      56
#define ROLL_Y      88
#define ROLL_LINES  96
#define PIANO_Y     184
#define LIST_Y      224
#define TEXT_ROWS   19

#define TITLE_STRIDE 160            // 640 pixels in 2 bits
#define TITLE_SLICES 10             // Each has a palette of its own, for a gradient
#define ROLL_STRIDE  320            // 640 pixels in 4 bits
#define ROLL_SLICES  8              // The same, to fade out
#define PIANO_LINES  5
#define BAR_WIDTH    480
#define BAR_STRIDE   (BAR_WIDTH / 4)

typedef struct {
    uint8_t text[TEXT_ROWS * COLS * 2];
    uint8_t title[TITLE_LINES * TITLE_STRIDE];
    uint8_t roll[ROLL_LINES * (unsigned)ROLL_STRIDE];
    uint8_t title_font[TITLE_FONT_SIZE];
    uint8_t ui_font[4096];
    uint8_t piano[PIANO_LINES * 640];
    uint8_t bar[BAR_STRIDE];

    uint16_t text_palette[16];
    uint16_t title_palette[TITLE_SLICES][4];
    uint16_t roll_palette[ROLL_SLICES][16];
    uint16_t piano_palette[256];
    uint16_t bar_palette[4];

    mode1_config_t text_config[3];
    mode3_config_t title_config[TITLE_SLICES];
    mode3_config_t roll_config[ROLL_SLICES];
    mode3_config_t piano_config[PIANO_LINES];
    mode3_config_t bar_config;
} xram_t;

#define XRAM(member) ((unsigned)offsetof(xram_t, member))
#define XRAM_TITLE_FONT XRAM(title_font)
#define XRAM_UI_FONT XRAM(ui_font)
#define XRAM_PIANO XRAM(piano)

#define XRAM_OPL 0xFE00u      // 256 registers
#define XRAM_FPGA_OPL 0xFF00u // or the sound card's two bytes
#define XRAM_GAMEPADS 0xFF78u
#define XRAM_KEYBOARD 0xFFA0u

_Static_assert(sizeof(xram_t) <= XRAM_OPL, "XRAM is full");

#endif
