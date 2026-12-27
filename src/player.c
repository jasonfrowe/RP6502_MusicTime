#include "player.h"

#include <rp6502.h>
#include <string.h>

#include "clock.h"
#include "ui.h"
#include "vgm.h"

player_t player;

// Going from track to track, until one can be played
static int8_t going;         // 1 or -1
static uint16_t skipped;
static bool was_shuffled;
static char origin[MAX_NAME + 1]; // Back there, all have been tried

#define SECOND 44100L

void player_poll(void) {
    if (player.state == STOPPED) return;
    uint16_t samples = clock_samples();
    if (vgm.seeking) vgm_run(0);
    else if (samples && player.state == PLAYING) vgm_run(samples);
}

static uint16_t random(void) {
    return (uint16_t)ria_attr_get(RIA_ATTR_LRAND);
}

// Plays player.name of player.folder
static bool start(void) {
    static char path[MAX_PATH];
    const char *wrong = "The path is too long";
    player.state = STOPPED;
    if (path_join(path, player.folder, player.name)) wrong = vgm_open(path);
    else vgm_close();
    if (wrong) {
        if (!going) ui_track(); // On the way to another, only that one is shown
        ui_say(wrong, true);
        return false;
    }
    player.state = PLAYING;
    ui_track();
    ui_say("", false);
    return true;
}

bool player_play(const char *folder, const char *name) {
    going = 0;
    if (folder != player.folder) strcpy(player.folder, folder);
    if (name != player.name) strcpy(player.name, name);
    return start();
}

static void go(int8_t way) {
    going = way;
    skipped = 0;
    strcpy(origin, player.name);
    was_shuffled = player.shuffled;
}

void player_random(const char *folder) {
    strcpy(player.folder, folder);
    folder_shuffle(random());
    going = 0;
    // The first in a new order
    static char name[MAX_NAME + 1];
    if (!folder_neighbour(folder, "", true, true, name)) {
        ui_say("No tracks here", true);
        return;
    }
    strcpy(player.name, name);
    if (!start()) {
        go(1);
        skipped = 1;
        was_shuffled = true;
    }
}

void player_first(const char *folder) {
    // The one after "" is the first
    strcpy(player.folder, folder);
    player.name[0] = '\0';
    go(1);
}

void player_next(void) {
    if (player.name[0]) go(1);
}

void player_back(void) {
    if (!player.name[0]) return;
    if (player.state == STOPPED || vgm_heard() < 2 * SECOND) {
        go(-1);
    } else {
        vgm_seek(0);
        ui_state();
    }
}

void player_update(void) {
    if (player.state == PLAYING && vgm.ended && !going) go(1);
    if (!going) return;
    static char name[MAX_NAME + 1];
    // One a turn, so that the keys work meanwhile
    if (!folder_neighbour(player.folder, player.name, going > 0, was_shuffled, name) || strcmp(name, origin) == 0) {
        ui_say(skipped ? "Nothing more here that an OPL2 can play" : going > 0 ? "That was the last track"
            : "This is the first track", false);
        going = 0;
        if (skipped) ui_track();
        if (player.state == STOPPED || vgm.ended) player_stop();
        return;
    }
    strcpy(player.name, name);
    if (start()) {
        going = 0;
        if (skipped) ui_say("Skipped what isn't for an OPL2", false);
    } else {
        ++skipped;
    }
}

void player_pause(void) {
    going = 0;
    if (player.state == PLAYING) {
        player.state = PAUSED;
        vgm_silence(true);
    } else if (player.state == PAUSED) {
        vgm_silence(false);
        player.state = PLAYING;
    } else if (player.name[0]) {
        start();
    }
    ui_state();
}

void player_stop(void) {
    going = 0;
    vgm_close();
    player.state = STOPPED;
    ui_state();
}

void player_seek(int8_t seconds) {
    if (player.state == STOPPED) return;
    int32_t to = (int32_t)vgm_heard() + seconds * SECOND;
    vgm_seek(to < 0 ? 0 : to);
}

void player_loop(void) {
    vgm_loop = !vgm_loop;
    ui_state();
    ui_say(!vgm_loop ? "Loop off" : !vgm.open || vgm.has_loop ? "Loop on: tracks repeat from their loop point"
        : "Loop on, but this track has no loop point", false);
}

void player_shuffle(void) {
    player.shuffled = !player.shuffled;
    if (player.shuffled) folder_shuffle(random());
    ui_state();
    ui_say(player.shuffled ? "Shuffle on" : "Shuffle off", false);
}
