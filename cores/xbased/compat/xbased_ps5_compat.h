/*
 * ChihiroStation: what xbased's Linux code paths take from Linux and the PS5 (FreeBSD) names otherwise, ahead of every
 * file of its core (tools/build-xbased.sh). What can't be said here is in cores/xbased/patches/.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef XBASED_PS5_COMPAT_H
#define XBASED_PS5_COMPAT_H

#if defined(__PROSPERO__) || defined(__FreeBSD__)
#include <pthread.h>
#include <pthread_np.h>
#include <stdbool.h>
#include <stddef.h>
#include <sys/mman.h>
#include <sys/thr.h>
#include <sys/types.h>
#include <sys/ucontext.h>
#include <time.h>

/* The SDK's headers say __GLIBC__ without glibc's version macro: FreeBSD's libc has what xbased adds for an older glibc
 * (arc4random, strlcpy) */
#if defined(__GLIBC__) && !defined(__GLIBC_PREREQ)
#define __GLIBC_PREREQ(major, minor) 1
#endif
#if !defined(__GLIBC__)
#define __GLIBC_PREREQ(major, minor) 1
#endif

/* No overcommit flag: memory is committed as it's touched */
#ifndef MAP_NORESERVE
#define MAP_NORESERVE 0
#endif
#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE MAP_EXCL /* (with MAP_FIXED, as vm.c asks for it) */
#endif

/* Linux's coarse clock: FreeBSD's fast one */
#ifndef CLOCK_MONOTONIC_COARSE
#define CLOCK_MONOTONIC_COARSE CLOCK_MONOTONIC_FAST
#endif

/* The calling thread's id */
int pthread_getthreadid_np(void);
static inline int xbased_ps5_gettid(void)
{
    return pthread_getthreadid_np(); /* (the PS5's libc has no thr_self) */
}
#define gettid xbased_ps5_gettid

/* A thread's name (Linux's call; FreeBSD's has no return value) */
#define pthread_setname_np(thread, name) (pthread_set_name_np((thread), (name)), 0)

/* The signal context's registers, as Linux's gregs[] (compat/linux/seh.c, hle/glue.c). The PS5's ucontext doesn't
 * match the SDK's header (cores/xbased/probe found rip and rax elsewhere), so the context is taken as an array of
 * 64-bit words and REG_* are places in it found at start by xbased_ps5_calibrate() (xbased_ps5_ucontext.c). */
typedef long greg_t;
enum
{
    XBASED_REG_R8,
    XBASED_REG_R9,
    XBASED_REG_R10,
    XBASED_REG_R11,
    XBASED_REG_R12,
    XBASED_REG_R13,
    XBASED_REG_R14,
    XBASED_REG_R15,
    XBASED_REG_RDI,
    XBASED_REG_RSI,
    XBASED_REG_RBP,
    XBASED_REG_RBX,
    XBASED_REG_RDX,
    XBASED_REG_RAX,
    XBASED_REG_RCX,
    XBASED_REG_RSP,
    XBASED_REG_RIP,
    XBASED_REG_EFL,
    XBASED_REG_ERR,
    XBASED_REG_COUNT
};
#ifdef __cplusplus
extern "C" {
#endif
extern int xbased_ps5_reg[XBASED_REG_COUNT]; /* word of the context for each */
extern int xbased_ps5_fx;                    /* byte of the context where its FXSAVE image is, -1: none found */
/* finds them (once; 0 when every register was found) */
int xbased_ps5_calibrate(void);
#ifdef __cplusplus
}
#endif
#define REG_R8 (xbased_ps5_reg[XBASED_REG_R8])
#define REG_R9 (xbased_ps5_reg[XBASED_REG_R9])
#define REG_R10 (xbased_ps5_reg[XBASED_REG_R10])
#define REG_R11 (xbased_ps5_reg[XBASED_REG_R11])
#define REG_R12 (xbased_ps5_reg[XBASED_REG_R12])
#define REG_R13 (xbased_ps5_reg[XBASED_REG_R13])
#define REG_R14 (xbased_ps5_reg[XBASED_REG_R14])
#define REG_R15 (xbased_ps5_reg[XBASED_REG_R15])
#define REG_RDI (xbased_ps5_reg[XBASED_REG_RDI])
#define REG_RSI (xbased_ps5_reg[XBASED_REG_RSI])
#define REG_RBP (xbased_ps5_reg[XBASED_REG_RBP])
#define REG_RBX (xbased_ps5_reg[XBASED_REG_RBX])
#define REG_RDX (xbased_ps5_reg[XBASED_REG_RDX])
#define REG_RAX (xbased_ps5_reg[XBASED_REG_RAX])
#define REG_RCX (xbased_ps5_reg[XBASED_REG_RCX])
#define REG_RSP (xbased_ps5_reg[XBASED_REG_RSP])
#define REG_RIP (xbased_ps5_reg[XBASED_REG_RIP])
#define REG_EFL (xbased_ps5_reg[XBASED_REG_EFL])
#define REG_ERR (xbased_ps5_reg[XBASED_REG_ERR])
#define XBASED_UC_GREGS(uc) ((greg_t *)(void *)(uc))
/* the FPU's FXSAVE image (Linux's fpregs pointer) */
#define XBASED_UC_FPREGS(uc) (xbased_ps5_fx >= 0 ? (void *)((char *)(void *)(uc) + xbased_ps5_fx) : (void *)0)

/* A file's path from an open descriptor of it (Linux reads /proc/self/fd): the files named to
 * xbased_ps5_name_file, matched by device and inode (xbased_ps5_files.c) */
#ifdef __cplusplus
extern "C" {
#endif
void xbased_ps5_name_file(const char *path);
int xbased_ps5_fd_path(int fd, char *out, size_t cap);
/* descriptors by number, for the NFS layer's own (xbased_ps5_files.c) */
void xbased_ps5_name_fd(int fd, const char *path);
int xbased_ps5_dup(int fd);
#define dup xbased_ps5_dup
/* readlink: the PS5's libc doesn't resolve it (a call to it crashed at address 0), and it has no /proc anyway:
 * /proc/self/fd/N from the names above, anything else not found */
#include <sys/types.h>
ssize_t xbased_ps5_readlink(const char *path, char *buf, size_t cap);
#define readlink xbased_ps5_readlink
/* xbased_ps5_mem.c: code memory (direct memory made executable), mprotect for any memory, %gs's base */
void *xbased_ps5_jit_alloc(size_t size);
bool xbased_ps5_code_readable(const void *p, size_t n); /* (the generated code: the rest is execute-only) */
int xbased_ps5_mprotect(void *addr, size_t size, int prot);
int xbased_ps5_set_gs(void *base);
void *xbased_ps5_reserve_guest(size_t len);
#ifdef __cplusplus
}
#endif

#endif
#endif
