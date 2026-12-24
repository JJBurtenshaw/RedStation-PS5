/*
 * xbased-probe: what xbased's guest memory needs of the PS5, checked on the console before its core is ported
 * (docs/CHIHIRO.md, step 1). A payload for the ELF loader (port 9021): its report comes back over the connection and
 * is kept in /data/ChihiroStation/xbased-probe.log.
 *
 * xbased (native/core/vm.c) reserves 4 GiB for the guest, maps the console's RAM (one shared memory object) at every
 * address the guest's page tables put it, protects pages to catch device registers and the GPU's writes, and runs its
 * translated code from executable memory. Each test below is one of those, on the PS5's 16 KiB pages:
 *
 *   1. the page size
 *   2. a 4 GiB reservation, no access
 *   3. a shared memory object (shm_open(SHM_ANON)) mapped twice inside it: written at one address, read at the other;
 *      a 4 KiB mapping (an Xbox page); mapped again and again at one address
 *   4. the same with direct memory (sceKernelMapDirectMemory twice)
 *   5. a fault on a protected page: its signal, its address, where the registers are in the signal context (by
 *      calibration, as LindberghStation found the SDK's header doesn't match), resuming after it with the page opened,
 *      and resuming past the instruction (as an emulated device register access would)
 *   6. protection of 4 KiB inside a 16 KiB page
 *   7. what a fault costs (protect, touch, handler opens it), the way dirty tracking takes them
 *   8. executable memory: code written and run, outside and inside the reservation
 *  10. what the port does instead (the app's code is at 0x400000, inside the low 4 GiB): 4 GiB of address space
 *      reserved anywhere (sceKernelReserveVirtualRange), RAM mapped into it, and the guest's 32-bit addresses reached
 *      through the GS segment's base (the translator's gs: and addr32 prefixes), which a signal leaves as it was
 *   9. what xbased itself asks: the guest's 4 GiB at host address 0 (from 0x10000, its translated code runs guest code
 *      at the guest's own addresses), RAM at 0x80000000 there, code run there; or, failing that, what is in the way
 *
 * ChihiroStation also runs it once inside the app (xbased_probe_run, XBASED_PROBE_IN_APP), where memory comes from a
 * big app's budget rather than a payload's.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <errno.h>
#include <fcntl.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

#if defined(__PROSPERO__)
#include <ps5platform/kernel.h>
#define LOG_DIR "/data/ChihiroStation"
#else /* a PC, to try it: SHM_ANON is FreeBSD's */
#define LOG_DIR "/tmp"
#endif
#if !defined(MAP_EXCL) /* Linux: its fixed-and-don't-replace */
#define MAP_EXCL (MAP_FIXED_NOREPLACE & ~MAP_FIXED)
#endif
#define LOG_PATH LOG_DIR "/xbased-probe.log"
#define GIB4 (1ull << 32)
#define RAM_SIZE (128u << 20) /* the Chihiro's */
#define WINDOW 0x80000000u    /* the Xbox's contiguous window: RAM's physical addresses + 0x80000000 */

static FILE *log_file;
static int quiet; /* in the app: the report to the log only */
static int passed, failed;

static void say(const char *fmt, ...)
{
    char line[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (!quiet)
    {
        fputs(line, stdout);
        fflush(stdout);
    }
    if (log_file)
    {
        fputs(line, log_file);
        fflush(log_file);
    }
}

static void result(int ok, const char *what)
{
    say("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    ok ? ++passed : ++failed;
}

static uint64_t now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

/* ------------------------------------------------------------------ faults */

enum
{
    MODE_UNEXPECTED, /* a fault no test asked for: back to the test's recovery point */
    MODE_OPEN,       /* open the page (read-write) and return: the access runs again */
    MODE_SKIP,       /* leave the page shut and go past the instruction: an emulated access */
    MODE_CALIBRATE,  /* find the registers in the context, then as MODE_SKIP */
};

static volatile int fault_mode;
static volatile int fault_count, fault_sig;
static volatile uintptr_t fault_addr;
static uint8_t *volatile open_page; /* MODE_OPEN: the 16 KiB page to open */
static sigjmp_buf recover;
static long page_size;

/* the context's words: rip, rax (by calibration) */
static int off_rip = -1, off_rax = -1;
extern char probe_insn[], probe_insn_end[];
#define CAL_RAX 0x5A5A0000A5A5ull

static void on_fault(int sig, siginfo_t *info, void *ctx)
{
    fault_sig = sig;
    fault_addr = (uintptr_t)info->si_addr;
    ++fault_count;
    uint64_t *w = ctx;
    switch (fault_mode)
    {
    case MODE_OPEN:
        mprotect(open_page, (size_t)page_size, PROT_READ | PROT_WRITE);
        return;
    case MODE_CALIBRATE:
        for (int i = 0; i < 256; ++i)
        {
            if (off_rip < 0 && w[i] == (uint64_t)(uintptr_t)probe_insn)
                off_rip = i;
            if (off_rax < 0 && w[i] == CAL_RAX)
                off_rax = i;
        }
        /* fall through */
    case MODE_SKIP:
        if (off_rip >= 0 && w[off_rip] == (uint64_t)(uintptr_t)probe_insn)
        {
            w[off_rip] = (uint64_t)(uintptr_t)probe_insn_end;
            return;
        }
        /* fall through: can't go past it */
    default:
        siglongjmp(recover, 1);
    }
}

/* one write of rax's value to *p, at probe_insn (a 3-byte mov, to probe_insn_end) */
__attribute__((noinline)) static void touch(volatile uint64_t *p, uint64_t value)
{
    __asm__ volatile(".globl probe_insn\n.globl probe_insn_end\n"
                     "probe_insn: movq %%rax, (%%rdx)\n"
                     "probe_insn_end:\n"
                     :
                     : "a"(value), "d"(p)
                     : "memory");
}

/* --------------------------------------------------------------- the tests */

static uint8_t *reservation;

static void test_page_size(void)
{
    say("\n1. Page size\n");
    page_size = sysconf(_SC_PAGESIZE);
    say("  sysconf(_SC_PAGESIZE) = %ld, getpagesize() = %d\n", page_size, getpagesize());
    result(page_size == 4096 || page_size == 16384, "the page size is 4 or 16 KiB");
    if (page_size <= 0)
        page_size = 16384;
}

static void test_reserve(void)
{
    say("\n2. A 4 GiB reservation\n");
    void *p = mmap(NULL, GIB4, PROT_NONE, MAP_ANON | MAP_PRIVATE, -1, 0);
    if (p == MAP_FAILED)
    {
        say("  mmap(4 GiB, PROT_NONE): %s\n", strerror(errno));
        result(0, "4 GiB reserved");
        return;
    }
    reservation = p;
    say("  at %p\n", p);
    result(1, "4 GiB reserved");
    /* a block of it read-write and back, as the guest's allocations do */
    uint8_t *b = reservation + 0x10000;
    int ok = mmap(b, 1u << 20, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0) == b;
    if (ok && !sigsetjmp(recover, 1))
    {
        fault_mode = MODE_UNEXPECTED;
        b[0] = 1, b[(1u << 20) - 1] = 2;
        ok = b[0] == 1 && b[(1u << 20) - 1] == 2;
    }
    else
        ok = 0;
    result(ok, "1 MiB of it mapped read-write at a fixed address, written and read");
    mmap(b, 1u << 20, PROT_NONE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0);
}

/* two views of one object: written through a, read through b, and the other way */
static int same_bytes(volatile uint8_t *a, volatile uint8_t *b, uint8_t seed)
{
    if (sigsetjmp(recover, 1))
    {
        say("  a fault reading or writing the views (signal %d at %#lx)\n", fault_sig, (unsigned long)fault_addr);
        return 0;
    }
    fault_mode = MODE_UNEXPECTED;
    a[0] = seed, a[100] = (uint8_t)(seed + 1);
    if (b[0] != seed || b[100] != (uint8_t)(seed + 1))
        return 0;
    b[200] = (uint8_t)(seed + 2);
    return a[200] == (uint8_t)(seed + 2);
}

static int shm_fd = -1;

static void test_shm(void)
{
    say("\n3. Shared memory mapped twice (as xbased's guest RAM)\n");
    if (!reservation)
    {
        result(0, "no reservation to map into");
        return;
    }
#if defined(SHM_ANON)
    shm_fd = shm_open(SHM_ANON, O_RDWR | O_CREAT, 0600);
#else
    shm_fd = memfd_create("xbased-probe", 0);
#endif
    if (shm_fd < 0)
    {
        say("  shm_open(SHM_ANON): %s\n", strerror(errno));
        result(0, "a shared memory object");
        return;
    }
    if (ftruncate(shm_fd, RAM_SIZE) != 0)
    {
        say("  ftruncate(128 MiB): %s\n", strerror(errno));
        result(0, "128 MiB of shared memory");
        return;
    }
    result(1, "a 128 MiB shared memory object");
    uint8_t *window = reservation + WINDOW;
    void *m = mmap(window, RAM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, shm_fd, 0);
    say("  the window: mmap at %p -> %p%s%s\n", (void *)window, m, m == MAP_FAILED ? ": " : "",
        m == MAP_FAILED ? strerror(errno) : "");
    result(m == window, "all of it mapped at reservation + 0x80000000 (MAP_SHARED | MAP_FIXED)");
    if (m != window)
        return;

    /* a 16 KiB page of it again at a low guest address */
    uint8_t *low = reservation + 0x10000;
    m = mmap(low, 16384, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, shm_fd, 0x8000);
    if (m != low)
        say("  16 KiB at %p: %s\n", (void *)low, strerror(errno));
    result(m == low && same_bytes(low, window + 0x8000, 0x11), "a 16 KiB page mapped again elsewhere shows the same bytes");

    /* an Xbox page: 4 KiB, at an address and offset 4 KiB-aligned only */
    uint8_t *x = reservation + 0x21000;
    errno = 0;
    m = mmap(x, 4096, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, shm_fd, 0x5000);
    say("  4 KiB at guest 0x21000, offset 0x5000: %s%s\n", m == MAP_FAILED ? "refused: " : "mapped",
        m == MAP_FAILED ? strerror(errno) : "");
    if (m == x)
    {
        int ok = same_bytes(x, window + 0x5000, 0x22);
        result(ok, "a 4 KiB mapping shows the right bytes");
        /* what happened to the rest of its 16 KiB page? */
        if (!sigsetjmp(recover, 1))
        {
            fault_mode = MODE_UNEXPECTED;
            volatile uint8_t v = x[-0x1000];
            (void)v;
            say("  the 4 KiB before it (guest 0x20000) reads without a fault\n");
        }
        else
            say("  the 4 KiB before it (guest 0x20000) faults (signal %d)\n", fault_sig);
    }
    else
        say("  (xbased's 4 KiB mappings need another way: docs/CHIHIRO.md)\n");

    /* the same address mapped again and again (LindberghStation saw holes after MAP_FIXED over used memory) */
    int churn_ok = 1;
    for (int i = 0; i < 1000 && churn_ok; ++i)
    {
        const off_t off = (off_t)((i % 64) * 16384);
        if (mmap(low, 16384, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, shm_fd, off) != low)
        {
            say("  remap %d: %s\n", i, strerror(errno));
            churn_ok = 0;
            break;
        }
        churn_ok = same_bytes(low, window + off, (uint8_t)i);
        if (!churn_ok)
            say("  remap %d (offset %#lx): the bytes differ\n", i, (unsigned long)off);
    }
    result(churn_ok, "one address mapped 1000 times over, to 64 places, each showing the right bytes");
    mmap(low, 16384, PROT_NONE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0);
}

static void test_direct(void)
{
#if !defined(__PROSPERO__)
    say("\n4. Direct memory: the PS5's alone\n");
    return;
#else
    say("\n4. Direct memory mapped twice\n");
    const size_t size = 16u << 20;
    int64_t phys = 0;
    int rc = sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), size, 0x200000, 0, &phys);
    if (rc < 0)
    {
        say("  sceKernelAllocateDirectMemory(16 MiB): %#x\n", (unsigned)rc);
        result(0, "16 MiB of direct memory");
        return;
    }
    void *a = NULL, *b = NULL;
    rc = sceKernelMapDirectMemory(&a, size, 0x3, 0, phys, 0x200000);
    int rc2 = sceKernelMapDirectMemory(&b, 16384, 0x3, 0, phys + 0x4000, 16384);
    say("  maps: %#x at %p, %#x at %p\n", (unsigned)rc, a, (unsigned)rc2, b);
    result(rc >= 0 && rc2 >= 0 && same_bytes(b, (uint8_t *)a + 0x4000, 0x33),
           "a 16 KiB page of direct memory mapped again shows the same bytes");
    if (reservation)
    {
        void *at = reservation + 0x40000;
        rc = sceKernelMapDirectMemory(&at, 16384, 0x3, 0x10 /* fixed */, phys + 0x8000, 16384);
        say("  fixed inside the reservation: %#x at %p\n", (unsigned)rc, at);
        result(rc >= 0 && at == reservation + 0x40000 && same_bytes(at, (uint8_t *)a + 0x8000, 0x44),
               "direct memory mapped at a fixed address inside the reservation");
        void *x = reservation + 0x51000;
        rc = sceKernelMapDirectMemory(&x, 4096, 0x3, 0x10, phys + 0x5000, 4096);
        say("  4 KiB of it at guest 0x51000: %#x\n", (unsigned)rc);
    }
#endif
}

static void test_faults(void)
{
    say("\n5. Faults on protected pages\n");
    uint8_t *page = mmap(NULL, (size_t)page_size * 4, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
    if (page == MAP_FAILED)
    {
        result(0, "a page to protect");
        return;
    }
    /* calibrate: a write to a shut page, rax known; the handler goes past it */
    mprotect(page, (size_t)page_size, PROT_NONE);
    fault_count = 0;
    if (!sigsetjmp(recover, 1))
    {
        fault_mode = MODE_CALIBRATE;
        touch((volatile uint64_t *)(page + 8), CAL_RAX);
    }
    say("  signal %d at %#lx (the page at %p), rip at word %d, rax at word %d of the context\n", fault_sig,
        (unsigned long)fault_addr, (void *)page, off_rip, off_rax);
#if defined(__FreeBSD__)
    say("  the SDK's ucontext_t says: rip at word %d, rax at word %d\n",
        (int)(offsetof(ucontext_t, uc_mcontext.mc_rip) / 8), (int)(offsetof(ucontext_t, uc_mcontext.mc_rax) / 8));
#endif
    result(fault_count == 1 && fault_addr == (uintptr_t)(page + 8), "the fault's address is the one written");
    result(off_rip >= 0 && off_rax >= 0, "the registers found in the signal context");
    result(fault_count == 1 && off_rip >= 0, "resumed past the instruction, the page still shut (an emulated access)");

    /* open and run it again: dirty tracking's way */
    fault_count = 0;
    open_page = page;
    if (!sigsetjmp(recover, 1))
    {
        fault_mode = MODE_OPEN;
        touch((volatile uint64_t *)(page + 16), 0x1234);
    }
    result(fault_count == 1 && ((volatile uint64_t *)page)[2] == 0x1234,
           "resumed with the page opened: the write went in");

    /* a read-only page written */
    mprotect(page, (size_t)page_size, PROT_READ);
    fault_count = 0;
    if (!sigsetjmp(recover, 1))
    {
        fault_mode = MODE_OPEN;
        touch((volatile uint64_t *)(page + 24), 0x5678);
    }
    result(fault_count == 1 && ((volatile uint64_t *)page)[3] == 0x5678, "a read-only page written: one fault, then the write");

    say("\n6. 4 KiB protection inside a page\n");
    mprotect(page, (size_t)page_size * 4, PROT_READ | PROT_WRITE);
    errno = 0;
    int rc = mprotect(page + 4096, 4096, PROT_NONE);
    say("  mprotect(4 KiB at +4 KiB, none): %d%s%s\n", rc, rc ? " " : "", rc ? strerror(errno) : "");
    const size_t offs[] = {0, 4096, 8192, 16384};
    for (int i = 0; i < 4; ++i)
    {
        fault_count = 0;
        if (!sigsetjmp(recover, 1))
        {
            fault_mode = MODE_UNEXPECTED;
            ((volatile uint8_t *)page)[offs[i]] = 1;
        }
        say("  a write at +%zu KiB: %s\n", offs[i] / 1024, fault_count ? "faults" : "goes in");
    }
    mprotect(page, (size_t)page_size * 4, PROT_READ | PROT_WRITE);

    say("\n7. What a fault costs\n");
    const int n = 20000;
    open_page = page;
    fault_count = 0;
    const uint64_t t0 = now_ns();
    for (int i = 0; i < n; ++i)
    {
        mprotect(page, (size_t)page_size, PROT_READ);
        if (!sigsetjmp(recover, 1))
        {
            fault_mode = MODE_OPEN;
            ((volatile uint8_t *)page)[i & 0xff] = (uint8_t)i;
        }
    }
    const uint64_t t1 = now_ns();
    say("  %d faults (mprotect, write, handler's mprotect): %.2f us each\n", fault_count,
        (double)(t1 - t0) / 1000.0 / (fault_count ? fault_count : 1));
    result(fault_count == n, "every write faulted once");
    munmap(page, (size_t)page_size * 4);
}

static int run_code(uint8_t *code)
{
    /* mov eax, 42; ret */
    static const uint8_t prog[] = {0xb8, 42, 0, 0, 0, 0xc3};
    if (sigsetjmp(recover, 1))
    {
        say("  a fault running it (signal %d at %#lx)\n", fault_sig, (unsigned long)fault_addr);
        return 0;
    }
    fault_mode = MODE_UNEXPECTED;
    memcpy(code, prog, sizeof(prog));
    __builtin___clear_cache((char *)code, (char *)code + sizeof(prog));
    return ((int (*)(void))(void *)code)() == 42;
}

static void test_exec(void)
{
    say("\n8. Executable memory (the JIT's)\n");
    uint8_t *code = mmap(NULL, 1u << 20, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_ANON | MAP_PRIVATE, -1, 0);
    if (code == MAP_FAILED)
        say("  mmap(read-write-execute): %s\n", strerror(errno));
    result(code != MAP_FAILED && run_code(code), "read-write-execute memory: code written and run");
#if defined(__PROSPERO__)
    {
        /* as LindberghStation's guest: direct memory, mapped read-write, then made executable */
        int64_t phys = 0;
        void *at = NULL;
        int rc = sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), 1u << 20, 0x200000, 0, &phys);
        int rc2 = rc < 0 ? rc : sceKernelMapDirectMemory(&at, 1u << 20, 0x3, 0, phys, 0x200000);
        int rc3 = rc2 < 0 ? rc2 : sceKernelMprotect(at, 1u << 20, 0x7);
        say("  direct memory: %#x, mapped %#x at %p, made executable %#x\n", (unsigned)rc, (unsigned)rc2, at,
            (unsigned)rc3);
        result(rc3 >= 0 && run_code(at), "direct memory made executable: code written and run");
    }
#endif
    if (reservation)
    {
        uint8_t *in = reservation + 0x100000;
        uint8_t *m = mmap(in, 1u << 20, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0);
        if (m == MAP_FAILED)
            say("  inside the reservation: %s\n", strerror(errno));
        result(m == in && run_code(in), "the same inside the 4 GiB reservation");
        mmap(in, 1u << 20, PROT_NONE, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0);
    }
}


/* ---------------------------------------------------------- the low 4 GiB */

static int free_at(uintptr_t at, size_t len)
{
    void *p = mmap((void *)at, len, PROT_NONE, MAP_ANON | MAP_PRIVATE | MAP_FIXED | MAP_EXCL, -1, 0);
    if (p == MAP_FAILED)
        return 0;
    munmap(p, len);
    return 1;
}

static void test_low(void)
{
    say("\n9. The guest's 4 GiB at address 0 (as xbased places them)\n");
    int here = 0;
    void *heap = malloc(64);
    say("  this program at %p, its data at %p, the heap at %p, the stack at %p, libc's memcpy at %p\n",
        (void *)test_low, (void *)&passed, heap, (void *)&here, (void *)memcpy);
    free(heap);
    if (reservation)
    {
        munmap(reservation, GIB4); /* (test 2's, out of the way) */
        reservation = NULL;
    }
    const size_t len = GIB4 - 0x10000;
    if ((uintptr_t)test_low < GIB4 || (uintptr_t)&passed < GIB4)
    {
        /* this program is itself in the low 4 GiB (the PS5 loads an app's code at 0x400000): there's no asking for
         * them (the PS5 took MAP_FIXED over the app's own code, and it crashed); what's free is mapped instead */
        say("  this program is inside the low 4 GiB: they can't be the guest's as they are\n");
        result(0, "the low 4 GiB free for the guest");
        say("  the low 4 GiB in 64 MiB steps (. free, # in use):\n  ");
        for (uintptr_t a = 0x4000000; a < GIB4; a += 64u << 20)
        {
            void *p = mmap((void *)a, 16384, PROT_NONE, MAP_ANON | MAP_PRIVATE, -1, 0); /* a hint, never fixed */
            say("%c", p == (void *)a ? '.' : '#');
            if (p != MAP_FAILED)
                munmap(p, 16384);
            if ((a >> 26) % 64 == 63)
                say("\n  ");
        }
        say("\n");
        return;
    }
    void *r = mmap((void *)0x10000, len, PROT_NONE, MAP_ANON | MAP_PRIVATE | MAP_FIXED | MAP_EXCL, -1, 0);
    if (r == MAP_FAILED)
        say("  mmap(0x10000, 4 GiB - 64 KiB, fixed, exclusive): %s\n", strerror(errno));
    result(r == (void *)0x10000, "the 4 GiB from 0x10000 reserved, at that address");
    if (r == MAP_FAILED)
    {
        /* what is there: each 64 MiB of the low 4 GiB, free or not */
        say("  the low 4 GiB in 64 MiB steps (. free, # in use):\n  ");
        for (uintptr_t a = 0; a < GIB4; a += 64u << 20)
        {
            say("%c", free_at(a ? a : 0x10000, (64u << 20) - (a ? 0 : 0x10000)) ? '.' : '#');
            if ((a >> 26) % 64 == 63)
                say("\n  ");
        }
        say("\n");
        /* where the first thing in the way is, to 16 KiB */
        for (uintptr_t a = 0x10000; a < GIB4; a += 16384)
            if (!free_at(a, 16384))
            {
                say("  the first page in use: %#lx\n", (unsigned long)a);
                break;
            }
        return;
    }
    /* RAM at its window, from the shared memory object */
    if (shm_fd >= 0)
    {
        uint8_t *window = (uint8_t *)(uintptr_t)WINDOW;
        void *m = mmap(window, RAM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, shm_fd, 0);
        if (m != window)
            say("  shared memory at 0x80000000: %s\n", strerror(errno));
        uint8_t *low = (uint8_t *)(uintptr_t)0x10000;
        int ok = m == window && mmap(low, 16384, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, shm_fd, 0x10000) == low &&
                 same_bytes(low, window + 0x10000, 0x55);
        result(ok, "RAM at 0x80000000 and a page of it again at 0x10000, the same bytes");
    }
#if defined(__PROSPERO__)
    {
        /* direct memory there instead (a big app's anonymous memory budget is small: LindberghStation's guest is
         * direct memory) */
        int64_t phys = 0;
        int rc = sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), RAM_SIZE, 0x200000, 0, &phys);
        void *at = (void *)(uintptr_t)0xc0000000u;
        int rc2 = rc < 0 ? rc : sceKernelMapDirectMemory(&at, RAM_SIZE, 0x3, 0x10, phys, 0x200000);
        void *low = (void *)(uintptr_t)0x20000;
        int rc3 = rc2 < 0 ? rc2 : sceKernelMapDirectMemory(&low, 16384, 0x3, 0x10, phys + 0x10000, 16384);
        say("  128 MiB of direct memory: %#x, at 0xc0000000: %#x (%p), a page of it at 0x20000: %#x (%p)\n",
            (unsigned)rc, (unsigned)rc2, at, (unsigned)rc3, low);
        result(rc3 >= 0 && at == (void *)(uintptr_t)0xc0000000u && low == (void *)(uintptr_t)0x20000 &&
                   same_bytes(low, (uint8_t *)at + 0x10000, 0x66),
               "direct memory at 0xc0000000 and a page of it again at 0x20000, the same bytes");
    }
#endif
    /* translated code below 4 GiB */
    uint8_t *code = (uint8_t *)(uintptr_t)0x40000000u;
    void *m = mmap(code, 1u << 20, PROT_READ | PROT_WRITE | PROT_EXEC, MAP_ANON | MAP_PRIVATE | MAP_FIXED, -1, 0);
    if (m != code)
        say("  read-write-execute at 0x40000000: %s\n", strerror(errno));
    result(m == code && run_code(code), "code written and run at 0x40000000");
    munmap(r, len);
}

/* ------------------------------------------------- the guest through %gs */

#if defined(__x86_64__) && defined(__FreeBSD__)
#include <machine/sysarch.h>
#endif

/* a 32-bit address read through %gs (65 67 8b 00: mov eax, gs:[eax]) */
__attribute__((noinline)) static uint32_t gs_read(uint32_t addr)
{
    uint32_t v = addr;
    __asm__ volatile(".byte 0x65, 0x67, 0x8b, 0x00" : "+a"(v) : : "memory");
    return v;
}

static void test_gs(void)
{
    say("\n10. The guest's 4 GiB anywhere, reached through %%gs\n");
#if !defined(__x86_64__) || !defined(AMD64_SET_GSBASE)
    say("  (FreeBSD's sysarch only)\n");
#else
    uint8_t *base = NULL;
#if defined(__PROSPERO__)
    {
        void *at = NULL;
        int rc = sceKernelReserveVirtualRange(&at, GIB4, 0, 0x10000);
        say("  sceKernelReserveVirtualRange(4 GiB): %#x at %p\n", (unsigned)rc, at);
        if (rc == 0)
            base = at;
    }
#endif
    if (!base)
    {
        void *p = mmap(NULL, GIB4, PROT_NONE, MAP_ANON | MAP_PRIVATE, -1, 0);
        base = p == MAP_FAILED ? NULL : p;
    }
    result(base != NULL, "4 GiB of address space reserved");
    if (!base)
        return;
    /* RAM at its window: shared memory, or else direct memory */
    uint8_t *window = base + WINDOW;
    int ram = 0;
    int fd = shm_open(SHM_ANON, O_RDWR | O_CREAT, 0600);
    if (fd >= 0 && ftruncate(fd, RAM_SIZE) == 0 &&
        mmap(window, RAM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, fd, 0) == window)
    {
        uint8_t *low = base + 0x10000;
        ram = mmap(low, 16384, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_FIXED, fd, 0x10000) == low &&
              same_bytes(low, window + 0x10000, 0x77);
        say("  shared memory: RAM at +0x80000000, a page of it again at +0x10000: %s\n", ram ? "the same bytes" : "no");
    }
    else
        say("  shared memory (128 MiB) into it: %s\n", strerror(errno));
    result(ram, "shared memory mapped twice inside it (the guest's RAM)");
#if defined(__PROSPERO__)
    if (!ram)
    {
        int64_t phys = 0;
        int rc = sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), RAM_SIZE, 0x200000, 0, &phys);
        void *at = window;
        int rc2 = rc < 0 ? rc : sceKernelMapDirectMemory(&at, RAM_SIZE, 0x3, 0x10, phys, 0x200000);
        void *low = base + 0x10000;
        int rc3 = rc2 < 0 ? rc2 : sceKernelMapDirectMemory(&low, 16384, 0x3, 0x10, phys + 0x10000, 16384);
        ram = rc3 >= 0 && at == window && low == base + 0x10000 && same_bytes(low, window + 0x10000, 0x78);
        say("  direct memory instead: %#x, %#x, %#x\n", (unsigned)rc, (unsigned)rc2, (unsigned)rc3);
        result(ram, "direct memory mapped twice inside it (the guest's RAM)");
    }
#endif
    if (!ram)
        return;
    /* %gs's base the guest's 0: its addresses read through it */
    uint64_t old = 0, now = 0;
    sysarch(AMD64_GET_GSBASE, &old);
    uint64_t want = (uint64_t)(uintptr_t)base;
    int rc = sysarch(AMD64_SET_GSBASE, &want);
    sysarch(AMD64_GET_GSBASE, &now);
    say("  sysarch(AMD64_SET_GSBASE, %p): %d (it was %#lx, now %#lx)\n", (void *)base, rc, (unsigned long)old,
        (unsigned long)now);
    *(volatile uint32_t *)(window + 0x123450) = 0x12345678u;
    *(volatile uint32_t *)(window + 0x10000) = 0xcafef00du;
    /* (volatile: set between sigsetjmp and the longjmp back, they keep their values only so) */
    volatile int ok = 0, ok2 = 0;
    int kept = 0;
    if (rc == 0 && !sigsetjmp(recover, 1))
    {
        fault_mode = MODE_UNEXPECTED;
        ok = gs_read(WINDOW + 0x123450) == 0x12345678u;
        ok2 = gs_read(0x10000) == 0xcafef00du; /* (the alias at +0x10000) */
        /* a signal in between (a fault caught and gone past) leaves %gs's base as it was */
        raise(SIGBUS);
    }
    else if (rc == 0)
    {
        uint64_t after = 0;
        sysarch(AMD64_GET_GSBASE, &after);
        kept = after == want && gs_read(0x10000) == 0xcafef00du;
        say("  after a signal: %%gs's base %#lx\n", (unsigned long)after);
    }
    result(ok, "a guest address read through %gs (gs: and a 32-bit address)");
    result(ok2, "the same page through its other address");
    result(kept, "%gs's base kept through a signal");
    sysarch(AMD64_SET_GSBASE, &old);
    /* a fault through %gs: its address is the host's (base + the guest's) */
    if (rc == 0)
    {
        sysarch(AMD64_SET_GSBASE, &want);
        fault_count = 0;
        if (!sigsetjmp(recover, 1))
        {
            fault_mode = MODE_UNEXPECTED;
            (void)gs_read(0x40000000u); /* nothing mapped there */
        }
        sysarch(AMD64_SET_GSBASE, &old);
        say("  a read of guest 0x40000000 faults at %#lx (the base + 0x40000000: %#lx)\n", (unsigned long)fault_addr,
            (unsigned long)(want + 0x40000000u));
        result(fault_count == 1 && fault_addr == want + 0x40000000u, "a fault through %gs gives the host's address");
    }
#endif
}

int xbased_probe_run(const char *log_path, int to_stdout)
{
    passed = failed = 0;
    quiet = !to_stdout;
    mkdir(LOG_DIR, 0777);
    log_file = fopen(log_path, "w");
    say("xbased-probe: what xbased's guest memory needs of the PS5 (ChihiroStation, docs/CHIHIRO.md)\n");

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = on_fault;
    sa.sa_flags = SA_SIGINFO | SA_NODEFER;
    sigemptyset(&sa.sa_mask);
    struct sigaction old_segv, old_bus;
    sigaction(SIGSEGV, &sa, &old_segv);
    sigaction(SIGBUS, &sa, &old_bus);

    test_page_size();
    test_reserve();
    test_shm();
    test_direct();
    test_faults();
    test_exec();
    test_gs();
    test_low();

    sigaction(SIGSEGV, &old_segv, NULL);
    sigaction(SIGBUS, &old_bus, NULL);
    if (shm_fd >= 0)
        close(shm_fd), shm_fd = -1;
    say("\n%d passed, %d failed. This report: %s\n", passed, failed, log_path);
    if (log_file)
        fclose(log_file), log_file = NULL;
    return failed;
}

#if !defined(XBASED_PROBE_IN_APP)
int main(void)
{
    return xbased_probe_run(LOG_PATH, 1) ? 1 : 0;
}
#endif
