/*
 * SwanStationPS5 - writes a crash report into SwanStationPS5.log on the PS5.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * The Shell only says "something went wrong". On a fatal signal this logs
 * the signal, the faulting address, the instruction pointer and a short
 * frame-pointer walk, each also as an offset from main(), so the CI build's
 * symbol map (SwanStationPS5-symbols.txt) turns them into function names.
 */
#if defined(__PROSPERO__)
#include <time.h>
#include "ps5_crash.h"

#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <ucontext.h>
#include <unistd.h>

extern int main(void);

static int log_fd = -1;
static const char *last_step = "start";

void ps5_crash_step(const char *step)
{
    last_step = step;
}

static void put(const char *s)
{
    if (log_fd >= 0)
        (void)write(log_fd, s, strlen(s));
}

static void report_address(const char *label, uintptr_t addr)
{
    char line[160];
    intptr_t offset = (intptr_t)addr - (intptr_t)(uintptr_t)&main;
    snprintf(line, sizeof(line), "  %s 0x%llx (main%+lld)\n", label, (unsigned long long)addr,
             (long long)offset);
    put(line);
}

/* Whether `bytes` at `addr` can be read, without touching them: the kernel copies them into a pipe, and an address
 * that cannot be read gives EFAULT instead of a second crash. (Not /dev/null: its writes never read the bytes.) */
static int probe_pipe[2] = {-1, -1};
static int readable(uintptr_t addr, size_t bytes)
{
    if (addr < 0x10000 || probe_pipe[1] < 0)
        return 0;
    for (size_t done = 0; done < bytes;)
    {
        size_t part = bytes - done < 4096 ? bytes - done : 4096;
        char sink[4096];
        if (write(probe_pipe[1], (const void *)(addr + done), part) != (ssize_t)part)
            return 0;
        (void)read(probe_pipe[0], sink, part);
        done += part;
    }
    return 1;
}

/* `count` bytes from `addr` as hex, or "unreadable" */
static void report_bytes(const char *label, uintptr_t addr, size_t count)
{
    char line[400];
    int n = snprintf(line, sizeof(line), "  %s at 0x%llx:", label, (unsigned long long)addr);
    if (!readable(addr, count))
    {
        snprintf(line + n, sizeof(line) - n, " unreadable\n");
        put(line);
        return;
    }
    const unsigned char *p = (const unsigned char *)addr;
    for (size_t i = 0; i < count && n < (int)sizeof(line) - 4; ++i)
        n += snprintf(line + n, sizeof(line) - n, " %02x", p[i]);
    snprintf(line + n, sizeof(line) - n, "\n");
    put(line);
}

/* The 64 KB around the faulting instruction, to
 * crash-code.bin beside the log, for a disassembler */
static char code_dump_path[256];
static void dump_code(uintptr_t addr)
{
    uintptr_t base = addr & ~(uintptr_t)0xffff;
    if (!code_dump_path[0] || !readable(base, 0x10000))
        return;
    int fd = open(code_dump_path, O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (fd < 0)
        return;
    (void)write(fd, (const void *)base, 0x10000);
    close(fd);
    char line[400];
    snprintf(line, sizeof(line), "  64 KB from 0x%llx written to %s\n", (unsigned long long)base, code_dump_path);
    put(line);
}

static void on_crash(int sig, siginfo_t *info, void *context)
{
    char line[400];
    /* the log's own thread writes queued lines: give it a moment to put the last ones down before the report */
    {
        struct timespec pause = {0, 150 * 1000 * 1000};
        nanosleep(&pause, NULL);
    }
    snprintf(line, sizeof(line), "CRASH: signal %d (code %d) at address %p during '%s'; main at %p\n", sig,
             info ? info->si_code : 0, info ? info->si_addr : NULL, last_step, (void *)(uintptr_t)&main);
    put(line);
    ucontext_t *uc = (ucontext_t *)context;
    if (uc)
    {
        /* The PS5 kernel's context puts the registers 48 bytes past where FreeBSD's headers have them (a larger
         * signal mask): its rip, cs, rflags, rsp and ss were found there in a crash's raw words */
        const mcontext_t *m = (const mcontext_t *)((const char *)&uc->uc_mcontext + 0x30);
        uintptr_t rip = (uintptr_t)m->mc_rip;
        uintptr_t rsp = (uintptr_t)m->mc_rsp;
        report_address("rip", rip);
        snprintf(line, sizeof(line),
                 "  rax %llx rbx %llx rcx %llx rdx %llx rsi %llx rdi %llx rbp %llx rsp %llx\n"
                 "  r8 %llx r9 %llx r10 %llx r11 %llx r12 %llx r13 %llx r14 %llx r15 %llx\n"
                 "  rflags %llx trapno %u err %llx addr %llx\n",
                 (unsigned long long)m->mc_rax, (unsigned long long)m->mc_rbx, (unsigned long long)m->mc_rcx,
                 (unsigned long long)m->mc_rdx, (unsigned long long)m->mc_rsi, (unsigned long long)m->mc_rdi,
                 (unsigned long long)m->mc_rbp, (unsigned long long)rsp, (unsigned long long)m->mc_r8,
                 (unsigned long long)m->mc_r9, (unsigned long long)m->mc_r10, (unsigned long long)m->mc_r11,
                 (unsigned long long)m->mc_r12, (unsigned long long)m->mc_r13, (unsigned long long)m->mc_r14,
                 (unsigned long long)m->mc_r15, (unsigned long long)m->mc_rflags, (unsigned)m->mc_trapno,
                 (unsigned long long)m->mc_err, (unsigned long long)m->mc_addr);
        put(line);
        uintptr_t fault = info ? (uintptr_t)info->si_addr : 0;
        report_bytes("code", rip >= 32 ? rip - 32 : rip, 64);
        if (fault && fault != rip)
            report_bytes("code", fault >= 32 ? fault - 32 : fault, 64);
        /* the code where it happened, for a disassembler: generated code (a JIT's) is not in the symbol map */
        uintptr_t lo = (uintptr_t)&main - 0x4000000, hi = (uintptr_t)&main + 0x4000000;
        dump_code((sig == SIGILL && fault) ? fault : rip);
        /* return addresses near the top of the stack (works without frame pointers) */
        int found = 0;
        for (int i = 0; i < 512 && found < 16; ++i)
        {
            uintptr_t at = rsp + (uintptr_t)i * 8;
            if (!readable(at, 8))
                break;
            uintptr_t v = *(const uintptr_t *)at;
            if (v > lo && v < hi)
            {
                report_address("stack", v);
                ++found;
            }
        }
    }
    put("END CRASH\n");
    if (log_fd >= 0)
        fsync(log_fd);
    signal(sig, SIG_DFL);
    raise(sig);
}

void ps5_crash_install(const char *log_path)
{
    log_fd = open(log_path, O_WRONLY | O_APPEND | O_CREAT, 0666);
    if (pipe(probe_pipe) != 0)
        probe_pipe[0] = probe_pipe[1] = -1;
    {
        const char *slash = strrchr(log_path, '/');
        size_t dir = slash ? (size_t)(slash - log_path) + 1 : 0;
        if (dir + sizeof("crash-code.bin") <= sizeof(code_dump_path))
        {
            memcpy(code_dump_path, log_path, dir);
            memcpy(code_dump_path + dir, "crash-code.bin", sizeof("crash-code.bin"));
        }
    }
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = on_crash;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    const int signals[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGSYS};
    for (size_t i = 0; i < sizeof(signals) / sizeof(signals[0]); ++i)
        sigaction(signals[i], &sa, NULL);
}
#endif
