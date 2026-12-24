/*
 * xbased on the PS5: what its libc lacks of what xbased calls (memmem, nftw).
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <dirent.h>
#include <ftw.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

void *memmem(const void *haystack, size_t hlen, const void *needle, size_t nlen)
{
    const unsigned char *h = haystack, *n = needle;
    if (!nlen)
        return (void *)h;
    if (hlen < nlen)
        return NULL;
    for (size_t i = 0; i + nlen <= hlen; i++)
        if (h[i] == n[0] && !memcmp(h + i, n, nlen))
            return (void *)(h + i);
    return NULL;
}

/* nftw: a walk of the tree at path, each entry to fn (FTW_DEPTH: a folder after what is in it; FTW_PHYS: links not
 * followed). The depth limit of open folders (nfds) isn't kept: one is open at a time per level. */
static int walk(char *path, size_t cap, int (*fn)(const char *, const struct stat *, int, struct FTW *), int flags,
                int level, int base)
{
    struct stat st;
    if (((flags & FTW_PHYS) ? lstat(path, &st) : stat(path, &st)) != 0)
    {
        struct FTW f = {base, level};
        return fn(path, &st, FTW_NS, &f);
    }
    struct FTW f = {base, level};
    if (!S_ISDIR(st.st_mode))
        return fn(path, &st, S_ISLNK(st.st_mode) ? FTW_SL : FTW_F, &f);
    int r;
    if (!(flags & FTW_DEPTH) && (r = fn(path, &st, FTW_D, &f)) != 0)
        return r;
    DIR *d = opendir(path);
    if (!d)
        return fn(path, &st, FTW_DNR, &f);
    const size_t len = strlen(path);
    struct dirent *e;
    r = 0;
    while (!r && (e = readdir(d)))
    {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
            continue;
        if (len + 1 + strlen(e->d_name) + 1 > cap)
            continue;
        path[len] = '/';
        strcpy(path + len + 1, e->d_name);
        r = walk(path, cap, fn, flags, level + 1, (int)len + 1);
        path[len] = '\0';
    }
    closedir(d);
    if (!r && (flags & FTW_DEPTH))
        r = fn(path, &st, FTW_DP, &f);
    return r;
}

int nftw(const char *path, int (*fn)(const char *, const struct stat *, int, struct FTW *), int nfds, int flags)
{
    (void)nfds;
    char buf[PATH_MAX];
    snprintf(buf, sizeof(buf), "%s", path);
    const char *slash = strrchr(buf, '/');
    return walk(buf, sizeof(buf), fn, flags, 0, slash ? (int)(slash - buf) + 1 : 0);
}
