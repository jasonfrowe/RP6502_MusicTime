#ifndef FOLDER_H
#define FOLDER_H

#include <stdbool.h>
#include <stdint.h>

#define MAX_PATH 256
#define MAX_NAME 255
#define MAX_ENTRIES 512

typedef enum { ENTRY_UP, ENTRY_FOLDER, ENTRY_TRACK } entry_t;

// The folder that's on the screen
extern char folder_path[MAX_PATH];
extern uint16_t folder_count;
extern bool folder_full; // There was more than fits

bool folder_read(const char *path);  // Sorted: up, folders, tracks
entry_t folder_type(uint16_t i);
const char *folder_name(uint16_t i);
int16_t folder_find(const char *name); // or -1
bool folder_enter(uint16_t i);
bool folder_up(char *left);            // left: MAX_NAME + 1 bytes, for the name of the folder that it left

bool path_join(char *to, const char *folder, const char *name); // false if it's too long
bool is_track(const char *name);

// Which track of a folder comes after one, or before. The folder needn't be the one on
// the screen: then it's read from the disk again. Shuffled, they're in a random order, which begins again after the last.
bool folder_neighbour(const char *path, const char *name, bool forward, bool shuffled, char *to);
void folder_shuffle(uint16_t seed); // A new order

#endif
