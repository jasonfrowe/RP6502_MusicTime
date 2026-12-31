#include "ui.h"

#include <string.h>

#include "folder.h"
#include "opl.h"
#include "player.h"
#include "stage.h"
#include "text.h"
#include "vgm.h"

#define LIST_ROWS  14
#define LIST_WIDTH 54 // Then there's the panel
#define PANEL_X    55
#define METER_X    58
#define METER_CELLS 14
#define NOTE_X     74
#define SAY_FRAMES 300

static uint16_t cursor, top;
static uint16_t playing; // The row of the track that plays, if it's in this folder

// What has to be drawn
static uint16_t rows;      // A bit for each row of the list
static uint16_t panel;     // and of the panel
static bool head, info, foot, place;
static bool title;

static const char *said = "";
static bool said_wrong;
static uint16_t said_for;

static uint8_t meter[VOICES], note[VOICES]; // As shown
static bool drums;
static uint16_t shown_second;
static uint8_t since_time;

static bool same_folder(void) {
    return player.name[0] && strcmp(player.folder, folder_path) == 0;
}

static bool is_playing(uint16_t i) {
    return folder_type(i) == ENTRY_TRACK && strcmp(folder_name(i), player.name) == 0;
}

// ---- The menu, over the list ----

#define MENU_ROW   3 // In the list's rows
#define MENU_X     14
#define MENU_WIDTH 26
static const char *const menu_text[] = {"RESUME", "STOP", "LOOP", "SHUFFLE", "QUIT"};
static const uint8_t menu_does[] = {ACTION_NONE, ACTION_STOP, ACTION_LOOP, ACTION_SHUFFLE, ACTION_QUIT};
#define MENU_LINES (sizeof(menu_does) / sizeof(menu_does[0]))

static uint8_t menu; // 0: it's closed; else the line, from 1

// ---- What changes ----

static void center(void) {
    top = cursor > LIST_ROWS / 2 ? cursor - LIST_ROWS / 2 : 0;
    if (top + LIST_ROWS > folder_count) top = folder_count > LIST_ROWS ? folder_count - LIST_ROWS : 0;
}

static void see(uint16_t i) {
    rows |= 1u << (cursor - top); // It was in view
    cursor = i;
    uint16_t old = top;
    if (cursor < top) top = cursor;
    if (cursor >= top + LIST_ROWS) top = cursor - (LIST_ROWS - 1);
    if (top > old + LIST_ROWS || top + LIST_ROWS < old) center();
    if (top != old) rows = (1u << LIST_ROWS) - 1;
    else rows |= 1u << (cursor - top);
    place = true;
}

void ui_folder(const char *at) {
    int16_t i = at ? folder_find(at) : -1;
    cursor = top = 0;
    if (i > 0) {
        cursor = i;
        if (i >= LIST_ROWS) center();
    }
    playing = 0xFFFF;
    if (!player.name[0]) playing = cursor;
    else if (same_folder()) playing = folder_find(player.name);
    ui_say(folder_full ? "Too many files: these aren't all" : "", folder_full);
    rows = (1u << LIST_ROWS) - 1;
    place = true;
}

void ui_browse(action_t action) {
    uint16_t last = folder_count ? folder_count - 1 : 0, to = cursor;
    switch (action) {
    case ACTION_UP: to = cursor ? cursor - 1 : 0; break;
    case ACTION_DOWN: to = cursor + 1; break;
    case ACTION_PAGE_UP: to = cursor > LIST_ROWS ? cursor - LIST_ROWS : 0; break;
    case ACTION_PAGE_DOWN: to = cursor + LIST_ROWS; break;
    case ACTION_FIRST: to = 0; break;
    case ACTION_LAST: to = last; break;
    default: break;
    }
    if (to > last) to = last;
    if (to != cursor) see(to);
}

action_t ui_menu(action_t action) {
    action_t does = ACTION_NONE;
    if (!menu) {
        if (action != ACTION_MENU) return action;
        menu = 1;
    } else if (action == ACTION_UP) {
        menu = menu > 1 ? menu - 1 : MENU_LINES;
    } else if (action == ACTION_DOWN) {
        menu = menu < MENU_LINES ? menu + 1 : 1;
    } else if (action == ACTION_SELECT) {
        does = menu_does[menu - 1];
        if (does != ACTION_LOOP && does != ACTION_SHUFFLE) menu = 0; // It stays open to show those
    } else if (action == ACTION_MENU || action == ACTION_PARENT) {
        menu = 0;
    } else {
        // The rest works as ever, but for what moves the cursor
        return action == ACTION_PAGE_UP || action == ACTION_PAGE_DOWN || action == ACTION_FIRST || action == ACTION_LAST ? ACTION_NONE : action;
    }
    rows |= ((1u << (MENU_LINES + 2)) - 1) << MENU_ROW;
    return does;
}

uint16_t ui_cursor(void) {
    return cursor;
}

void ui_track(void) {
    static char name[MAX_NAME + 1];
    if (same_folder()) {
        // The cursor goes along, if it was on the track that played
        bool follow = cursor == playing;
        int16_t i = folder_find(player.name);
        if (i >= 0) {
            playing = i;
            if (follow) see(i);
        }
    }
    rows = (1u << LIST_ROWS) - 1;

    if (vgm.title[0]) {
        strcpy(name, vgm.title);
    } else {
        strcpy(name, player.name);
        uint8_t n = strlen(name);
        if (n > 4) name[n - 4] = '\0';
        for (char *c = name; *c; ++c)
            if (*c == '_') *c = ' ';
    }
    name[100] = '\0';
    stage_title(name);
    title = info = true;
    ui_state();
}

void ui_state(void) {
    head = true;
    shown_second = 0xFFFF;
}

void ui_say(const char *what, bool wrong) {
    said = what;
    said_wrong = wrong;
    said_for = SAY_FRAMES;
    foot = true;
}

// ---- Drawing ----

static uint8_t number(char *to, uint16_t n) {
    char digits[5];
    uint8_t count = 0, size;
    do digits[count++] = '0' + n % 10;
    while (n /= 10);
    size = count;
    while (count) *to++ = digits[--count];
    *to = '\0';
    return size;
}

static void draw_head(void) {
    text_begin(PLAIN, PANEL);
    text_char(1, 0x0E, ACCENT); // Notes
    text_put(3, "MusicTime", 9, BRIGHT);
    text_put(14, "OPL2 music player", 17, DIM);
    bool loops = vgm_loop && (!vgm.open || vgm.has_loop);
    text_put(61, " LOOP ", 6, loops ? BACK : DIM);
    if (vgm_loop) text_back(61, 6, loops ? ACCENT : CURSOR);
    text_put(69, " SHUFFLE ", 9, player.shuffled ? BACK : DIM);
    if (player.shuffled) text_back(69, 9, ACCENT);
    text_show(ROW_TOP, 0, COLS);
}

static void draw_info(void) {
    text_begin(PLAIN, BACK);
    if (vgm.info[0]) text_put(1, vgm.info, COLS - 2, PLAIN);
    else if (!player.name[0]) text_put(1, "Choose a track, and press Enter", COLS - 2, PLAIN);
    text_show(ROW_INFO, 0, COLS);
}

static void clock_text(char *to, uint16_t seconds) {
    to += number(to, seconds / 60);
    *to++ = ':';
    seconds %= 60;
    *to++ = '0' + seconds / 10;
    *to++ = '0' + seconds % 10;
    *to = '\0';
}

static void draw_time(uint16_t second) {
    char s[10];
    text_begin(PLAIN, BACK);
    text_char(1, player.state == PLAYING ? GLYPH_PLAY : player.state == PAUSED ? GLYPH_PAUSE : GLYPH_STOP, ACCENT);
    clock_text(s, second);
    text_put(9 - strlen(s), s, 7, BRIGHT);
    if (vgm.total) {
        clock_text(s, vgm.total / 44100);
        text_put(71, s, 7, DIM);
    }
    text_show(ROW_TIME, 0, COLS);
}

static uint16_t bar_x(uint32_t position) {
    uint16_t of = vgm.total >> 12, at = position >> 12; // Up to 24 minutes in 16 bits, and then some
    if (!of) return 0;
    if (at > of) at = of;
    return (uint32_t)at * BAR_WIDTH / of;
}

static bool draw_progress(void) {
    if (since_time < 6 && shown_second != 0xFFFF) return false;
    since_time = 0;
    uint32_t position = vgm.open ? vgm_heard() : 0;
    uint16_t second = position / 44100;
    stage_bar(bar_x(position), vgm.has_loop ? bar_x(vgm.loop_start) : BAR_WIDTH);
    if (second == shown_second) return false;
    shown_second = second;
    draw_time(second);
    return true;
}

static void draw_place(void) {
    char s[14];
    const char *path = folder_path;
    uint16_t n = strlen(path);
    uint8_t size, thumb, at;

    text_begin(DIM, PANEL);
    size = number(s, folder_count ? cursor + 1 : 0);
    s[size++] = '/';
    size += number(s + size, folder_count);
    text_put(LIST_WIDTH - 2 - size, s, size, PLAIN);
    // The end of a long path says more than its start
    uint8_t room = LIST_WIDTH - 7 - size;
    text_char(1, GLYPH_FOLDER, ACCENT);
    if (n > room) {
        path += n - room + 1;
        text_char(3, GLYPH_ELLIPSIS, PLAIN);
        text_put(4, path, room - 1, PLAIN);
    } else {
        text_put(3, path, room, PLAIN);
    }
    text_show(ROW_LIST, 0, LIST_WIDTH);

    // The scroll bar
    if (folder_count <= LIST_ROWS) {
        thumb = 0;
        at = 0;
    } else {
        thumb = LIST_ROWS * LIST_ROWS / folder_count + 1;
        at = (uint32_t)top * (LIST_ROWS - thumb) / (folder_count - LIST_ROWS);
    }
    for (uint8_t i = 0; i < LIST_ROWS; ++i) {
        bool on = i >= at && i < at + thumb;
        text_cell(ROW_LIST + 1 + i, LIST_WIDTH - 1, !thumb ? ' ' : on ? GLYPH_THUMB : GLYPH_TRACK, on ? DIM : PANEL, BACK);
    }
}

static void draw_row(uint8_t r) {
    static char name[MAX_NAME + 1];
    uint16_t i = top + r;
    bool here = i == cursor && folder_count;
    text_begin(PLAIN, here ? CURSOR : BACK);
    if (i < folder_count) {
        entry_t type = folder_type(i);
        uint8_t color = here ? BRIGHT : PLAIN;
        strcpy(name, folder_name(i));
        if (type == ENTRY_UP) {
            text_char(2, GLYPH_UP, DIM);
            strcpy(name, "Folder above");
            if (!here) color = DIM;
        } else if (type == ENTRY_FOLDER) {
            text_char(2, GLYPH_FOLDER, ACCENT);
        } else {
            name[strlen(name) - 4] = '\0'; // They all end in .vgm
            if (same_folder() && is_playing(i)) {
                text_char(2, 0x0D, ACCENT); // A note
                color = ACCENT;
            }
        }
        for (char *c = name; *c; ++c)
            if (*c == '_') *c = ' ';
        text_put(4, name, LIST_WIDTH - 6, color);
    } else if (r == 1 && folder_count < 2) {
        text_put(4, "No .vgm files here", LIST_WIDTH - 6, DIM);
    }
    if (menu && r >= MENU_ROW && r < MENU_ROW + MENU_LINES + 2) {
        uint8_t n = r - MENU_ROW; // The first and the last are margins
        for (uint8_t x = MENU_X; x < MENU_X + MENU_WIDTH; ++x) text_char(x, ' ', PLAIN);
        text_back(MENU_X, MENU_WIDTH, n == menu ? ACCENT : PANEL);
        if (n && n <= MENU_LINES) {
            uint8_t color = n == menu ? BACK : PLAIN, does = menu_does[n - 1];
            text_put(MENU_X + 3, menu_text[n - 1], MENU_WIDTH - 4, color);
            if (does == ACTION_LOOP) text_put(MENU_X + 20, vgm_loop ? "ON" : "OFF", 3, color);
            if (does == ACTION_SHUFFLE) text_put(MENU_X + 20, player.shuffled ? "ON" : "OFF", 3, color);
        }
    }
    text_show(ROW_LIST + 1 + r, 0, LIST_WIDTH - 1);
}

// Rows of the panel: a heading, the voices, and the keys
static void draw_panel(uint8_t r) {
    static const char *const keys[4] = {
        "Space pause  \x1B \x1A track", "Enter open  F R seek", "Bksp up     L   loop", "S stop      H   shuffle",
    };
    static const char *const kit[3] = {"BD", "SD", "TT"};
    text_begin(DIM, r ? BACK : PANEL);
    if (!r) {
        text_put(PANEL_X, "VOICES", 6, PLAIN);
    } else if (r <= VOICES) {
        if (drums && r > 6) text_put(PANEL_X, kit[r - 7], 2, VOICE_1 - 1 + r);
        else text_char(PANEL_X + 1, '0' + r, VOICE_1 - 1 + r);
        meter[r - 1] = 0;
        note[r - 1] = 0;
    } else if (r > 10) {
        text_put(PANEL_X, keys[r - 11], COLS - PANEL_X, DIM);
    }
    text_show(ROW_LIST + r, LIST_WIDTH, COLS);
}

static void draw_foot(void) {
    text_begin(DIM, PANEL);
    if (said[0]) text_put(1, said, COLS - 2, said_wrong ? VOICE_1 : BRIGHT);
    else text_put(1, "Arrows, PgUp, PgDn, Home, End: move in the list            Esc: the menu", COLS - 2, DIM);
    text_show(ROW_FOOT, 0, COLS);
}

static void draw_meter(uint8_t v) {
    static const char names[] = "C C#D D#E F F#G G#A A#B ";
    uint8_t row = ROW_LIST + 1 + v, color = VOICE_1 + v;
    uint8_t now = voices[v].level * 7u / 4, old = meter[v]; // 112 pixels
    if (now != old) {
        uint8_t from = (now < old ? now : old) / 8, to = (now < old ? old : now) / 8;
        for (uint8_t x = from; x <= to && x < METER_CELLS; ++x) {
            uint8_t fill = now >= x * 8 + 8 ? 8 : now > x * 8 ? now - x * 8 : 0;
            text_cell(row, METER_X + x, GLYPH_METER + fill, color, BACK);
        }
        meter[v] = now;
    }
    // The note's name, while it sounds. Drums have none
    uint8_t n = now && !(drums && v > 6) ? voices[v].note : 0;
    if (n != note[v]) {
        note[v] = n;
        uint8_t name = n % 12 * 2;
        char octave = '0' + n / 12 - 1;
        if (n < 12) octave = ' ';
        bool sharp = names[name + 1] != ' ';
        text_cell(row, NOTE_X, n ? names[name] : ' ', PLAIN, BACK);
        text_cell(row, NOTE_X + 1, !n ? ' ' : sharp ? '#' : octave, PLAIN, BACK);
        text_cell(row, NOTE_X + 2, n && sharp ? octave : ' ', PLAIN, BACK);
    }
}

void ui_init(void) {
    xreg_vga_canvas(CANVAS_640X480);
    text_init();
    stage_init();
    stage_title("MusicTime");
    title = head = info = place = foot = true;
    rows = (1u << LIST_ROWS) - 1;
    panel = (1u << 15) - 1;
    shown_second = 0xFFFF;
}

void ui_frame(uint8_t frames) {
    opl_watch(frames);
    stage_frame(player.state != PAUSED);
    if (drums != opl_drums) {
        drums = opl_drums;
        panel |= 7u << 7;
    }
    since_time += frames;
    if (said[0] && !said_wrong) {
        if (said_for > frames) said_for -= frames;
        else ui_say("", false);
    }
}

bool ui_draw(void) {
    static uint8_t turn;
    if (head) {
        head = false;
        draw_head();
    } else if (rows) {
        // The cursor's row first
        uint8_t r = cursor - top;
        if (!(rows & 1u << r))
            for (r = 0; !(rows & 1u << r);) ++r;
        rows &= ~(1u << r);
        draw_row(r);
    } else if (place) {
        place = false;
        draw_place();
    } else if (panel) {
        uint8_t r = 0;
        while (!(panel & 1u << r)) ++r;
        panel &= ~(1u << r);
        draw_panel(r);
    } else if (info) {
        info = false;
        draw_info();
    } else if (foot) {
        foot = false;
        draw_foot();
    } else if (draw_progress()) {
    } else if (title) {
        title = stage_draw_title();
    } else {
        draw_meter(turn);
        if (++turn == VOICES) {
            turn = 0;
            return false;
        }
    }
    return true;
}
