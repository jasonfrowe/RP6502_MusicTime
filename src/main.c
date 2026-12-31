#include <rp6502.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

#include "folder.h"
#include "input.h"
#include "opl.h"
#include "player.h"
#include "ui.h"

// Without malloc(), which takes 4 KB. The RIA has no more arguments than this.
void *__argv_mem(size_t size) {
    static char memory[512];
    return size <= sizeof(memory) ? memory : NULL;
}

static void open_folder(uint16_t i) {
    if (folder_enter(i)) {
        ui_folder(NULL);
    } else {
        ui_say("Can't open the folder", true);
    }
}

static void folder_above(void) {
    static char left[MAX_NAME + 1];
    if (folder_up(left)) ui_folder(left);
}

static void select(void) {
    uint16_t i = ui_cursor();
    if (i >= folder_count) return;
    switch (folder_type(i)) {
    case ENTRY_UP: folder_above(); break;
    case ENTRY_FOLDER: open_folder(i); break;
    case ENTRY_TRACK: player_play(folder_path, folder_name(i)); break;
    }
}

// Options, and a folder or a track to begin with. Returns a track to play, or NULL.
static const char *begin(int argc, char **argv, bool *play) {
    static char path[MAX_PATH];
    const char *track = NULL;
    if (!getcwd(path, sizeof(path))) strcpy(path, "/");
    for (int i = 1; i < argc; ++i) {
        char *arg = argv[i];
        if (arg[0] == '-') {
            while (*++arg) {
                if (*arg == 'p') *play = true;
                if (*arg == 's') player_shuffle();
            }
            continue;
        }
        if (is_track(arg)) {
            char *slash = strrchr(arg, '/');
            track = slash ? slash + 1 : arg;
            if (!slash) continue;
            // The folder keeps its slash if there's nothing else
            if (slash == arg || slash[-1] == ':') {
                memmove(slash + 2, slash + 1, strlen(slash + 1) + 1);
                track = ++slash + 1;
            }
            *slash = '\0';
        }
        if (arg[0] == '/' || strchr(arg, ':')) {
            if (strlen(arg) < sizeof(path)) strcpy(path, arg);
        } else {
            static char here[MAX_PATH];
            strcpy(here, path);
            if (!path_join(path, here, arg)) strcpy(path, here);
        }
    }
    bool found = folder_read(path) || folder_read("/");
    ui_folder(track);
    if (!found) ui_say("Can't read the folder", true);
    return track;
}

int main(int argc, char **argv) {
    bool play = false;
    opl_init();
    input_init();
    ui_init();
    const char *track = begin(argc, argv, &play);
    if (track) {
        player_play(folder_path, track);
    } else if (play) {
        if (player.shuffled) player_random(folder_path);
        else player_first(folder_path);
    }

    uint8_t vsync = RIA.vsync;
    for (;;) {
        player_poll();
        uint8_t frames = RIA.vsync - vsync;
        if (!frames) {
            if (!ui_draw()) player_update(); // Only when the screen is up to date, as this may take long
            continue;
        }
        vsync += frames;
        ui_frame(frames);
        player_poll();

        action_t action = ui_menu(input_read(frames));
        switch (action) {
        case ACTION_NONE: break;
        case ACTION_SELECT: select(); break;
        case ACTION_PARENT: folder_above(); break;
        case ACTION_BACK: player_back(); break;
        case ACTION_NEXT: player_next(); break;
        case ACTION_PAUSE: player_pause(); break;
        case ACTION_STOP: player_stop(); break;
        case ACTION_FORWARD: player_seek(5); break;
        case ACTION_REWIND: player_seek(-5); break;
        case ACTION_LOOP: player_loop(); break;
        case ACTION_SHUFFLE: player_shuffle(); break;
        case ACTION_QUIT: player_stop(); return 0;
        default: ui_browse(action);
        }
    }
}
