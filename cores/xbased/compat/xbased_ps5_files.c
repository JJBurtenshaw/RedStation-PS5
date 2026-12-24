/*
 * ChihiroStation: a file's path from a descriptor of it, which xbased reads from /proc/self/fd on Linux (the disc's
 * folder, for the key beside it): the PS5 has no /proc, so the files the libretro core opens for xbased are named
 * here, and any descriptor of one (a dup, or the file opened again) is matched by its device and inode.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#undef dup
int dup(int fd); /* libc's, which the forced compat header renamed in unistd.h */

#define FILES 16
static struct
{
    dev_t dev;
    ino_t ino;
    char path[1024];
} files[FILES];
static int count, next;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

void xbased_ps5_name_file(const char *path)
{
    struct stat st;
    if (!path || stat(path, &st) != 0)
        return;
    pthread_mutex_lock(&lock);
    int i = 0;
    while (i < count && !(files[i].dev == st.st_dev && files[i].ino == st.st_ino))
        ++i;
    if (i == count)
    {
        if (count < FILES)
            i = count++;
        else
            i = next++ % FILES;
    }
    files[i].dev = st.st_dev;
    files[i].ino = st.st_ino;
    snprintf(files[i].path, sizeof(files[i].path), "%s", path);
    pthread_mutex_unlock(&lock);
}

/* Descriptors named by path. The app's NFS layer hands out its own descriptors, which fstat and dup of libc
 * don't know: those are matched here by number instead. */
#define FDS 32
static struct
{
    int fd;
    char path[1024];
} fds[FDS];

void xbased_ps5_name_fd(int fd, const char *path)
{
    if (fd < 0 || !path)
        return;
    pthread_mutex_lock(&lock);
    int free_slot = -1;
    for (int i = 0; i < FDS; ++i)
    {
        if (fds[i].path[0] && fds[i].fd == fd)
        {
            free_slot = i;
            break;
        }
        if (!fds[i].path[0] && free_slot < 0)
            free_slot = i;
    }
    if (free_slot >= 0)
    {
        fds[free_slot].fd = fd;
        snprintf(fds[free_slot].path, sizeof(fds[free_slot].path), "%s", path);
    }
    pthread_mutex_unlock(&lock);
}

static int fd_named(int fd, char *out, size_t cap)
{
    int found = 0;
    pthread_mutex_lock(&lock);
    for (int i = 0; i < FDS && !found; ++i)
        if (fds[i].path[0] && fds[i].fd == fd)
        {
            snprintf(out, cap, "%s", fds[i].path);
            found = 1;
        }
    pthread_mutex_unlock(&lock);
    return found;
}

/* dup, or for a descriptor libc can't duplicate (one of the NFS layer's), the same file opened again */
int xbased_ps5_dup(int fd)
{
    int d = dup(fd);
    if (d >= 0)
        return d;
    char path[1024];
    if (!fd_named(fd, path, sizeof(path)))
        return -1;
    d = open(path, O_RDONLY);
    if (d >= 0)
        xbased_ps5_name_fd(d, path);
    return d;
}

int xbased_ps5_fd_path(int fd, char *out, size_t cap)
{
    if (out && cap && fd_named(fd, out, cap))
        return 1;
    struct stat st;
    if (fstat(fd, &st) != 0 || !out || !cap)
        return 0;
    int found = 0;
    pthread_mutex_lock(&lock);
    for (int i = 0; i < count && !found; ++i)
        if (files[i].dev == st.st_dev && files[i].ino == st.st_ino)
        {
            snprintf(out, cap, "%s", files[i].path);
            found = 1;
        }
    pthread_mutex_unlock(&lock);
    return found;
}

#undef readlink
ssize_t xbased_ps5_readlink(const char *path, char *buf, size_t cap)
{
    static const char fd_dir[] = "/proc/self/fd/";
    if (path && buf && cap && !strncmp(path, fd_dir, sizeof(fd_dir) - 1))
    {
        char name[1024];
        if (xbased_ps5_fd_path(atoi(path + sizeof(fd_dir) - 1), name, sizeof(name)))
        {
            const size_t n = strlen(name) < cap ? strlen(name) : cap;
            memcpy(buf, name, n); /* (readlink's: no NUL) */
            return (ssize_t)n;
        }
    }
    errno = ENOENT;
    return -1;
}
