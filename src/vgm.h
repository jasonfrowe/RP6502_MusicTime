#ifndef VGM_H
#define VGM_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool open;
    bool ended;
    bool seeking;
    bool has_loop;
    uint32_t position;   // In samples, 44100 a second, with the wait that's going on
    uint32_t total;      // 0 if the file doesn't say
    uint32_t loop_start;
    char title[102];     // From its GD3 tag, in ASCII
    char info[81];       // Game, date and author
} vgm_t;

extern vgm_t vgm;
extern bool vgm_loop; // Go back to the loop's start at the end

const char *vgm_open(const char *path); // NULL, or what's wrong
void vgm_close(void);
void vgm_run(uint16_t samples);         // Plays that much more
uint32_t vgm_heard(void);               // The position without that wait's rest
void vgm_silence(bool quiet);           // For a pause
void vgm_seek(uint32_t position);       // vgm_run() gets there, bit by bit

#endif
