#ifndef TEXT_H
#define TEXT_H

#include <stdint.h>

#include "xram.h"

// Colours, in the text and in the roll
enum { BACK, PANEL, DIM, PLAIN, BRIGHT, ACCENT, CURSOR, VOICE_1 }; // and 8 more voices
extern const uint16_t colors[16];

// The rows: 0 is the top line, 1 and 2 are under the title, 3-18 under the piano
#define ROW_TOP    0
#define ROW_INFO   1
#define ROW_TIME   2
#define ROW_LIST   3
#define ROW_FOOT   18

void text_init(void);

// A piece of a row is put together in RAM, then shown at once
void text_begin(uint8_t color, uint8_t back);                // Blank
void text_put(uint8_t x, const char *s, uint8_t most, uint8_t color); // With an ellipsis if it's longer
void text_char(uint8_t x, uint8_t c, uint8_t color);
void text_back(uint8_t x, uint8_t n, uint8_t back);
void text_show(uint8_t row, uint8_t from, uint8_t to);       // to: one past the last column

// One cell of the screen itself
void text_cell(uint8_t row, uint8_t x, uint8_t c, uint8_t color, uint8_t back);

#endif
