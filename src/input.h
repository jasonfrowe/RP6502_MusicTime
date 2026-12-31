#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>

typedef enum {
    ACTION_NONE,
    ACTION_UP,
    ACTION_DOWN,
    ACTION_PAGE_UP,
    ACTION_PAGE_DOWN,
    ACTION_FIRST,
    ACTION_LAST,
    ACTION_SELECT,
    ACTION_PARENT,
    ACTION_BACK,
    ACTION_NEXT,
    ACTION_PAUSE,
    ACTION_STOP,
    ACTION_FORWARD,
    ACTION_REWIND,
    ACTION_LOOP,
    ACTION_SHUFFLE,
    ACTION_MENU,
    ACTION_QUIT,
} action_t;

void input_init(void);
action_t input_read(uint8_t frames); // Once a frame. A held key repeats, where that makes sense

#endif
