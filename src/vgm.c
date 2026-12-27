#include "vgm.h"

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "clock.h"
#include "opl.h"

#ifndef SEEK_SET
#define SEEK_SET 0
#endif

vgm_t vgm;
bool vgm_loop;

static int fd = -1;
static uint32_t data_at, loop_at;
static bool waveforms;   // The OPL2 has them, its ancestors don't
static bool waited;      // since the loop began, or it would never end
static int32_t due;      // Samples to play yet; less than 0 while waiting for the next command
static bool quiet;       // Paused
static uint32_t target;  // Where seeking goes

static uint8_t buffer[512]; // What one read() of the RIA can bring
static const uint8_t *at, *end;

#define MOST_COMMANDS 1500 // in one go, so that a file that's too much for the 6502 can't lock it up

static uint8_t next(void) {
    if (at == end) {
        int n = vgm.ended ? 0 : read(fd, buffer, sizeof(buffer));
        at = buffer;
        if (n <= 0) {
            // As if the file had an end command, over and over
            vgm.ended = true;
            buffer[0] = 0x66;
            n = 1;
        }
        end = buffer + n;
    }
    return *at++;
}

static bool go_to(uint32_t offset) {
    at = end = buffer;
    return lseek(fd, (off_t)offset, SEEK_SET) >= 0;
}

static uint32_t next32(void) {
    uint32_t v = next();
    v |= (uint16_t)next() << 8;
    v |= (uint32_t)next() << 16;
    return v | (uint32_t)next() << 24;
}

static void skip(uint32_t n) {
    while (n && !vgm.ended) {
        uint16_t here = end - at;
        if (!here) {
            next();
            --n;
        } else {
            if (here > n) here = n;
            at += here;
            n -= here;
        }
    }
}

// ---- The header and the tag ----

static char ascii(uint8_t low, uint8_t high) {
    static const char letters[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    if (!high) {
        if (low >= 0xC0) return letters[low - 0xC0];
        if (low >= 32 && low < 127) return low;
        if (low == '\n' || low == '\r' || low == 0xA0) return ' ';
    } else if (high == 0x20) {
        if (low == 0x18 || low == 0x19) return '\'';
        if (low == 0x1C || low == 0x1D) return '"';
        if (low == 0x13 || low == 0x14) return '-';
    }
    return '?';
}

// Reads one string, all of it, and keeps what fits
static void tag_string(char *to, uint8_t size) {
    uint8_t n = 0;
    while (!vgm.ended) {
        uint8_t low = next(), high = next();
        if (!(low | high)) break;
        if (n + 1 < size) to[n++] = ascii(low, high);
    }
    while (n && to[n - 1] == ' ') --n;
    if (size) to[n] = '\0';
}

static void read_tag(uint32_t offset) {
    static char author[72], game[72], date[16];
    const char *info[3] = {game, date, author};
    if (!offset || !go_to(offset)) return;
    if (next32() != 0x20336447) { // "Gd3 "
        vgm.ended = false;
        return;
    }
    skip(8);
    tag_string(vgm.title, sizeof(vgm.title));
    tag_string(NULL, 0); // The same in Japanese, and so on
    tag_string(game, sizeof(game));
    tag_string(NULL, 0);
    tag_string(NULL, 0);
    tag_string(NULL, 0);
    tag_string(author, sizeof(author));
    tag_string(NULL, 0);
    tag_string(date, sizeof(date));
    vgm.ended = false;

    uint8_t n = 0;
    for (uint8_t i = 0; i < 3; ++i) {
        if (!info[i][0]) continue;
        if (n && n + 4 < (uint8_t)sizeof(vgm.info)) {
            memcpy(vgm.info + n, " \xFA ", 3); // A dot in the middle
            n += 3;
        }
        for (const char *s = info[i]; *s && n + 1 < (uint8_t)sizeof(vgm.info); ++s) vgm.info[n++] = *s;
    }
    vgm.info[n] = '\0';
}

static uint32_t field32(uint8_t offset) {
    return *(const uint32_t *)(buffer + offset);
}

const char *vgm_open(const char *path) {
    uint32_t tag, loop_length;
    bool ym3812, others;

    vgm_close();
    memset(&vgm, 0, sizeof(vgm));
    fd = open(path, O_RDONLY);
    if (fd < 0) return "Can't open the file";
    int n = read(fd, buffer, 0x100);
    if (n < 0x40 || memcmp(buffer, "Vgm ", 4) != 0) {
        const char *why = n > 1 && buffer[0] == 0x1F && buffer[1] == 0x8B
            ? "Compressed: unpack it with gunzip first" : "Not a VGM file";
        vgm_close();
        return why;
    }
    memset(buffer + n, 0, 0x100 - n);

    data_at = field32(0x34);
    data_at = data_at ? data_at + 0x34 : 0x40;
    // Fields that the header is too short for are data already
    if (data_at < 0x100) memset(buffer + (uint8_t)data_at, 0, 0x100 - (uint8_t)data_at);

    // The YM3526 and the Y8950 are an OPL2 with fewer waveforms. Clocks are only there since 1.51.
    ym3812 = field32(0x50) || field32(8) < 0x151;
    others = field32(0x54) || field32(0x58);
    if (!ym3812 && !others) {
        const char *why = field32(0x5C) ? "Made for an OPL3, not an OPL2"
            : field32(0x2C) ? "Made for a YM2612, not an OPL2"
            : field32(0x10) ? "Made for a YM2413, not an OPL2" : "Not made for an OPL2";
        vgm_close();
        return why;
    }

    vgm.total = field32(0x18);
    loop_at = field32(0x1C);
    loop_length = field32(0x20);
    if (loop_at) {
        loop_at += 0x1C;
        vgm.has_loop = true;
        vgm.loop_start = loop_length < vgm.total ? vgm.total - loop_length : 0;
    }
    tag = field32(0x14);
    vgm.open = true;
    read_tag(tag ? tag + 0x14 : 0);
    if (!go_to(data_at)) {
        vgm_close();
        return "Can't read the file";
    }
    due = 0;
    waited = quiet = false;
    waveforms = ym3812;
    opl_reset(waveforms);
    clock_wait_ms(5); // The last notes fade
    opl_mute(false);
    clock_reset();
    return NULL;
}

void vgm_close(void) {
    if (fd >= 0) close(fd);
    fd = -1;
    vgm.open = false;
    vgm.seeking = false;
    opl_mute(true);
}

// ---- Playing ----

static void at_end(void) {
    if (vgm.has_loop && vgm_loop && waited && !vgm.ended && !vgm.seeking && go_to(loop_at)) {
        vgm.position = vgm.loop_start;
        waited = false;
    } else {
        vgm.ended = true;
    }
}

// Bytes after each command that isn't for us, by its high four bits
static const uint8_t extra[16] = {0, 0, 0, 1, 2, 2, 0, 0, 0, 0, 2, 2, 3, 3, 4, 4};

static void other_command(uint8_t c) {
    if (c == 0x67) { // Data for some other chip
        skip(2);
        skip(next32() & 0x7FFFFFFF);
    } else if (c == 0x68) {
        skip(11);
    } else if (c >= 0x90 && c <= 0x95) {
        static const uint8_t stream[6] = {4, 4, 5, 10, 1, 4};
        skip(stream[c - 0x90]);
    } else if (c == 0x4F || c == 0x50) {
        next();
    } else {
        skip(extra[c >> 4]);
    }
}

static void play(uint16_t most) {
    while (due > 0 && !vgm.ended && most--) {
        uint8_t c = next();
        uint16_t wait;
        if (c >= 0x5A && c <= 0x5C) {
            uint8_t reg = next(), value = next();
            if (!vgm.ended) opl_write(reg, value);
            continue;
        }
        if (c >> 4 == 7) {
            wait = (c & 15) + 1;
        } else if (c == 0x61) {
            wait = next();
            wait |= (uint16_t)next() << 8;
        } else if (c == 0x62) {
            wait = 735;
        } else if (c == 0x63) {
            wait = 882;
        } else if (c == 0x66) {
            at_end();
            continue;
        } else if (c >> 4 == 8) { // A YM2612's sample, and a wait
            wait = c & 15;
        } else {
            other_command(c);
            continue;
        }
        if (wait) waited = true;
        due -= wait;
        vgm.position += wait;
    }
}

void vgm_seek(uint32_t position) {
    if (!vgm.open) return;
    if (vgm.total && position > vgm.total) position = vgm.total;
    opl_mute(true);
    if (position < vgm.position) {
        // Only the start is known, so play it all again, without a sound
        if (!go_to(data_at)) return;
        vgm.position = 0;
        vgm.ended = false;
        waited = false;
        opl_reset(waveforms);
    }
    due = 0;
    target = position;
    vgm.seeking = true;
}

uint32_t vgm_heard(void) {
    return due < 0 ? vgm.position + due : vgm.position;
}

void vgm_silence(bool now_quiet) {
    quiet = now_quiet;
    if (!vgm.seeking) opl_mute(quiet);
}

void vgm_run(uint16_t samples) {
    if (!vgm.open || vgm.ended) return;
    if (vgm.seeking) {
        if (vgm.position < target) {
            due = target - vgm.position;
            play(MOST_COMMANDS / 3);
        }
        if (vgm.position >= target || vgm.ended) {
            due = -(int32_t)(vgm.position - target);
            vgm.seeking = false;
            opl_mute(quiet);
        }
        return;
    }
    due += samples;
    if (due > 22050) due = 22050; // Behind by so much that it's better to go on from here
    play(MOST_COMMANDS);
}
