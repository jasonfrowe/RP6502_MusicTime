#ifndef CLOCK_H
#define CLOCK_H

#include <stdint.h>

// Real time, in VGM's samples of 1/44100 s
void clock_reset(void);
uint16_t clock_samples(void); // since the last call; no more than half a second
void clock_wait_ms(uint8_t ms);

#endif
