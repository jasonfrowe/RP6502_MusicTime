#ifndef OPL_H
#define OPL_H

#include <stdbool.h>
#include <stdint.h>

#define VOICES 9

void opl_init(void);
void opl_reset(bool waveforms);    // As after power-on, for a new piece
void opl_write(uint8_t reg, uint8_t value);

// Quiet, all notes end, and what's written is only remembered. Then the chip gets what it missed.
void opl_mute(bool muted);

// What the screen shows of each voice
typedef struct {
    uint8_t level;  // 0-63, in steps of 0.75 dB: much like the envelope, but slower
    uint8_t note;   // MIDI's number
    bool struck;    // in the last frame
} voice_t;
extern voice_t voices[VOICES];
extern bool opl_drums;             // Voices 7-9 are drums
void opl_watch(uint8_t frames);    // Once a frame

#endif
