#include "folder.h"

#include <rp6502.h>
#include <stddef.h>
#include <string.h>

#include "player.h"

#define ATTR_HIDDEN 0x02
#define ATTR_FOLDER 0x10

// Names one after the other, each after its type
#define POOL 15000
static char pool[POOL];
static uint16_t pool_end;
static uint16_t list[MAX_ENTRIES];

char folder_path[MAX_PATH];
uint16_t folder_count;
bool folder_full;

static f_stat_t item;

static uint8_t lower(char c) {
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}

static int8_t compare(const char *a, const char *b) {
    for (;; ++a, ++b) {
        uint8_t x = lower(*a), y = lower(*b);
        if (x != y) return x < y ? -1 : 1;
        if (!x) return 0;
    }
}

bool is_track(const char *name) {
    uint16_t n = strlen(name);
    return n > 4 && compare(name + n - 4, ".vgm") == 0;
}

bool path_join(char *to, const char *folder, const char *name) {
    uint16_t n = strlen(folder);
    if (n + strlen(name) + 2 > MAX_PATH) return false;
    memcpy(to, folder, n);
    if (n && to[n - 1] != '/') to[n++] = '/';
    strcpy(to + n, name);
    return true;
}

// The next entry that matters. Not what macOS leaves about: "._" and other names with a dot.
static bool read_item(int dir) {
    while (f_readdir(&item, dir) >= 0 && item.fname[0]) {
        player_poll();
        if (item.fname[0] == '.' || item.fattrib & ATTR_HIDDEN) continue;
        if (item.fattrib & ATTR_FOLDER || is_track(item.fname)) return true;
    }
    return false;
}

static bool add(entry_t type, const char *name) {
    uint16_t size = strlen(name) + 2;
    if (folder_count == MAX_ENTRIES || pool_end + size > POOL) return false;
    char *entry = pool + pool_end;
    entry[0] = type;
    strcpy(entry + 1, name);

    // Where it goes, by halves
    uint16_t low = 0, high = folder_count;
    while (low < high) {
        uint16_t middle = (low + high) / 2;
        const char *other = pool + list[middle];
        if (other[0] != entry[0] ? other[0] > entry[0] : compare(other + 1, name) > 0) high = middle;
        else low = middle + 1;
    }
    memmove(list + low + 1, list + low, (folder_count - low) * sizeof(list[0]));
    list[low] = pool_end;
    pool_end += size;
    ++folder_count;
    return true;
}

// "/", "MSC0:/" and "MSC0:" have nothing above them
static bool is_top(const char *path) {
    uint16_t n = strlen(path);
    const char *slash = strrchr(path, '/');
    return n < 2 || path[n - 1] == ':' || path[n - 1] == '/' || !slash;
}

bool folder_read(const char *path) {
    int dir = f_opendir(path);
    if (dir < 0) return false; // The list stays
    if (path != folder_path) strcpy(folder_path, path);
    folder_count = 0;
    pool_end = 0;
    if (!is_top(folder_path)) add(ENTRY_UP, "..");
    folder_full = false;
    while (!folder_full && read_item(dir))
        folder_full = !add(item.fattrib & ATTR_FOLDER ? ENTRY_FOLDER : ENTRY_TRACK, item.fname);
    f_closedir(dir);
    return true;
}

entry_t folder_type(uint16_t i) {
    return pool[list[i]];
}

const char *folder_name(uint16_t i) {
    return pool + list[i] + 1;
}

int16_t folder_find(const char *name) {
    for (uint16_t i = 0; i < folder_count; ++i)
        if (folder_type(i) != ENTRY_UP && compare(folder_name(i), name) == 0) return i;
    return -1;
}

bool folder_enter(uint16_t i) {
    static char path[MAX_PATH];
    return path_join(path, folder_path, folder_name(i)) && folder_read(path);
}

bool folder_up(char *left) {
    static char path[MAX_PATH];
    if (is_top(folder_path)) return false;
    strcpy(path, folder_path);
    char *slash = strrchr(path, '/');
    strcpy(left, slash + 1);
    if (slash == path || slash[-1] == ':') ++slash; // A drive's top folder keeps its slash
    *slash = '\0';
    return folder_read(path);
}

// ---- The order of playing ----

static uint16_t seed = 1;

void folder_shuffle(uint16_t new_seed) {
    seed = new_seed;
}

static uint16_t place(const char *name) {
    uint16_t h = seed;
    while (*name) {
        h ^= (uint8_t)*name++;
        h *= 0x6255;
        h ^= h >> 7;
    }
    return h;
}

// The tracks of a folder, one by one: from the list if it's the one on the screen, or else from the disk
static int source;
static uint16_t source_at;

static bool tracks_open(const char *path) {
    source = -1;
    source_at = 0;
    if (!folder_full && strcmp(path, folder_path) == 0) return true;
    source = f_opendir(path);
    return source >= 0;
}

static const char *next_track(void) {
    if (source < 0) {
        while (source_at < folder_count) {
            uint16_t i = source_at++;
            if (folder_type(i) == ENTRY_TRACK) return folder_name(i);
        }
        return NULL;
    }
    while (read_item(source))
        if (!(item.fattrib & ATTR_FOLDER)) return item.fname;
    f_closedir(source);
    return NULL;
}

bool folder_neighbour(const char *path, const char *name, bool forward, bool shuffled, char *to) {
    static char first[MAX_NAME + 1];
    uint16_t from = shuffled ? place(name) : 0, best = 0, best_first = 0;
    bool found = false, any = false;
    int8_t sign = forward ? 1 : -1;
    const char *track;
    if (!tracks_open(path)) return false;
    while ((track = next_track())) {
        player_poll();
        uint16_t h = shuffled ? place(track) : 0;
        int8_t c = h != from ? (h > from ? 1 : -1) : compare(track, name);
        if (c == sign) {
            c = !found ? -sign : h != best ? (h > best ? 1 : -1) : compare(track, to);
            if (c == -sign) {
                strcpy(to, track);
                best = h;
                found = true;
            }
        } else if (c && shuffled && !found) {
            c = !any ? -sign : h != best_first ? (h > best_first ? 1 : -1) : compare(track, first);
            if (c == -sign) {
                strcpy(first, track);
                best_first = h;
                any = true;
            }
        }
    }
    if (!found && any) {
        strcpy(to, first);
        found = true;
    }
    return found;
}
