#ifndef PLAYER_H
#define PLAYER_H

#include <stdbool.h>
#include <stdint.h>

#include "folder.h"

typedef enum { STOPPED, PLAYING, PAUSED } state_t;

// What plays, or was the last to
typedef struct {
    state_t state;
    bool shuffled;
    char folder[MAX_PATH];
    char name[MAX_NAME + 1];  // "" before the first one
} player_t;
extern player_t player;

void player_poll(void);       // The music. Whatever takes long must call this on the way
void player_update(void);     // Once a turn of the main loop: goes on to the next track

bool player_play(const char *folder, const char *name);
void player_first(const char *folder);  // Its first track
void player_random(const char *folder); // Any track
void player_next(void);
void player_back(void);       // To the track's start, or from there to the one before
void player_pause(void);      // or go on, or start again
void player_stop(void);
void player_seek(int8_t seconds);
void player_loop(void);
void player_shuffle(void);

#endif
