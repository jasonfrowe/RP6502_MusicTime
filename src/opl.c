#include "opl.h"

#include <string.h>

#include "xram.h"

#define KEY_ON 0x20
#define DRUMS  0x20
#define LAST   0xF5

static uint8_t wanted[256]; // The registers as the music has them
static uint8_t chip[256];   // and as they are, which differs while it's muted
static bool muted;

voice_t voices[VOICES];
bool opl_drums;

static bool struck[VOICES];    // since the last frame
static uint16_t envelope[VOICES]; // The level in 8.8
static uint16_t pitch_seen[VOICES];

static const uint8_t modulator[VOICES] = {0x00, 0x01, 0x02, 0x08, 0x09, 0x0A, 0x10, 0x11, 0x12};

static void send(uint8_t reg, uint8_t value) {
    // A write takes the OPL2 27 us, and only 256 can wait. Many aren't needed.
    if (chip[reg] == value) return;
    chip[reg] = value;
#ifdef USE_NATIVE_OPL2
    RIA.addr1 = XRAM_OPL + reg;
    RIA.rw1 = value;
#else
    RIA.addr1 = XRAM_FPGA_OPL;
    RIA.step1 = 1;
    RIA.rw1 = reg;
    RIA.rw1 = value;
#endif
}

void opl_write(uint8_t reg, uint8_t value) {
    // No timers, and nothing of the Y8950's own
    if (reg > LAST || (reg < 0x20 && reg != 0x01 && reg != 0x08)) return;
    if (!muted) {
        if (reg >= 0xB0) {
            uint8_t begun = value & ~wanted[reg];
            if (reg <= 0xB8) {
                if (begun & KEY_ON) struck[reg - 0xB0] = true;
            } else if (reg == 0xBD && value & DRUMS) {
                if (begun & 0x10) struck[6] = true;
                if (begun & 0x09) struck[7] = true; // Snare and hi-hat
                if (begun & 0x06) struck[8] = true; // Tom and cymbal
            }
        }
        send(reg, value);
    }
    wanted[reg] = value;
}

static void silence(void) {
    // With the fastest release: with a slow one a note would go on under the registers of the next piece
    for (uint8_t v = 0; v < VOICES; ++v) {
        uint8_t op = 0x80 + modulator[v];
        send(op, chip[op] | 15);
        send(op + 3, chip[op + 3] | 15);
        send(0xB0 + v, chip[0xB0 + v] & ~KEY_ON);
    }
    send(0xBD, chip[0xBD] & 0xE0);
}

void opl_mute(bool mute) {
    if (mute == muted) return;
    muted = mute;
    if (mute) {
        silence();
        return;
    }
    // The keys come last in the registers, but for the drums', which wait for the waveforms
    for (uint8_t reg = 1; reg <= LAST; ++reg)
        if (reg != 0xBD) send(reg, wanted[reg]);
    send(0xBD, wanted[0xBD]);
}

void opl_reset(bool waveforms) {
    memset(wanted, 0, sizeof(wanted));
    memset(struck, 0, sizeof(struck));
    if (waveforms) wanted[0x01] = 0x20;
}

void opl_init(void) {
#ifdef USE_NATIVE_OPL2
    xram0_set(XRAM_OPL, 0, 256);
    xreg(0, 1, 0x01, XRAM_OPL);
#else
    xreg(2, 0, 0, 1, XRAM_FPGA_OPL);
#endif
    memset(chip, 0xFF, sizeof(chip));
    muted = true;
    opl_reset(false);
    for (uint8_t reg = 1; reg <= LAST; ++reg) send(reg, 0);
}

// ---- For the screen ----

// How far the level falls in a frame, by the rate. The chip's envelope falls 96 dB in 39.3 s at 1, in half
// of that at 2, and so on. This is four times slower, as most of it would be too short to see.
static const uint16_t fall[16] = {0, 4, 7, 14, 28, 56, 111, 222, 444, 888, 1776, 3552, 7104, 14208, 16384, 16384};

// In semitones
static const int8_t multiple[16] = {-12, 0, 12, 19, 24, 28, 31, 34, 36, 38, 40, 40, 43, 43, 47, 47};

static uint8_t note_of(uint8_t v) {
    // The F-numbers in 512-1023 where the next note begins, after G
    static const uint16_t next[12] = {532, 564, 597, 633, 670, 710, 752, 797, 845, 895, 948, 1004};
    uint8_t b = wanted[0xB0 + v];
    uint16_t f = (uint16_t)(b & 3) << 8 | wanted[0xA0 + v];
    int16_t note = 19 + 12 * (b >> 2 & 7);
    if (!f) return 0;
    while (f < 512) {
        f <<= 1;
        note -= 12;
    }
    for (uint8_t i = 0; i < 12 && f >= next[i]; ++i) ++note;

    // What's heard is mostly the lower of the two operators
    uint8_t op = 0x20 + modulator[v];
    int8_t m = multiple[wanted[op] & 15], c = multiple[wanted[op + 3] & 15];
    note += m < c ? m : c;
    return note < 0 ? 0 : note > 127 ? 127 : note;
}

static uint8_t loudness(uint8_t v, bool either) {
    uint8_t op = 0x40 + modulator[v];
    uint8_t c = wanted[op + 3] & 63, m = wanted[op] & 63;
    return 63 - (either && m < c ? m : c);
}

void opl_watch(uint8_t frames) {
    static const uint8_t drum_keys[3] = {0x10, 0x09, 0x06};
    uint8_t bd = wanted[0xBD];
    opl_drums = bd & DRUMS;
    if (frames > 4) frames = 4;
    for (uint8_t v = 0; v < VOICES; ++v) {
        uint8_t op = 3 + modulator[v];
        bool drum = opl_drums && v >= 6;
        bool on = !muted && (wanted[0xB0 + v] & KEY_ON || (drum && bd & drum_keys[v - 6]));
        uint16_t level = envelope[v];
        voices[v].struck = struck[v];
        if (struck[v]) {
            struck[v] = false;
            level = (uint16_t)loudness(v, (drum && v > 6) || wanted[0xC0 + v] & 1) << 8;
        } else if (level < 256) {
            // Not `if (level)`: llvm-mos gets that wrong here. See tools/check_flags.py
            level = 0;
        } else {
            uint8_t sustain = wanted[0x80 + op];
            uint16_t by = fall[sustain & 15], stop = 0;
            if (on) {
                uint8_t held = loudness(v, false), down = sustain >> 2 & 0x3C;
                uint16_t floor = held > down ? (uint16_t)(held - down) << 8 : 0;
                if (level > floor) {
                    by = fall[wanted[0x60 + op] & 15];
                    stop = floor;
                } else if (wanted[0x20 + op] & 0x20) {
                    by = 0;
                }
            } else if (by < 256) {
                by = 256; // Rate 0 rings forever: not on the screen
            }
            for (uint8_t i = frames; i; --i) level = level > by && level - by > stop ? level - by : stop;
        }
        envelope[v] = level;
        voices[v].level = level >> 8;
        if (level >= 256) {
            uint16_t pitch = (uint16_t)wanted[0xB0 + v] << 8 | wanted[0xA0 + v];
            if (voices[v].struck || pitch != pitch_seen[v]) {
                pitch_seen[v] = pitch;
                voices[v].note = note_of(v);
            }
        }
    }
}
