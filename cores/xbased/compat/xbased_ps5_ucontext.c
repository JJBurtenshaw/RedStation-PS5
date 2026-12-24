/*
 * ChihiroStation: where the PS5's signal context keeps the interrupted registers, for xbased's fault handling
 * (compat/linux/seh.c, hle/glue.c, through REG_* in xbased_ps5_compat.h).
 *
 * The PS5's ucontext doesn't match the SDK's header: cores/xbased/probe found rip at word 28 and rax at word 10 of it,
 * where the header says 22 and 9. So the places are found at start, as LindberghStation finds them: a ud2 with known
 * values in every register, the FPU's control word and MXCSR, then a search of the context for them; and a read and a
 * write to a shut page, for the page fault's error code. Until then (or for what isn't found) the header's places
 * stand.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <setjmp.h>
#include <signal.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#define W(m) ((int)(offsetof(ucontext_t, uc_mcontext.m) / sizeof(greg_t)))
int xbased_ps5_reg[XBASED_REG_COUNT] = {
    [XBASED_REG_R8] = W(mc_r8),   [XBASED_REG_R9] = W(mc_r9),   [XBASED_REG_R10] = W(mc_r10),
    [XBASED_REG_R11] = W(mc_r11), [XBASED_REG_R12] = W(mc_r12), [XBASED_REG_R13] = W(mc_r13),
    [XBASED_REG_R14] = W(mc_r14), [XBASED_REG_R15] = W(mc_r15), [XBASED_REG_RDI] = W(mc_rdi),
    [XBASED_REG_RSI] = W(mc_rsi), [XBASED_REG_RBP] = W(mc_rbp), [XBASED_REG_RBX] = W(mc_rbx),
    [XBASED_REG_RDX] = W(mc_rdx), [XBASED_REG_RAX] = W(mc_rax), [XBASED_REG_RCX] = W(mc_rcx),
    [XBASED_REG_RSP] = W(mc_rsp), [XBASED_REG_RIP] = W(mc_rip), [XBASED_REG_EFL] = W(mc_rflags),
    [XBASED_REG_ERR] = W(mc_err),
};
int xbased_ps5_fx = (int)offsetof(ucontext_t, uc_mcontext.mc_fpstate);
#undef W

/* how much of the context is searched */
#define CAL_WORDS 512

/* the values the ud2 is run with: each register's, in XBASED_REG_* order up to RCX */
#define CAL_VALUE(i) (0x5a00000000000000ull | ((uint64_t)(i) + 1) * 0x0001000100010001ull)
uint64_t xbased_ps5_cal_rsp;
uint16_t xbased_ps5_cal_fcw = 0x027f;  /* precision 53 bits (the default's 64) */
uint32_t xbased_ps5_cal_mxcsr = 0x7f80; /* round down (the default's nearest) */
extern char xbased_ps5_cal_ud2[];
void xbased_ps5_cal_run(void);

__asm__(".text\n"
        ".p2align 4\n"
        ".globl xbased_ps5_cal_run\n"
        "xbased_ps5_cal_run:\n"
        "    pushq $0x8d7\n" /* CF PF AF ZF SF OF */
        "    popfq\n"
        "    fldcw xbased_ps5_cal_fcw(%rip)\n"
        "    ldmxcsr xbased_ps5_cal_mxcsr(%rip)\n"
        "    movq %rsp, xbased_ps5_cal_rsp(%rip)\n"
        "    movabsq $0x5a01000100010001, %r8\n"
        "    movabsq $0x5a02000200020002, %r9\n"
        "    movabsq $0x5a03000300030003, %r10\n"
        "    movabsq $0x5a04000400040004, %r11\n"
        "    movabsq $0x5a05000500050005, %r12\n"
        "    movabsq $0x5a06000600060006, %r13\n"
        "    movabsq $0x5a07000700070007, %r14\n"
        "    movabsq $0x5a08000800080008, %r15\n"
        "    movabsq $0x5a09000900090009, %rdi\n"
        "    movabsq $0x5a0a000a000a000a, %rsi\n"
        "    movabsq $0x5a0b000b000b000b, %rbp\n"
        "    movabsq $0x5a0c000c000c000c, %rbx\n"
        "    movabsq $0x5a0d000d000d000d, %rdx\n"
        "    movabsq $0x5a0e000e000e000e, %rax\n"
        "    movabsq $0x5a0f000f000f000f, %rcx\n"
        ".globl xbased_ps5_cal_ud2\n"
        "xbased_ps5_cal_ud2:\n"
        "    ud2\n");

static sigjmp_buf cal_jump;
static uint64_t cal_words[CAL_WORDS];

static void cal_handler(int sig, siginfo_t *info, void *ctx)
{
    (void)sig;
    (void)info;
    memcpy(cal_words, ctx, sizeof cal_words);
    siglongjmp(cal_jump, 1);
}

/* runs what(), which faults, with the handler on sig; the context it gave in cal_words: 0 when it faulted */
static int cal_catch(void (*what)(void *), void *arg)
{
    static const int sigs[3] = {SIGILL, SIGSEGV, SIGBUS};
    struct sigaction sa, old[3];
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = cal_handler;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    for (int i = 0; i < 3; ++i)
        sigaction(sigs[i], &sa, &old[i]);
    memset(cal_words, 0, sizeof cal_words);
    volatile int faulted = 0;
    if (!sigsetjmp(cal_jump, 1))
        what(arg);
    else
        faulted = 1;
    for (int i = 0; i < 3; ++i)
        sigaction(sigs[i], &old[i], NULL);
    return faulted ? 0 : -1;
}

static void run_ud2(void *arg)
{
    (void)arg;
    xbased_ps5_cal_run();
}
static void read_page(void *p) { (void)*(volatile uint64_t *)p; }
static void write_page(void *p) { *(volatile uint64_t *)p = 1; }

static int find(uint64_t value, int from, int to)
{
    for (int i = from < 0 ? 0 : from; i < to && i < CAL_WORDS; ++i)
        if (cal_words[i] == value)
            return i;
    return -1;
}

int xbased_ps5_calibrate(void)
{
    static int done, result;
    if (done)
        return result;
    done = 1;
    int found[XBASED_REG_COUNT], missing = 0, fx = -1;
    for (int i = 0; i < XBASED_REG_COUNT; ++i)
        found[i] = -1;

    /* the registers, by their values at the ud2 */
    uint16_t fcw;
    uint32_t mxcsr;
    __asm__ volatile("fnstcw %0" : "=m"(fcw));
    __asm__ volatile("stmxcsr %0" : "=m"(mxcsr));
    int ok = cal_catch(run_ud2, NULL) == 0;
    __asm__ volatile("fldcw %0" ::"m"(fcw));
    __asm__ volatile("ldmxcsr %0" ::"m"(mxcsr));
    if (ok)
    {
        for (int r = XBASED_REG_R8; r <= XBASED_REG_RCX; ++r)
            found[r] = find(CAL_VALUE(r), 0, CAL_WORDS);
        found[XBASED_REG_RIP] = find((uint64_t)(uintptr_t)xbased_ps5_cal_ud2, 0, CAL_WORDS);
        found[XBASED_REG_RSP] = find(xbased_ps5_cal_rsp, 0, CAL_WORDS);
        /* rflags: between rip and rsp (rip, cs, rflags, rsp, as amd64 pushes them), the flags set before the ud2 */
        int rip = found[XBASED_REG_RIP], rsp = found[XBASED_REG_RSP];
        if (rip >= 0 && rsp > rip)
            for (int i = rip + 1; i < rsp; ++i)
                if ((cal_words[i] & 0x8d5) == 0x8d5 && cal_words[i] < 0x400000)
                    found[XBASED_REG_EFL] = i;
        /* the FXSAVE image: 16-byte aligned, FCW at +0 and MXCSR at +24 as set before the ud2 */
        for (int b = 0; b + 512 <= (int)sizeof cal_words; b += 16)
        {
            const uint8_t *p = (const uint8_t *)cal_words + b;
            uint16_t f;
            uint32_t m;
            memcpy(&f, p, 2);
            memcpy(&m, p + 24, 4);
            if (f == xbased_ps5_cal_fcw && m == xbased_ps5_cal_mxcsr)
            {
                fx = b;
                break;
            }
        }
    }

    /* the page fault's error code: bit 1 set for a write, clear for a read, just ahead of rip */
    int rip = found[XBASED_REG_RIP] >= 0 ? found[XBASED_REG_RIP] : xbased_ps5_reg[XBASED_REG_RIP];
    long page = sysconf(_SC_PAGESIZE);
    void *shut = mmap(NULL, (size_t)page, PROT_NONE, MAP_ANON | MAP_PRIVATE, -1, 0);
    if (shut != MAP_FAILED)
    {
        uint64_t rd[8], wr[8];
        int a = cal_catch(read_page, shut) == 0;
        memcpy(rd, &cal_words[rip >= 8 ? rip - 8 : 0], sizeof rd);
        int b = cal_catch(write_page, shut) == 0;
        memcpy(wr, &cal_words[rip >= 8 ? rip - 8 : 0], sizeof wr);
        if (a && b && rip >= 8)
            for (int i = 7; i >= 0; --i)
                if (!(rd[i] & 2) && (wr[i] & 2) && (rd[i] | 2) == wr[i] && wr[i] < 0x100)
                {
                    found[XBASED_REG_ERR] = rip - 8 + i;
                    break;
                }
        munmap(shut, (size_t)page);
    }

    for (int i = 0; i < XBASED_REG_COUNT; ++i)
    {
        if (found[i] >= 0)
            xbased_ps5_reg[i] = found[i];
        else
            ++missing;
    }
    if (fx >= 0)
        xbased_ps5_fx = fx;
    else
        ++missing;
    result = missing;
    return result;
}
