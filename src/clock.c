#include "clock.h"

#include <rp6502.h>

// The RIA counts milliseconds, whatever the 6502 or the VGA are doing
#define ATTR_CLK_RUN_MS 0x10

#define MAX_MS 500

static uint16_t last;
static uint8_t tenths; // of a sample, left over

static uint16_t now(void) {
    return (uint16_t)ria_attr_get(ATTR_CLK_RUN_MS);
}

void clock_reset(void) {
    last = now();
    tenths = 0;
}

uint16_t clock_samples(void) {
    uint16_t t = now(), ms = t - last, samples = 0;
    if (!ms) return 0;
    last = t;
    if (ms > MAX_MS) ms = MAX_MS;
    // In pieces, so that 16 bits will do
    while (ms > 100) {
        ms -= 100;
        samples += 4410;
    }
    uint16_t n = ms * 441 + tenths;
    tenths = n % 10;
    return samples + n / 10;
}

void clock_wait_ms(uint8_t ms) {
    uint16_t start = now();
    while ((uint16_t)(now() - start) <= ms) {
    }
}
