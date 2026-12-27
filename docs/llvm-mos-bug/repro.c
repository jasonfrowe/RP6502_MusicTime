// A miscompile in llvm-mos: `if (level)` tests only the low byte of a uint16_t. See README.md
//   mos-rp6502-clang -Oz -fno-lto repro.c     main() returns 0x00; it should be 0x37, as at -O0
#include <stdint.h>
#include <string.h>

typedef struct {
    uint8_t level;
    uint8_t note;
    _Bool struck;
} voice_t;

static uint8_t wanted[256];
static _Bool muted;
voice_t voices[9];
_Bool opl_drums;
static _Bool struck[9];
static uint16_t envelope[9];
static uint16_t pitch_seen[9];
static const uint8_t modulator[9] = {0x00, 0x01, 0x02, 0x08, 0x09, 0x0A, 0x10, 0x11, 0x12};
static const uint16_t fall[16] = {0, 4, 7, 14, 28, 56, 111, 222, 444, 888, 1776, 3552, 7104, 14208, 16384, 16384};

void opl_write(uint8_t reg, uint8_t value) {
    if (!muted && reg >= 0xB0 && reg <= 0xB8 && value & 0x20) struck[reg - 0xB0] = 1;
}

void opl_reset(void) {
    memset(wanted, 0, sizeof(wanted));
    muted = 1;
}

static uint8_t loudness(uint8_t v, _Bool either) {
    uint8_t op = 0x40 + modulator[v];
    uint8_t c = wanted[op + 3] & 63, m = wanted[op] & 63;
    return 63 - (either && m < c ? m : c);
}

void opl_watch(uint8_t frames) {
    static const uint8_t drum_keys[3] = {0x10, 0x09, 0x06};
    uint8_t bd = wanted[0xBD];
    for (uint8_t v = 0; v < 9; ++v) {
        uint8_t op = 3 + modulator[v];
        _Bool drum = opl_drums && v >= 6;
        _Bool on = !muted && (wanted[0xB0 + v] & 0x20 || (drum && bd & drum_keys[v - 6]));
        uint16_t level = envelope[v];
        voices[v].struck = struck[v];
        if (struck[v]) {
            level = (uint16_t)loudness(v, (drum && v > 6) || wanted[0xC0 + v] & 1) << 8;
        } else if (level) { // <-- 0x3800 is taken for 0
            uint8_t sustain = wanted[0x80 + op];
            uint16_t by = fall[sustain & 15], stop = 0;
            if (on) {
                uint8_t held = loudness(v, 0), down = sustain >> 2 & 0x3C;
                uint16_t floor = held > down ? (uint16_t)(held - down) << 8 : 0;
                if (level > floor) by = fall[wanted[0x60 + op] & 15];
            }
            for (uint8_t i = frames; i; --i) level = level > by && level - by > stop ? level - by : stop;
        }
        voices[v].level = level >> 8;
        if (level) {
            uint16_t pitch = (uint16_t)wanted[0xB0 + v] << 8 | wanted[0xA0 + v];
            if (voices[v].struck || pitch != pitch_seen[v]) pitch_seen[v] = pitch;
        }
    }
}

int main(void) {
    memset(wanted, 1, sizeof(wanted)); // so that by = 4
    for (uint8_t v = 0; v < 9; ++v) envelope[v] = 0x3800;
    opl_watch(1);
    return voices[0].level; // (0x3800 - 4) >> 8
}
