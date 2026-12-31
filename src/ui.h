#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include <stdint.h>

#include "input.h"

// These only note what has to be drawn. ui_draw() does it, a piece at a time, so that the music never waits.
void ui_init(void);
void ui_track(void);                          // Another track, or its state
void ui_state(void);                          // Playing or not, loop, shuffle
void ui_say(const char *what, bool wrong);    // "": the usual line. The text must be a constant
void ui_folder(const char *at);               // Another folder is on the screen, with the cursor on that name or on top
action_t ui_menu(action_t action); // Gives the menu its keys. Returns what's left to do
void ui_browse(action_t action);              // Moves the cursor
uint16_t ui_cursor(void);

void ui_frame(uint8_t frames);                // Once a frame, right after vsync
bool ui_draw(void);                           // One piece; false if there was nothing to do

#endif
