#ifndef STAGE_H
#define STAGE_H

#include <stdbool.h>
#include <stdint.h>

// All that isn't text: the big title, the roll of notes, the piano and the progress bar

void stage_init(void);

void stage_title(const char *s);
bool stage_draw_title(void);       // A letter; false once it's all there

void stage_frame(bool scroll);     // Once a frame, right after vsync: the roll and the piano show voices[]

// In pixels, up to BAR_WIDTH. From `loop` on the bar has another colour
void stage_bar(uint16_t done, uint16_t loop);

#endif
