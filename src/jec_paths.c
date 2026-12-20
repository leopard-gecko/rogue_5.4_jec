/* File roles must not collide: score, save, and operation record. */
#include <curses.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <string.h>
#include <stdlib.h>
#include "rogue.h"

static char startup_save[MAXSTR], restored_save[MAXSTR];

#ifndef _WIN32
/* Resolve the parent even for a not-yet-created file. This handles
 * relative components and existing directory symlinks without creating it. */
static char *resolved_path(const char *path)
{
    char *full = realpath(path, NULL), *copy, *slash, *parent, *leaf;
    if (full) return full;
    copy = strdup(path);
    if (!copy) return NULL;
    slash = strrchr(copy, '/');
    if (slash) {
        *slash = 0;
        parent = realpath(*copy ? copy : "/", NULL);
        leaf = slash + 1;
    } else {
        parent = realpath(".", NULL);
        leaf = copy;
    }
    if (parent) {
        size_t n = strlen(parent) + strlen(leaf) + 2;
        full = malloc(n);
        if (full) snprintf(full, n, "%s%s%s", parent,
                            !strcmp(parent, "/") ? "" : "/", leaf);
    }
    free(parent);
    free(copy);
    return full;
}
#endif

int jec_same_path(const char *a, const char *b)
{
    if (!a || !b || !*a || !*b) return 0;
    if (!strcmp(a, b)) return 1;
#ifdef _WIN32
    return jec_win_same_path(a, b);
#else
    {
        struct stat sa, sb;
        char *pa, *pb;
        int same;
        if (!stat(a, &sa) && !stat(b, &sb) &&
            sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino)
            return 1;
        pa = resolved_path(a);
        pb = resolved_path(b);
        same = pa && pb && !strcmp(pa, pb);
        free(pa);
        free(pb);
        return same;
    }
#endif
}

int jec_score_path(const char *path)
{
#ifdef SCOREFILE
    if (jec_same_path(path, SCOREFILE)) return 1;
#endif
#ifndef _WIN32
    {
        struct stat sa, sb;
        if (Fd >= 0 && !stat(path, &sa) && !fstat(Fd, &sb) &&
            sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino)
            return 1;
    }
#endif
    return 0;
}

void jec_remember_startup_save(void)
{
    strcpy(startup_save, File_name);
}

void jec_remember_restored_save(const char *path)
{
    if (strlen(path) < sizeof restored_save)
        strcpy(restored_save, path);
}

int jec_reserved_record_path(const char *path)
{
    return jec_score_path(path) || jec_same_path(path, File_name) ||
        jec_same_path(path, startup_save) || jec_same_path(path, restored_save)
#ifdef JEC_SAVE
        || jec_same_path(path, JEC_SAVE)
#endif
        ;
}
