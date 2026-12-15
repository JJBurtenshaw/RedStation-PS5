#ifndef SwanStationPS5_DRIVES_H
#define SwanStationPS5_DRIVES_H

#define DRIVE_EXT_COUNT 2
#define DRIVE_USB_COUNT 8
#define DRIVE_COUNT (DRIVE_EXT_COUNT + DRIVE_USB_COUNT)

static const char *const drive_paths[DRIVE_COUNT] = {"/mnt/ext0", "/mnt/ext1", "/mnt/usb0", "/mnt/usb1", "/mnt/usb2",
                                                     "/mnt/usb3", "/mnt/usb4", "/mnt/usb5", "/mnt/usb6", "/mnt/usb7"};


#include "SwanStationPS5.h" /* SwanStationPS5_TITLE */

#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#if defined(_WIN32)
/* PC build: no /mnt drives (the library lives in SwanStationPS5_ROOT) */
#elif defined(__linux__)
#include <sys/vfs.h>
#else
#include <sys/mount.h>
extern int drives_fstatfs(int, struct statfs *) __asm__("_fstatfs");
/* libkernel's own open and close: a kernel file descriptor for _fstatfs, whatever the app's open is */
extern int drives_kopen(const char *, int, int) __asm__("sceKernelOpen");
extern int drives_kclose(int) __asm__("sceKernelClose");
#endif

/* A drive's free space and size, MB: its file system's numbers through an open folder (fstatfs). false when that
 * fails (the drive is left out); drive_space_step and _errno say why. */
static int drive_space_errno;   /* the last failure's errno, for the log */
static const char *drive_space_step = "";
static inline bool drive_space(const char *path, long long *free_mb, long long *total_mb)
{
#if defined(_WIN32)
    (void)path, (void)free_mb, (void)total_mb;
    return false;
#else
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISDIR(st.st_mode))
    {
        drive_space_errno = errno, drive_space_step = "stat";
        return false;
    }
    int fd = open(path, O_RDONLY | O_DIRECTORY);
    if (fd < 0)
        fd = open(path, O_RDONLY); /* (inside another app its open may not know O_DIRECTORY) */
    if (fd >= 0)
    {
        struct statfs fs;
        memset(&fs, 0, sizeof(fs));
#ifdef __linux__
        const int measured = fstatfs(fd, &fs);
#else
        const int measured = drives_fstatfs(fd, &fs);
#endif
        const int e = errno;
        close(fd);
        if (measured == 0 && fs.f_bsize > 0 && fs.f_blocks > 0)
        {
            *free_mb = (long long)((unsigned long long)fs.f_bavail * fs.f_bsize >> 20);
            *total_mb = (long long)((unsigned long long)fs.f_blocks * fs.f_bsize >> 20);
            return true;
        }
        drive_space_errno = measured == 0 ? 0 : e, drive_space_step = measured == 0 ? "fstatfs (no size)" : "fstatfs";
    }
    else
        drive_space_errno = errno, drive_space_step = "open";
#if !defined(__linux__)
    /* again through libkernel's own open (Supermodel's shelf: its open may not give the kernel's descriptor) */
    {
        const int kfd = drives_kopen(path, O_RDONLY, 0);
        if (kfd >= 0)
        {
            struct statfs fs;
            memset(&fs, 0, sizeof(fs));
            const int measured = drives_fstatfs(kfd, &fs);
            const int e = errno;
            drives_kclose(kfd);
            if (measured == 0 && fs.f_bsize > 0 && fs.f_blocks > 0)
            {
                *free_mb = (long long)((unsigned long long)fs.f_bavail * fs.f_bsize >> 20);
                *total_mb = (long long)((unsigned long long)fs.f_blocks * fs.f_bsize >> 20);
                return true;
            }
            drive_space_errno = measured == 0 ? 0 : e;
            drive_space_step = measured == 0 ? "sceKernelOpen, fstatfs (no size)" : "sceKernelOpen, fstatfs";
        }
        else
            drive_space_errno = kfd, drive_space_step = "sceKernelOpen";
    }
#endif
    /* No fallback by path: statfs (libkernel_sys's) crashed Supermodel's shelf as it opened, and the libc's statvfs
     * answers a made-up 16 GB free of 64 GB for every path. */
    return false;
#endif
}

/* the drive's free space, MB (-1 when it isn't there) */
static inline long long drive_free_mb(const char *path)
{
    long long free_mb = -1, total_mb = -1;
    return drive_space(path, &free_mb, &total_mb) ? free_mb : -1;
}

/* the drive's size, MB (-1 when it isn't there) */
static inline long long drive_total_mb(const char *path)
{
    long long free_mb = -1, total_mb = -1;
    return drive_space(path, &free_mb, &total_mb) ? total_mb : -1;
}

static inline bool drive_usable(int d)
{
    return drive_free_mb(drive_paths[d]) >= 256;
}

static inline int drives_list(char *buf, size_t size, int only)
{
    int found = 0;
    size_t len = 0;
    if (size)
        buf[0] = '\0';
    for (int d = 0; d < DRIVE_COUNT; ++d)
    {
        if (!drive_usable(d))
            continue;
        long long free_mb = drive_free_mb(drive_paths[d]);
        if (only >= 0 && found++ != only)
            continue;
        const char *name = drive_paths[d] + 5;
        int n = snprintf(buf + len, size - len, "%s%s %lld.%lld GB", only < 0 && len ? ", " : "", name, free_mb >> 10,
                         (free_mb & 1023) * 10 >> 10);
        if (n < 0 || (size_t)n >= size - len)
            break;
        len += (size_t)n;
        if (only >= 0)
            break;
        ++found;
    }
    return found;
}

static inline bool drives_ext_games(char *out, size_t size)
{
    for (int d = 0; d < DRIVE_EXT_COUNT; ++d)
        if (drive_free_mb(drive_paths[d]) >= 1024)
        {
            char base[64];
            snprintf(base, sizeof(base), "%s/" SwanStationPS5_TITLE, drive_paths[d]); /* the folder the shelf scans (main.c) */
            snprintf(out, size, "%s/games", base);
            mkdir(base, 0777);
            mkdir(out, 0777);
            return true;
        }
    return false;
}

#endif
