#ifndef SLSTORAGE_LAYOUT_H
#define SLSTORAGE_LAYOUT_H
/* Storage layout: create current directories only. No legacy migration. */
#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>

#include "slstorage_paths.h"
/* Preserve identity on failure; never return a truncated path. */
static inline bool slstorage_copyPath(char *out, size_t cap, const char *path) {
    size_t n = strlen(path);
    if (n >= cap) return false;
    memcpy(out, path, n + 1);
    return true;
}
static inline bool slstorage_joinSuffix(char *out, size_t cap, const char *path, const char *suffix) {
    size_t n = strlen(path), tail = strlen(suffix);
    if (n >= cap || tail >= cap - n) return false;
    memcpy(out, path, n);
    memcpy(out + n, suffix, tail + 1);
    return true;
}
static bool slstorage_mkdir(const char *path) {
    if (mkdir(path, 0777) == 0) return true;
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}
static bool slstorage_prepare(void) {
    if (!slstorage_mkdir("sdmc:/3ds") || !slstorage_mkdir(SL_STORAGE_ROOT)) return false;
    static const char *const parents[] = {
        SL_STORAGE_ROOT "/data", SL_STORAGE_ROOT "/cache",
        SL_STORAGE_ROOT "/data/settings", SL_STORAGE_ROOT "/data/gallery",
        SL_STORAGE_ROOT "/cache/gallery", SL_STORAGE_ROOT "/cache/share",
        SL_STORAGE_ROOT "/cache/diagnostics"
    };
    for (unsigned i=0; i<sizeof(parents)/sizeof(parents[0]); ++i)
        if (!slstorage_mkdir(parents[i])) return false;
    static const char *const folders[] = {
        SL_STORAGE_ROOT "/data/edits", SL_STORAGE_ROOT "/data/social",
        SL_STORAGE_ROOT "/cache/thumbnails", SL_STORAGE_ROOT "/cache/video_frames",
        SL_STORAGE_ROOT "/exports"
    };
    for (unsigned i=0; i<sizeof(folders)/sizeof(folders[0]); ++i)
        if (!slstorage_mkdir(folders[i])) return false;
    return true;
}
/* Only the old external UI paths are redirected. Other ROMFS assets retain
 * their original paths, including the newer popup-buttons and icons. */
static FILE *slstorage_openUi(const char *path) {
    const char prefix[] = SL_STORAGE_ROOT "/ui/";
    if (strncmp(path, prefix, sizeof(prefix)-1) == 0) {
        char bundled[192];
        int n = snprintf(bundled, sizeof(bundled), "romfs:/ui/%s", path+sizeof(prefix)-1);
        if (n > 0 && (size_t)n < sizeof(bundled)) {
            FILE *f = fopen(bundled, "rb");
            if (f) return f;
        }
    }
    return fopen(path, "rb");
}
#endif
