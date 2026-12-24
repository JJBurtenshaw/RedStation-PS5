/*
 * ChihiroStation - xbased's Sega Chihiro core as a libretro core, for the PS5 (tools/build-xbased.sh puts it in
 * build/xbased-ps5/libxbased.a with xbased, its functions renamed xbased_retro_*; src/core/host.c drives it).
 *
 * The game is a MAME set: its zip (hotd3.zip, the PIC that holds the disc's key) and the GD-ROM's CHD in a folder of
 * the set's name beside it (hotd3/gdx-0001.chd), or in a chds folder beside the roms folder (mame/roms, mame/chds).
 * xbased boots the CHD as its disc (core.c: boot.id, the Chihiro's media board) and finds the key in the zip
 * (arcade/pic.c, g_nc_arc_key_zip).
 *
 * The picture: xbased renders through Vulkan on the host's device. The host asks for that device through the
 * negotiation interface (create_device): xbased makes it on the host's instance and GPU (hle_vk_init with
 * g_hle_vk_host), and the host draws each finished frame of xbased's display ring (hle_disp_acquire) as libretro's
 * set_image. xbased's threads submit to the one queue too, under the host's lock (lock_queue).
 * The sound: the APU's 48 kHz stereo, drained each frame (xbased_ps5_audio_take).
 * The controls: the Chihiro's JVS I/O board reads an Xbox pad per player (nc_pad_set): Cross A, Circle B, Square X,
 * Triangle Y, L1 white, R1 black, L2 and R2 the triggers, Options Start, the touchpad (Select) a coin. The cabinet's
 * Test and Service: L3 and R3 as the host sends them (src/main.c, arcade_cabinet_buttons: never from a stick).
 *
 * xbased can't stop and start again in one process (its threads, its guest memory, the GPU device): closing the
 * game restarts the app (src/main.c).
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <libretro.h>
#include <libretro_vulkan.h>

#include "native/arcade/jvs.h"
#include "native/hle/hle_native.h"
#include "native/arcade/profiles.h"
#include "native/core/core.h"
#include "native/dev/usb.h"
#include "native/kernel/kernel.h"
#include "native/state/save.h"
#include "hw/xbox/hle/vk/back_int.h"
#include "hw/xbox/hle/vk/display.h"
#include "hw/xbox/hle/vk/vkdev.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <sched.h>
#include <signal.h>
#include <sys/mman.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

extern char g_nc_arc_key_zip[1024];
void nc_log_set_file(FILE *f);
#define XBASED_LOG "/data/ChihiroStation/xbased.log" /* xbased's own log: each game's, the last one kept */
int xbased_ps5_audio_take(int16_t *out, int max);
void nc_dev_nv2a_display_pickup(uint64_t ns);

static retro_environment_t environ_cb;
static retro_video_refresh_t video_cb;
static retro_audio_sample_batch_t audio_batch_cb;
static retro_input_poll_t input_poll_cb;
static retro_input_state_t input_state_cb;
static retro_log_printf_t log_cb;

static struct retro_hw_render_callback hw_render;
static const struct retro_hw_render_interface_vulkan *vk;

static NcCore g_core;
static int g_disc_fd = -1;
static pthread_t g_core_thread;
static volatile int g_core_state; /* 0 not started, 1 running, -1 stopped */
static uint64_t g_last_run_ns; /* when the app last asked for a frame (menu_pause_check) */
static int g_menu_paused;
static retro_set_rumble_state_t g_rumble_cb; /* the host's rumble (rumble(): the racers' force feedback) */
static bool g_started;

/* the frame on screen: a slot of xbased's display ring, released when the next one comes */
static HleDispFrame g_frame;
static bool g_have_frame;
static unsigned g_width = 640, g_height = 480;

static FILE *g_log; /* XBASED_LOG */

static void say(const char *fmt, ...)
{
    char line[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (log_cb)
        log_cb(RETRO_LOG_INFO, "xbased: %s\n", line);
    else
        fprintf(stderr, "xbased: %s\n", line);
    if (g_log)
    {
        fprintf(g_log, "core: %s\n", line);
    }
}

/* ---------------------------------------------------------------- a crash, in the log */

static int g_log_fd = -1;
static struct sigaction g_old_sig[32];

static void put_hex(char **p, uint64_t v)
{
    static const char digits[] = "0123456789abcdef";
    *(*p)++ = '0', *(*p)++ = 'x';
    for (int i = 60; i >= 0; i -= 4)
        *(*p)++ = digits[(v >> i) & 15];
}

/* A line for the fault no handler of xbased's took, then whatever handled it before (the app's, or the crash) */
static void on_crash(int sig, siginfo_t *si, void *ucp)
{
    if (g_log)
        fflush(g_log); /* (not async-signal-safe: the app is going down anyway) */
    if (g_log_fd >= 0)
    {
        char line[200], *p = line;
        const char head[] = "core: crash, signal ";
        memcpy(p, head, sizeof(head) - 1), p += sizeof(head) - 1;
        *p++ = (char)('0' + sig / 10), *p++ = (char)('0' + sig % 10);
        const char at[] = " at ";
        memcpy(p, at, sizeof(at) - 1), p += sizeof(at) - 1;
        put_hex(&p, si ? (uint64_t)(uintptr_t)si->si_addr : 0);
        if (ucp && xbased_ps5_reg[XBASED_REG_RIP] >= 0)
        {
            const char rip[] = " rip ";
            memcpy(p, rip, sizeof(rip) - 1), p += sizeof(rip) - 1;
            const uint64_t rip_v = (uint64_t)XBASED_UC_GREGS(ucp)[REG_RIP];
            put_hex(&p, rip_v);
            if (rip_v < 0x10000 && xbased_ps5_reg[XBASED_REG_RSP] >= 0)
            {
                /* a call through a null pointer: where it was called from */
                const char from[] = " from ";
                memcpy(p, from, sizeof(from) - 1), p += sizeof(from) - 1;
                put_hex(&p, *(const uint64_t *)(uintptr_t)XBASED_UC_GREGS(ucp)[REG_RSP]);
            }
        }
        *p++ = '\n';
        (void)!write(g_log_fd, line, (size_t)(p - line));
    }
    const struct sigaction *old = &g_old_sig[sig & 31];
    if ((old->sa_flags & SA_SIGINFO) && old->sa_sigaction)
    {
        old->sa_sigaction(sig, si, ucp);
        return;
    }
    if (!(old->sa_flags & SA_SIGINFO) && old->sa_handler != SIG_DFL && old->sa_handler != SIG_IGN)
    {
        old->sa_handler(sig);
        return;
    }
    signal(sig, SIG_DFL);
    raise(sig);
}

static void menu_pause_check(void);

/* the log to its file every half second; and each 50 ms, whether the app stopped running frames (menu_pause_check) */
/* Every 5 s while there are any: xbased's write-tracking faults (per second), what they were and their handler's
 * time, and the 16 KiB blocks left open for busy neighbours (native/hle/dirty.c) */
static void fault_stats(void)
{
    extern uint64_t g_nc_faults_dirty, g_nc_faults_dirty_ticks, g_nc_dirty_paths[5], g_nc_hot_blocks;
    static uint64_t faults0, ticks0, paths0[5], hot0;
    const uint64_t faults = __atomic_load_n(&g_nc_faults_dirty, __ATOMIC_RELAXED),
                   ticks = __atomic_load_n(&g_nc_faults_dirty_ticks, __ATOMIC_RELAXED),
                   hot = __atomic_load_n(&g_nc_hot_blocks, __ATOMIC_RELAXED);
    uint64_t d[5];
    for (int i = 0; i < 5; i++)
    {
        const uint64_t v = __atomic_load_n(&g_nc_dirty_paths[i], __ATOMIC_RELAXED);
        d[i] = v - paths0[i];
        paths0[i] = v;
    }
    if (faults != faults0 && !g_menu_paused)
        say("write faults per s: %.0f (first write %.0f, neighbour run against RAM %.0f, block opened %.0f); "
            "%.1f ms a second in the handler; %.1f blocks a second left open",
            (faults - faults0) / 5.0, d[0] / 5.0, d[2] / 5.0, d[3] / 5.0, (ticks - ticks0) / 1596.3e3 / 5.0,
            (hot - hot0) / 5.0);
    faults0 = faults;
    ticks0 = ticks;
    hot0 = hot;
}

static void *log_flusher(void *arg)
{
    (void)arg;
    const struct timespec tick = {0, 50000000};
    for (unsigned n = 1;; n++)
    {
        nanosleep(&tick, NULL);
        menu_pause_check();
        if (n % 100 == 0 && g_core_state == 1)
            fault_stats();
        if (g_log && n % 10 == 0)
            fflush(g_log);
    }
    return NULL;
}

static void crash_log_install(void)
{
    static bool flushing;
    if (!flushing)
    {
        pthread_t t;
        flushing = pthread_create(&t, NULL, log_flusher, NULL) == 0;
        if (flushing)
            pthread_detach(t);
    }
    static const int sigs[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT};
    xbased_ps5_calibrate();
    for (size_t i = 0; i < sizeof(sigs) / sizeof(sigs[0]); ++i)
    {
        struct sigaction sa;
        memset(&sa, 0, sizeof(sa));
        sa.sa_sigaction = on_crash;
        sa.sa_flags = SA_SIGINFO | SA_NODEFER;
        sigemptyset(&sa.sa_mask);
        sigaction(sigs[i], &sa, &g_old_sig[sigs[i] & 31]);
    }
}

static uint64_t now_ns(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec;
}

/* ---------------------------------------------------------------- the device */

static void queue_lock(void *user)
{
    (void)user;
    if (vk && vk->lock_queue)
        vk->lock_queue(vk->handle);
}

static void queue_unlock(void *user)
{
    (void)user;
    if (vk && vk->unlock_queue)
        vk->unlock_queue(vk->handle);
}

/* The host's instance and GPU: xbased's device on them, with the host's extensions (its swapchain) besides its own */
static bool create_device(struct retro_vulkan_context *context, VkInstance instance, VkPhysicalDevice gpu,
                          VkSurfaceKHR surface, PFN_vkGetInstanceProcAddr gipa, const char **extensions,
                          unsigned extension_count, const char **layers, unsigned layer_count,
                          const VkPhysicalDeviceFeatures *features)
{
    (void)surface, (void)layers, (void)layer_count, (void)features;
    if (volkGetInstanceVersion() == 0)
        volkInitializeCustom(gipa);
    g_hle_vk_host.instance = instance;
    g_hle_vk_host.gpu = gpu;
    g_hle_vk_host.extensions = extensions;
    g_hle_vk_host.extension_count = extension_count;
    g_hle_vk_host.lock_queue = queue_lock;
    g_hle_vk_host.unlock_queue = queue_unlock;
    const int r = hle_vk_init();
    if (r != 0)
    {
        say("Vulkan: xbased's device couldn't be made (%d): %s", r, g_hvk.caps.missing[0] ? g_hvk.caps.missing : "-");
        return false;
    }
    memset(context, 0, sizeof(*context));
    context->gpu = g_hvk.phys;
    context->device = g_hvk.dev;
    context->queue = g_hvk.queue;
    context->queue_family_index = g_hvk.qfam;
    context->presentation_queue = g_hvk.queue;
    context->presentation_queue_family_index = g_hvk.qfam;
    say("Vulkan: %s, queue family %u", g_hvk.props.deviceName, g_hvk.qfam);
    return true;
}

static const struct retro_hw_render_context_negotiation_interface_vulkan negotiation = {
    RETRO_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_VULKAN,
    RETRO_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE_VULKAN_VERSION,
    NULL,
    create_device,
    NULL,
};


/* ---------------------------------------------------------------- a profile of the guest CPU's thread
 * Where its time goes (beta14: each kernel call ~60 ms of wall time for ~1 ms of its own CPU): every 2 ms for the
 * first minute it is stopped by SIGUSR2 and its stack scanned for return addresses into the app's code; the most
 * frequent are logged every 10 s, as offsets from retro_run (nm the build's llvm-pie.elf). */
extern const char __ehdr_start[];


#define PROF_SLOTS 1024
static struct
{
    uintptr_t at;
    uint32_t hits;
} g_prof[PROF_SLOTS];
static volatile uint32_t g_prof_seq, g_prof_samples, g_prof_outside;

static void prof_add(uintptr_t a)
{
    uint32_t h = (uint32_t)((a * 0x9E3779B97F4A7C15ull) >> 54) & (PROF_SLOTS - 1);
    for (int i = 0; i < 16; i++, h = (h + 1) & (PROF_SLOTS - 1))
    {
        if (g_prof[h].at == a || g_prof[h].at == 0)
        {
            g_prof[h].at = a;
            g_prof[h].hits++;
            return;
        }
    }
}

static void prof_signal(int sig, siginfo_t *si, void *ucp)
{
    (void)sig, (void)si;
    const uintptr_t lo = (uintptr_t)__ehdr_start, hi = lo + 0x4000000; /* (the app: 44 MB; no etext with its linker script) */
    if (ucp && xbased_ps5_reg[XBASED_REG_RIP] >= 0 && xbased_ps5_reg[XBASED_REG_RSP] >= 0)
    {
        const uintptr_t rip = (uintptr_t)XBASED_UC_GREGS(ucp)[REG_RIP];
        const uintptr_t *sp = (const uintptr_t *)(uintptr_t)XBASED_UC_GREGS(ucp)[REG_RSP];
        if (rip >= lo && rip < hi)
            prof_add(rip | 1); /* (odd: where it was, not a return address) */
        else
            g_prof_outside++;
        int found = 0;
        for (int i = 0; i < 512 && found < 4; i++) /* (4 KiB of stack: its own frames are on it) */
            if (sp[i] >= lo && sp[i] < hi)
            {
                prof_add(sp[i]);
                found++;
            }
    }
    g_prof_samples++;
    __atomic_add_fetch(&g_prof_seq, 1, __ATOMIC_RELEASE);
}

static void prof_report(void)
{
    uint32_t idx[24] = {0};
    int n = 0;
    for (int k = 0; k < 24; k++)
    {
        int best = -1;
        for (int i = 0; i < PROF_SLOTS; i++)
        {
            bool taken = false;
            for (int j = 0; j < n; j++)
                taken |= (int)idx[j] == i;
            if (!taken && g_prof[i].hits && (best < 0 || g_prof[i].hits > g_prof[best].hits))
                best = i;
        }
        if (best < 0)
            break;
        idx[n++] = (uint32_t)best;
    }
    char line[1024];
    size_t w = (size_t)snprintf(line, sizeof(line), "profile: %u samples (%u outside the app's code), retro_run at %p:",
                                g_prof_samples, g_prof_outside, (void *)retro_run);
    for (int j = 0; j < n && w < sizeof(line) - 40; j++)
        w += (size_t)snprintf(line + w, sizeof(line) - w, " %s+%#lx:%u", g_prof[idx[j]].at & 1 ? "at" : "ret",
                              (unsigned long)((g_prof[idx[j]].at & ~(uintptr_t)1) - (uintptr_t)retro_run),
                              g_prof[idx[j]].hits);
    say("%s", line);
}

static void *prof_thread(void *arg)
{
    (void)arg;
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = prof_signal;
    sa.sa_flags = SA_SIGINFO | SA_RESTART;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGUSR2, &sa, NULL) != 0)
        return NULL;
    const struct timespec tick = {0, 2000000};
    for (int t = 1; t <= 30000 && __atomic_load_n(&g_core_state, __ATOMIC_ACQUIRE) >= 0; t++)
    {
        nanosleep(&tick, NULL);
        if (__atomic_load_n(&g_core_state, __ATOMIC_ACQUIRE) == 1)
            pthread_kill(g_core_thread, SIGUSR2);
        if (t % 5000 == 0)
            prof_report();
    }
    return NULL;
}

/* ---------------------------------------------------------------- the core's thread */

static void buttons_load(const char *game_path);
static uint64_t g_boot_ns;
static char g_boot_state[1100]; /* the state the game boots into (retro_chihiro_state_at_boot) */ /* when booting began, until the first picture (say) */

static void *core_thread(void *arg)
{
    (void)arg;
    /* Console timing on, but the drive's time next to none (NC_DEVTIME: no request time, 4 GB/s): a Chihiro game
     * reads from the media board's memory, the disc copied into it before the game starts, and even a quarter of
     * the DVD drive's time held The House of the Dead III about 20 s before its first picture. Timing stays on for
     * what it does besides: each read the cache doesn't hold goes to xbased's reader thread, its caller waiting
     * (kernel/io.c, NtReadFile), so the game's other threads and its interrupts run meanwhile. With timing off a
     * read ran on the game's own CPU, and a CHD read over NFS held it 100 ms and more: OutRun 2 SP's interrupt
     * then walked a list another thread was midway through (guest 7ffffff8, eip 001eac6c) and crashed. */
    setenv("NC_DEVTIME", "0,4000000,0,4000000", 1);
    nc_io_set_device_time(1);
    g_boot_ns = now_ns();
    say("booting");
    if (!nc_core_boot(&g_core, g_disc_fd))
    {
        say("the game didn't boot");
        __atomic_store_n(&g_core_state, -1, __ATOMIC_RELEASE);
        return NULL;
    }
    g_disc_fd = -1; /* (the core's now) */
    say("booted, running");
    __atomic_store_n(&g_core_state, 1, __ATOMIC_RELEASE);
    nc_core_run(&g_core);
    say("the game stopped");
    __atomic_store_n(&g_core_state, -1, __ATOMIC_RELEASE);
    return NULL;
}

static void context_reset(void)
{
    if (!environ_cb(RETRO_ENVIRONMENT_GET_HW_RENDER_INTERFACE, (void *)&vk) || !vk ||
        vk->interface_type != RETRO_HW_RENDER_INTERFACE_VULKAN)
    {
        say("no Vulkan interface from the host");
        vk = NULL;
        return;
    }
    if (g_started)
        return;
    g_started = true;
    say("Vulkan context from the host; the core's fault handler");
    nc_core_fault_install(&g_core);
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setstacksize(&attr, 16u << 20);
    /* the guest's CPU at the app's own thread's priority: a new thread's default left it waiting ~60 ms at a time
     * (beta13: every kernel call "held the CPU" 60 ms, interrupts taken as late) */
    {
        int policy = 0;
        struct sched_param param;
        if (pthread_getschedparam(pthread_self(), &policy, &param) == 0)
        {
            pthread_attr_setinheritsched(&attr, PTHREAD_EXPLICIT_SCHED);
            pthread_attr_setschedpolicy(&attr, policy);
            pthread_attr_setschedparam(&attr, &param);
            say("the core's thread: policy %d, priority %d (the app's)", policy, param.sched_priority);
        }
    }
    int created = pthread_create(&g_core_thread, &attr, core_thread, NULL);
    if (created != 0)
    {
        say("the core's thread at that priority: refused (%d), the default instead", created);
        pthread_attr_setinheritsched(&attr, PTHREAD_INHERIT_SCHED);
        created = pthread_create(&g_core_thread, &attr, core_thread, NULL);
    }
    if (created != 0)
    {
        say("no thread for the core");
        g_core_state = -1;
    }
    pthread_attr_destroy(&attr);
    /* the profile only when asked for (a file named run-xbased-profile in the data folder): it reads the guest
     * CPU's thread's stack from a signal, and a read past that stack's end can reach memory the PS5 doesn't let be
     * read (SYSTEM_XO_VIOLATION) */
    pthread_t prof;
    if (created == 0 && access("/data/ChihiroStation/run-xbased-profile", F_OK) == 0 &&
        pthread_create(&prof, NULL, prof_thread, NULL) == 0)
        pthread_detach(prof);
}

static void context_destroy(void)
{
    /* the device stays xbased's until the app restarts (the header) */
}

/* ---------------------------------------------------------------- libretro */

void retro_set_environment(retro_environment_t cb)
{
    environ_cb = cb;
    struct retro_log_callback logging;
    if (cb(RETRO_ENVIRONMENT_GET_LOG_INTERFACE, &logging))
        log_cb = logging.log;
    bool no_game = false;
    cb(RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME, &no_game);
}

void retro_set_video_refresh(retro_video_refresh_t cb) { video_cb = cb; }
void retro_set_audio_sample(retro_audio_sample_t cb) { (void)cb; }
void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) { audio_batch_cb = cb; }
void retro_set_input_poll(retro_input_poll_t cb) { input_poll_cb = cb; }
void retro_set_input_state(retro_input_state_t cb) { input_state_cb = cb; }
void retro_set_controller_port_device(unsigned port, unsigned device) { (void)port, (void)device; }

void retro_init(void) {}
void retro_deinit(void) {}
unsigned retro_api_version(void) { return RETRO_API_VERSION; }

void retro_get_system_info(struct retro_system_info *info)
{
    memset(info, 0, sizeof(*info));
    info->library_name = "xbased";
    info->library_version = "ChihiroStation";
    info->valid_extensions = "zip|7z|chd";
    info->need_fullpath = true;
    info->block_extract = true;
}

void retro_get_system_av_info(struct retro_system_av_info *info)
{
    memset(info, 0, sizeof(*info));
    info->geometry.base_width = g_width;
    info->geometry.base_height = g_height;
    info->geometry.max_width = 5120; /* (4x of 1280x960, a game's largest) */
    info->geometry.max_height = 3840;
    info->geometry.aspect_ratio = 4.0f / 3.0f;
    info->timing.fps = 60.0;
    info->timing.sample_rate = 48000.0;
}

static bool is_file(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

/* The first .chd in dir: true with its path */
static bool chd_in(const char *dir, char *out, size_t size)
{
    DIR *d = opendir(dir);
    if (!d)
        return false;
    bool found = false;
    struct dirent *e;
    while (!found && (e = readdir(d)))
    {
        const size_t n = strlen(e->d_name);
        if (n > 4 && !strcasecmp(e->d_name + n - 4, ".chd"))
        {
            snprintf(out, size, "%s/%s", dir, e->d_name);
            found = is_file(out);
        }
    }
    closedir(d);
    return found;
}

/* A set's CHD: <dir>/<set>/*.chd, the chds folder beside the roms one (mame/chds/<set>), <dir>/<set>.chd */
static bool find_chd(const char *zip, char *out, size_t size)
{
    char dir[1024], set[256], try_dir[1300];
    snprintf(dir, sizeof(dir), "%s", zip);
    char *slash = strrchr(dir, '/');
    const char *file = slash ? slash + 1 : dir;
    snprintf(set, sizeof(set), "%s", file);
    char *dot = strrchr(set, '.');
    if (dot)
        *dot = '\0';
    if (slash)
        *slash = '\0';
    else
        snprintf(dir, sizeof(dir), ".");
    snprintf(try_dir, sizeof(try_dir), "%s/%s", dir, set);
    if (chd_in(try_dir, out, size))
        return true;
    char parent[1024];
    snprintf(parent, sizeof(parent), "%s", dir);
    char *p = strrchr(parent, '/');
    if (p)
    {
        *p = '\0';
        static const char *const folders[] = {"chds", "chd", "CHDs", "CHD"};
        for (size_t i = 0; i < sizeof(folders) / sizeof(folders[0]); i++)
        {
            snprintf(try_dir, sizeof(try_dir), "%s/%s/%s", parent, folders[i], set);
            if (chd_in(try_dir, out, size))
                return true;
        }
    }
    snprintf(out, size, "%s/%s.chd", dir, set);
    return is_file(out);
}

/* ---------------------------------------------------------------- what a write fault costs on this PS5 (diagnostic)
 * Guest-write tracking takes a fault per write-protected block the guest stores to: its round trip (the fault, the
 * signal, mprotect to open, the store again) and mprotect's own, timed before xbased's handlers are in. */
static volatile uint8_t *g_bench_page;
static volatile unsigned g_bench_faults;

static void bench_fault(int sig, siginfo_t *si, void *uc)
{
    (void)sig, (void)uc;
    uintptr_t page = (uintptr_t)si->si_addr & ~(uintptr_t)16383;
    if (page == (uintptr_t)g_bench_page && mprotect((void *)page, 16384, PROT_READ | PROT_WRITE) == 0)
    {
        g_bench_faults++;
        return;
    }
    _exit(99);
}

static void fault_bench(void)
{
#if XBASED_DIAG
    void *m = mmap(NULL, 16384, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (m == MAP_FAILED)
        return;
    g_bench_page = m;
    g_bench_page[0] = 1;
    struct sigaction sa, old_segv, old_bus;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = bench_fault;
    sa.sa_flags = SA_SIGINFO;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, &old_segv);
    sigaction(SIGBUS, &sa, &old_bus);
    enum { N = 2000 };
    uint64_t t0 = now_ns();
    for (int i = 0; i < N; i++)
    {
        mprotect(m, 16384, PROT_READ | PROT_WRITE);
        mprotect(m, 16384, PROT_READ);
    }
    mprotect(m, 16384, PROT_READ | PROT_WRITE);
    uint64_t t1 = now_ns();
    for (int i = 0; i < N; i++)
    {
        mprotect(m, 16384, PROT_READ);
        g_bench_page[i & 4095] = (uint8_t)i; /* faults, opened by bench_fault, runs again */
    }
    uint64_t t2 = now_ns();
    sigaction(SIGSEGV, &old_segv, NULL);
    sigaction(SIGBUS, &old_bus, NULL);
    munmap(m, 16384);
    say("write fault cost: %.1f us a fault (protect, store, fault, open, store again; %u of %d), mprotect %.1f us",
        (t2 - t1) / 1e3 / N, g_bench_faults, N, (t1 - t0) / 1e3 / (2 * N));
#endif
}

bool retro_load_game(const struct retro_game_info *game)
{
    if (!game || !game->path)
        return false;
    FILE *log = fopen(XBASED_LOG, "w");
    if (log)
    {
        /* buffered, flushed twice a second (log_flusher): unbuffered, each line was a write to /data that held the
         * guest's CPU for tens of ms (beta15's profile: its thread mostly in nc_log); a crash flushes it (on_crash) */
        setvbuf(log, NULL, _IOFBF, 1u << 16);
        nc_log_set_file(log);
        g_log = log;
        g_log_fd = fileno(log);
    }
    say("loading %s", game->path);
    fault_bench();
    {
        struct retro_rumble_interface ri = {0};
        g_rumble_cb = environ_cb(RETRO_ENVIRONMENT_GET_RUMBLE_INTERFACE, &ri) ? ri.set_rumble_state : NULL;
    }
    crash_log_install();
    char chd[1300];
    const size_t n = strlen(game->path);
    if (n > 4 && !strcasecmp(game->path + n - 4, ".chd"))
        snprintf(chd, sizeof(chd), "%s", game->path);
    else if (!find_chd(game->path, chd, sizeof(chd)))
    {
        say("no CHD for %s (in a folder of the set's name beside it, or in mame/chds)", game->path);
        struct retro_message msg = {"This game's CHD (its GD-ROM) wasn't found beside its zip.", 600};
        environ_cb(RETRO_ENVIRONMENT_SET_MESSAGE, &msg);
        return false;
    }
    snprintf(g_nc_arc_key_zip, sizeof(g_nc_arc_key_zip), "%s", game->path);
    buttons_load(game->path);
    if (g_boot_state[0])
    {
        say("the game boots into the state %s", g_boot_state);
        nc_core_set_loadstate(g_boot_state);
        g_boot_state[0] = '\0';
    }
    xbased_ps5_name_file(chd);
    g_disc_fd = open(chd, O_RDONLY);
    xbased_ps5_name_fd(g_disc_fd, chd);
    if (g_disc_fd < 0)
    {
        say("can't open %s: %s", chd, strerror(errno));
        return false;
    }
    say("%s, its disc %s", game->path, chd);

    /* the console's hard disk (the Chihiro has none, its kernel's partitions still are): in the saves folder */
    const char *saves = NULL;
    if (!environ_cb(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY, &saves) || !saves)
        environ_cb(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY, &saves);
    if (saves)
    {
        char hdd[1100];
        snprintf(hdd, sizeof(hdd), "%s/xbased-hdd", saves);
        mkdir(hdd, 0777);
        nc_io_set_hdd_root(hdd);
    }

    enum retro_pixel_format fmt = RETRO_PIXEL_FORMAT_XRGB8888;
    environ_cb(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &fmt);
    memset(&hw_render, 0, sizeof(hw_render));
    hw_render.context_type = RETRO_HW_CONTEXT_VULKAN;
    hw_render.version_major = VK_API_VERSION_1_3;
    hw_render.context_reset = context_reset;
    hw_render.context_destroy = context_destroy;
    if (!environ_cb(RETRO_ENVIRONMENT_SET_HW_RENDER, &hw_render))
    {
        say("the host has no Vulkan for the core");
        return false;
    }
    environ_cb(RETRO_ENVIRONMENT_SET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE, (void *)&negotiation);
    say("loaded; waiting for the host's Vulkan device");
    return true;
}

bool retro_load_game_special(unsigned type, const struct retro_game_info *info, size_t num)
{
    (void)type, (void)info, (void)num;
    return false;
}

void retro_unload_game(void)
{
    __atomic_store_n(&g_last_run_ns, 0, __ATOMIC_RELAXED); /* (no resume by the watch: the app restarts) */
    /* the guest stopped where it is; the app restarts (the header) */
    if (__atomic_load_n(&g_core_state, __ATOMIC_ACQUIRE) == 1)
        nc_kernel_set_paused(&g_core.kernel, true);
}

/* ---------------------------------------------------------------- each frame */

/* ---------------------------------------------------------------- the game's buttons (the game menu's Buttons) */

/* The PS5's buttons a game's control can be on, in the game menu's order (src/embed.h, EMBED_PAD_BUTTONS): Cross,
 * Circle, Square, Triangle, L1, R1, L2, R2, None */
static const unsigned PAD_IDS[8] = {RETRO_DEVICE_ID_JOYPAD_B,  RETRO_DEVICE_ID_JOYPAD_A,  RETRO_DEVICE_ID_JOYPAD_Y,
                                    RETRO_DEVICE_ID_JOYPAD_X,  RETRO_DEVICE_ID_JOYPAD_L,  RETRO_DEVICE_ID_JOYPAD_R,
                                    RETRO_DEVICE_ID_JOYPAD_L2, RETRO_DEVICE_ID_JOYPAD_R2};
#define PAD_NONE 8

/* the Xbox pad's analog buttons (A, B, X, Y, black, white, LT, RT): which PS5 button each one is, at first and now */
static const int MAP_DEFAULT[8] = {0, 1, 2, 3, 5, 4, 6, 7};
static int g_map[8] = {0, 1, 2, 3, 5, 4, 6, 7};
static char g_map_file[1200]; /* where the game's are kept: <data>/buttons/<set>.ini */

/* A cabinet's controls, as the I/O board takes them from the pad (xbased's arcade/jvs.c): each one's name and the pad
 * button it comes from */
typedef struct
{
    const char *name;
    int slot; /* 0 A, 1 B, 2 X, 3 Y, 4 black, 5 white, 6 LT, 7 RT */
} Control;

static const Control DRIVE_SPRING[] = {{"Accelerate", 7}, {"Brake", 6},        {"Button 1", 0},  {"Button 2", 1},
                                       {"Button 3", 2},   {"View change", 3},  {"Shift up", 4},  {"Shift down", 5}};
static const Control DRIVE_DR[] = {{"Accelerate", 7}, {"Brake", 6}, {"Button 1", 0}, {"Button 2", 1}, {"Button 3", 2},
                                   {"Drive", 4},      {"Reverse", 5}};
static const Control DRIVE_H[] = {{"Accelerate", 7}, {"Brake", 6},     {"Button 1", 0},  {"Button 2", 1},
                                  {"View change", 3}, {"Gear up", 4}, {"Gear down", 5}};
/* the guns' switches besides the trigger (arcade/jvs.c, k_gun_cal): LB's (white) and RB's (black) */
static const Control GUN[] = {{"Trigger", 0}, {"Weapon change", 5}, {"Pedal", 4}};          /* Virtua Cop 3 */
static const Control GUN_GHOST[] = {{"Trigger", 0}, {"Action", 5}, {"Weapon change", 4}}; /* Ghost Squad */
static const Control GUN_HOTD[] = {{"Trigger", 0}, {"Reload", 5}};                       /* House of the Dead III */
static char g_set[256]; /* the game's set (buttons_load) */
static const Control BUTTONS[] = {{"Button 1", 0}, {"Button 2", 1}, {"Button 3", 2},
                                  {"Button 4", 3}, {"Button 5", 4}, {"Button 6", 5}};

static const Control *controls(int *count)
{
    int kind = NC_ARC_NONE, lever = 0;
    nc_jvs_layout(&kind, &lever);
#define LIST(a) (*count = (int)(sizeof(a) / sizeof(a[0])), a)
    if (kind == NC_ARC_DRIVE)
        return lever == 2 ? LIST(DRIVE_DR) : lever == 3 ? LIST(DRIVE_H) : LIST(DRIVE_SPRING);
    if (kind == NC_ARC_GUN)
        return !strncasecmp(g_set, "ghostsq", 7) ? LIST(GUN_GHOST)
               : !strncasecmp(g_set, "hotd3", 5) ? LIST(GUN_HOTD)
                                                 : LIST(GUN);
    return LIST(BUTTONS);
#undef LIST
}

/* the defaults: the pad as an Xbox pad's (MAP_DEFAULT); a gun game's trigger on R2, as every Station app's gun */
static bool gun_set(const char *set)
{
    return !strncasecmp(set, "hotd3", 5) || !strncasecmp(set, "vcop3", 5) || !strncasecmp(set, "ghostsq", 7);
}

static void map_defaults(void)
{
    memcpy(g_map, MAP_DEFAULT, sizeof(g_map));
    if (gun_set(g_set))
        g_map[0] = 7; /* the trigger (A): R2 */
    if (!strncasecmp(g_set, "hotd3", 5))
        g_map[5] = 6; /* its Reload (the grip, LB): L2, as the other gun games reload */
}

static void buttons_save(void)
{
    if (!g_map_file[0])
        return;
    FILE *f = fopen(g_map_file, "w");
    if (!f)
        return;
    for (int k = 0; k < 8; k++)
        fprintf(f, "%d=%d\n", k, g_map[k]);
    fclose(f);
}

static void buttons_load(const char *game_path)
{
    const char *base = strrchr(game_path, '/');
    base = base ? base + 1 : game_path;
    char set[256];
    snprintf(set, sizeof(set), "%s", base);
    char *dot = strrchr(set, '.');
    if (dot)
        *dot = 0;
    snprintf(g_set, sizeof(g_set), "%s", set);
    map_defaults();
    mkdir("/data/ChihiroStation/buttons", 0755);
    snprintf(g_map_file, sizeof(g_map_file), "/data/ChihiroStation/buttons/%s.ini", set);
    FILE *f = fopen(g_map_file, "r");
    if (!f)
        return;
    int k, v;
    while (fscanf(f, "%d=%d", &k, &v) == 2)
        if (k >= 0 && k < 8 && v >= 0 && v <= PAD_NONE)
            g_map[k] = v;
    fclose(f);
}

/* The game menu's Buttons page (src/ui/menu_screen.c): the game's controls, each one's PS5 button (EMBED_PAD_BUTTONS'
 * index), kept for the game */
/* (named retro_*: the only symbols tools/build-xbased.sh keeps global, as xbased_retro_*) */
int retro_chihiro_buttons_count(void)
{
    int n = 0;
    controls(&n);
    return n;
}

const char *retro_chihiro_button_name(int index)
{
    int n = 0;
    const Control *c = controls(&n);
    return index >= 0 && index < n ? c[index].name : "";
}

int retro_chihiro_button_get(int index)
{
    int n = 0;
    const Control *c = controls(&n);
    return index >= 0 && index < n ? g_map[c[index].slot] : -1;
}

void retro_chihiro_button_set(int index, int choice)
{
    int n = 0;
    const Control *c = controls(&n);
    if (index < 0 || index >= n || choice < 0 || choice > PAD_NONE)
        return;
    g_map[c[index].slot] = choice;
    buttons_save();
}

void retro_chihiro_buttons_reset(void)
{
    map_defaults();
    buttons_save();
}

static uint8_t trigger(unsigned port, unsigned id)
{
    const int16_t a = input_state_cb(port, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_BUTTON, id);
    if (a > 0)
        return (uint8_t)(a >> 7);
    return input_state_cb(port, RETRO_DEVICE_JOYPAD, 0, id) ? 0xFF : 0;
}

/* how far the PS5 button pad (PAD_IDS' index) is down: the triggers' travel, the others all or nothing */
static uint8_t pad_value(unsigned port, int pad)
{
    if (pad < 0 || pad >= PAD_NONE)
        return 0;
    const unsigned id = PAD_IDS[pad];
    if (id == RETRO_DEVICE_ID_JOYPAD_L2 || id == RETRO_DEVICE_ID_JOYPAD_R2)
        return trigger(port, id);
    return input_state_cb(port, RETRO_DEVICE_JOYPAD, 0, id) ? 0xFF : 0;
}

static int16_t stick(unsigned port, unsigned index, unsigned id, bool flip)
{
    int v = input_state_cb(port, RETRO_DEVICE_ANALOG, index, id);
    if (flip)
        v = -v;
    return (int16_t)(v < -32768 ? -32768 : v > 32767 ? 32767 : v);
}

bool controls_gun_active(void); /* the app's (src/controls.c): Gyro aiming on for this game */

static void read_pads(void)
{
    input_poll_cb();
    int kind = NC_ARC_NONE, lever = 0;
    nc_jvs_layout(&kind, &lever);
    const bool gun_game = kind == NC_ARC_GUN;
    for (unsigned p = 0; p < 2; p++)
    {
        NcPadState s;
        memset(&s, 0, sizeof(s));
#define B(id) (input_state_cb(p, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_##id) != 0)
        s.buttons |= B(UP) ? NC_PAD_DPAD_UP : 0;
        s.buttons |= B(DOWN) ? NC_PAD_DPAD_DOWN : 0;
        s.buttons |= B(LEFT) ? NC_PAD_DPAD_LEFT : 0;
        s.buttons |= B(RIGHT) ? NC_PAD_DPAD_RIGHT : 0;
        s.buttons |= B(START) ? NC_PAD_START : 0;
        s.buttons |= B(SELECT) ? NC_PAD_BACK : 0;
        /* the pad's eight analog buttons (A, B, X, Y, black, white, LT, RT), each from the PS5 button the game's
         * Buttons page gives it (g_map) */
        for (int k = 0; k < 8; k++)
            s.analog[k] = pad_value(p, g_map[k]);
        s.lx = stick(p, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X, false);
        s.ly = stick(p, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y, true);
        s.rx = stick(p, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X, false);
        s.ry = stick(p, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_Y, true);
        if (p == 0 && gun_game)
        {
            /* a gun game: where player 1's gun points, in the left stick (y up) with the bit that says it sees the
             * screen (arcade/jvs.c). Gyro aiming (the host's light gun, controls.c): where the controller points;
             * else the left stick itself. Off the screen, the trigger is a reload. */
            if (controls_gun_active())
            {
                const bool off = input_state_cb(p, RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_IS_OFFSCREEN);
                const int16_t gx = input_state_cb(p, RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_SCREEN_X);
                const int16_t gy = input_state_cb(p, RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_SCREEN_Y);
                s.lx = off ? 0 : gx;
                s.ly = off ? 0 : (int16_t)(gy == -32768 ? 32767 : -gy);
                if (!off)
                    s.buttons |= NC_PAD_GUN_ONSCREEN;
            }
            else
                s.buttons |= NC_PAD_GUN_ONSCREEN;
            if ((s.buttons & NC_PAD_GUN_ONSCREEN) && !s.lx && !s.ly)
                s.lx = 1; /* 0,0 is also a gun's "off the screen" */
        }
        if (p == 0)
        {
            /* the cabinet's buttons: L3 Test, R3 Service (the host's: never from a stick) */
            nc_jvs_set_test(B(L3));
            nc_jvs_set_service(B(R3));
        }
#undef B
        nc_pad_set(p, &s);
    }
}

static void show_frame(void)
{
    nc_dev_nv2a_display_pickup(now_ns()); /* the vblank keeps clear of the look (app/present.c) */
    hle_disp_use_begin();
    if (g_have_frame && g_frame.gen != hle_disp_gen())
        g_have_frame = false; /* the ring was made again: its images are gone */
    HleDispFrame f;
    bool fresh = false;
    if (hle_disp_acquire(&f) && (!g_have_frame || f.slot != g_frame.slot))
    {
        fresh = true;
        /* the one shown before goes back: the host's draw of it is submitted, and the render thread's next write
         * of it comes after that on the one queue */
        if (g_have_frame)
            hle_disp_release(g_frame.slot);
        g_frame = f;
        g_have_frame = true;
        if (g_boot_ns)
        {
            say("the game's first picture, %.1f s after booting", (now_ns() - g_boot_ns) / 1e9);
            g_boot_ns = 0;
        }
    }
    hle_disp_use_end();
    if (!g_have_frame || !vk)
    {
        video_cb(NULL, g_width, g_height, 0);
        return;
    }
    if (!fresh)
    {
        /* the game hasn't finished a new picture: say so (a duplicate), so the FPS counter shows the game's own rate,
         * not the app's 60 Hz; the host keeps showing the last image */
        video_cb(NULL, g_width, g_height, 0);
        return;
    }
    if (g_frame.w != g_width || g_frame.h != g_height)
    {
        g_width = g_frame.w;
        g_height = g_frame.h;
        struct retro_game_geometry geometry = {g_width, g_height, 5120, 3840, 4.0f / 3.0f};
        environ_cb(RETRO_ENVIRONMENT_SET_GEOMETRY, &geometry);
    }
    struct retro_vulkan_image image;
    memset(&image, 0, sizeof(image));
    image.image_view = g_frame.view;
    image.image_layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    image.create_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    image.create_info.image = g_frame.img;
    image.create_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
    image.create_info.format = VK_FORMAT_R8G8B8A8_UNORM; /* (display.c) */
    image.create_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    image.create_info.subresourceRange.levelCount = 1;
    image.create_info.subresourceRange.layerCount = 1;
    vk->set_image(vk->handle, &image, 0, NULL, VK_QUEUE_FAMILY_IGNORED);
    video_cb(RETRO_HW_FRAME_BUFFER_VALID, g_width, g_height, 0);
}

static void play_sound(void)
{
    /* a frame's worth (48000 / 60 = 800) and a little over, so the ring never grows: the APU waits at its high
     * watermark instead. Taking all there was (up to 2048) queued ~200 ms at the host, which dropped it (beta16). */
    static int16_t buf[2 * 2048];
    int frames = xbased_ps5_audio_take(buf, 816);
    if (frames > 0 && audio_batch_cb)
        audio_batch_cb(buf, (size_t)frames);
}

/* The game menu (L3 + R3) and the other screens over the game stop the app's frames, but the game runs on threads of
 * its own (core_thread): it went on underneath. When no frame has been asked for in 150 ms, the game pauses as at
 * xbased's own menu (nc_kernel_set_paused: its threads and devices stop, its time stands still), and the next frame
 * asked for resumes it. */
static void menu_pause_check(void)
{
    const uint64_t last = __atomic_load_n(&g_last_run_ns, __ATOMIC_RELAXED);
    if (last && __atomic_load_n(&g_core_state, __ATOMIC_ACQUIRE) == 1 && now_ns() - last > 150000000ull &&
        !__atomic_exchange_n(&g_menu_paused, 1, __ATOMIC_ACQ_REL))
        nc_kernel_set_paused(&g_core.kernel, true);
}

/* The racers' force feedback, as xbased turns it into player 1's controller shaking (arcade/baseboard.c: OutRun 2's
 * motor board effects, the Maximum Tunes' wheel torque); sent each frame while it lasts, so a game menu over the game
 * (no frames: the host stops it) gets it back on return. */
static void rumble(void)
{
    static uint16_t was_l, was_r;
    if (!g_rumble_cb)
        return;
    uint16_t l = 0, r = 0;
    nc_pad_rumble(0, &l, &r);
    if (l || r || was_l || was_r)
    {
        g_rumble_cb(0, RETRO_RUMBLE_STRONG, l);
        g_rumble_cb(0, RETRO_RUMBLE_WEAK, r);
    }
    was_l = l;
    was_r = r;
}

void retro_run(void)
{
    __atomic_store_n(&g_last_run_ns, now_ns(), __ATOMIC_RELAXED);
    if (__atomic_exchange_n(&g_menu_paused, 0, __ATOMIC_ACQ_REL))
        nc_kernel_set_paused(&g_core.kernel, false);
    read_pads();
    show_frame();
    play_sound();
    rumble();
}

void retro_reset(void) {}

/* ---------------------------------------------------------------- savestates (the game menu's Save and Load)
 *
 * xbased writes a state to a file itself, in two steps (state/save.h), its folder holding the blobs that states share:
 * not through the host's buffer, so the host calls these instead of retro_serialize. A state loads only as the game
 * boots (nc_core_set_loadstate): the app starts again with the game, and the state's path is given here first. */


bool retro_chihiro_state_save(const char *path)
{
    if (__atomic_load_n(&g_core_state, __ATOMIC_ACQUIRE) != 1)
    {
        say("save state: the game isn't running");
        return false;
    }
    const uint64_t t0 = now_ns();
    const char *err = nc_state_save_begin(path);
    if (!err)
        err = nc_state_save_finish();
    if (err)
    {
        say("save state %s: %s", path, err);
        return false;
    }
    nc_cache_gc(path);
    say("saved state %s in %.0f ms", path, (now_ns() - t0) / 1e6);
    return true;
}

/* NULL when the state at path can load into this game, else why not */
const char *retro_chihiro_state_compat(const char *path)
{
    if (__atomic_load_n(&g_core_state, __ATOMIC_ACQUIRE) != 1)
        return "the game isn't running";
    return nc_state_compat(path);
}

/* Settings > Graphics > Internal resolution (host.c, before the game loads): xbased's render scale, 1-4 (its render
 * targets at that many times the game's size, read as the GPU device is made at boot) */
void retro_chihiro_render_scale(int scale)
{
    nc_hle_set_render_scale(scale);
    say("render scale %dx", scale);
}

/* Settings > Free play (host.c, before the game loads): off, a credit takes a coin (the touchpad) as on a cabinet */
void retro_chihiro_free_play(bool on)
{
    nc_arcade_want_free_play(on);
}

/* the app's loading bar (main.c): true from the boot until the game's first picture */
bool retro_chihiro_booting(void)
{
    return __atomic_load_n(&g_boot_ns, __ATOMIC_RELAXED) != 0 && __atomic_load_n(&g_core_state, __ATOMIC_ACQUIRE) >= 0;
}

/* before retro_load_game: the state the game boots into */
void retro_chihiro_state_at_boot(const char *path)
{
    snprintf(g_boot_state, sizeof(g_boot_state), "%s", path ? path : "");
}

size_t retro_serialize_size(void) { return 0; }
bool retro_serialize(void *data, size_t size)
{
    (void)data, (void)size;
    return false;
}
bool retro_unserialize(const void *data, size_t size)
{
    (void)data, (void)size;
    return false;
}

void *retro_get_memory_data(unsigned id)
{
    (void)id;
    return NULL;
}
size_t retro_get_memory_size(unsigned id)
{
    (void)id;
    return 0;
}

void retro_cheat_reset(void) {}
void retro_cheat_set(unsigned index, bool enabled, const char *code)
{
    (void)index, (void)enabled, (void)code;
}

unsigned retro_get_region(void) { return RETRO_REGION_NTSC; }
