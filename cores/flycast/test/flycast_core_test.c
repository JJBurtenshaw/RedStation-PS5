/*
 * NaomiStation - a PC test of the Flycast archive tools/build-flycast.sh makes (tools/test-flycast.sh builds and runs
 * it): a Naomi game loaded through fc_retro_*, rendered through Vulkan as the app's host (src/core/host.c) has the
 * core do it (the core makes its own device through the negotiation interface and hands over a finished image each
 * frame), its frames run, pictures of the screen written along the way, a save state written and read back.
 *
 *   flycast-core-test <game.zip> <system folder> [frames] [picture every N frames]
 *
 * The system folder holds dc/naomi.zip (and dc/naomi2.zip, dc/awbios.zip), as the app's BIOS folder does. Pictures
 * go to frame-<n>.ppm in the current folder. On a PC without a GPU, Mesa's lavapipe (mesa-vulkan-drivers) draws.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "libretro.h"
#include "libretro_vulkan.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void fc_retro_set_environment(retro_environment_t);
void fc_retro_set_video_refresh(retro_video_refresh_t);
void fc_retro_set_audio_sample(retro_audio_sample_t);
void fc_retro_set_audio_sample_batch(retro_audio_sample_batch_t);
void fc_retro_set_input_poll(retro_input_poll_t);
void fc_retro_set_input_state(retro_input_state_t);
void fc_retro_init(void);
void fc_retro_deinit(void);
bool fc_retro_load_game(const struct retro_game_info *);
void fc_retro_unload_game(void);
void fc_retro_get_system_av_info(struct retro_system_av_info *);
void fc_retro_get_system_info(struct retro_system_info *);
void fc_retro_set_controller_port_device(unsigned, unsigned);
void fc_retro_run(void);
size_t fc_retro_serialize_size(void);
bool fc_retro_serialize(void *, size_t);
bool fc_retro_unserialize(const void *, size_t);
void *fc_retro_get_memory_data(unsigned);
size_t fc_retro_get_memory_size(unsigned);

static const char *sysdir = ".", *savedir = ".";
static unsigned frames, hw_frames, dupes, fw, fh;
static size_t samples;
static bool quiet_log;

/* ---------------------------------------------------------------- Vulkan, as the host does it */

static struct retro_hw_render_callback hw;
static const struct retro_hw_render_context_negotiation_interface_vulkan *negotiation;
static struct retro_hw_render_interface_vulkan hw_interface;
static VkInstance instance;
static VkPhysicalDevice gpu;
static struct retro_vulkan_context vk;
static struct
{
    VkImage image;
    VkImageLayout layout;
    VkFormat format;
    uint32_t width, height;
} shown;

static void hw_set_image(void *handle, const struct retro_vulkan_image *image, uint32_t n, const VkSemaphore *s,
                         uint32_t family)
{
    (void)handle, (void)n, (void)s, (void)family;
    shown.image = image ? image->create_info.image : VK_NULL_HANDLE;
    shown.layout = image ? image->image_layout : VK_IMAGE_LAYOUT_UNDEFINED;
    shown.format = image ? image->create_info.format : VK_FORMAT_UNDEFINED;
}
static uint32_t hw_get_sync_index(void *handle) { (void)handle; return 0; }
static uint32_t hw_get_sync_index_mask(void *handle) { (void)handle; return 1; }
static void hw_wait_sync_index(void *handle) { (void)handle; vkQueueWaitIdle(vk.queue); }
static void hw_set_command_buffers(void *handle, uint32_t n, const VkCommandBuffer *c) { (void)handle, (void)n, (void)c; }
static void hw_noop(void *handle) { (void)handle; }
static void hw_set_signal_semaphore(void *handle, VkSemaphore s) { (void)handle, (void)s; }

static bool vk_start(void)
{
    VkApplicationInfo app = {VK_STRUCTURE_TYPE_APPLICATION_INFO, NULL, "flycast-core-test", 1, "NaomiStation", 1,
                             VK_API_VERSION_1_1};
    if (negotiation && negotiation->get_application_info && negotiation->get_application_info())
        app.apiVersion = negotiation->get_application_info()->apiVersion > app.apiVersion
                             ? negotiation->get_application_info()->apiVersion
                             : app.apiVersion;
    VkInstanceCreateInfo ici = {VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, NULL, 0, &app, 0, NULL, 0, NULL};
    if (vkCreateInstance(&ici, NULL, &instance) != VK_SUCCESS)
    {
        printf("FAIL: no Vulkan instance (install mesa-vulkan-drivers for lavapipe)\n");
        return false;
    }
    uint32_t count = 1;
    vkEnumeratePhysicalDevices(instance, &count, &gpu);
    if (!count)
    {
        printf("FAIL: no Vulkan device\n");
        return false;
    }
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(gpu, &props);
    printf("Vulkan device: %s\n", props.deviceName);
    if (!negotiation || !negotiation->create_device ||
        !negotiation->create_device(&vk, instance, gpu, VK_NULL_HANDLE, vkGetInstanceProcAddr, NULL, 0, NULL, 0, NULL))
    {
        printf("FAIL: the core could not create its Vulkan device\n");
        return false;
    }
    hw_interface = (struct retro_hw_render_interface_vulkan){
        .interface_type = RETRO_HW_RENDER_INTERFACE_VULKAN,
        .interface_version = RETRO_HW_RENDER_INTERFACE_VULKAN_VERSION,
        .instance = instance,
        .gpu = vk.gpu ? vk.gpu : gpu,
        .device = vk.device,
        .get_device_proc_addr = vkGetDeviceProcAddr,
        .get_instance_proc_addr = vkGetInstanceProcAddr,
        .queue = vk.queue,
        .queue_index = vk.queue_family_index,
        .set_image = hw_set_image,
        .get_sync_index = hw_get_sync_index,
        .get_sync_index_mask = hw_get_sync_index_mask,
        .set_command_buffers = hw_set_command_buffers,
        .wait_sync_index = hw_wait_sync_index,
        .lock_queue = hw_noop,
        .unlock_queue = hw_noop,
        .set_signal_semaphore = hw_set_signal_semaphore,
    };
    if (hw.context_reset)
        hw.context_reset();
    return true;
}

static uint32_t memory_type(uint32_t bits, VkMemoryPropertyFlags want)
{
    VkPhysicalDeviceMemoryProperties mp;
    vkGetPhysicalDeviceMemoryProperties(hw_interface.gpu, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; ++i)
        if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & want) == want)
            return i;
    return 0;
}

/* The image the core last showed, read back and written as a PPM; false when it is black */
static bool write_picture(const char *path)
{
    if (!shown.image || !fw || !fh)
    {
        printf("  %s: no image shown yet\n", path);
        return false;
    }
    vkDeviceWaitIdle(vk.device);
    const uint32_t w = fw, h = fh;
    VkBuffer buffer;
    VkDeviceMemory memory;
    VkBufferCreateInfo bci = {VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, NULL, 0, (VkDeviceSize)w * h * 4,
                              VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_SHARING_MODE_EXCLUSIVE, 0, NULL};
    vkCreateBuffer(vk.device, &bci, NULL, &buffer);
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(vk.device, buffer, &req);
    VkMemoryAllocateInfo mai = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, NULL, req.size,
                                memory_type(req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                                                    VK_MEMORY_PROPERTY_HOST_COHERENT_BIT)};
    vkAllocateMemory(vk.device, &mai, NULL, &memory);
    vkBindBufferMemory(vk.device, buffer, memory, 0);

    VkCommandPool pool;
    VkCommandPoolCreateInfo pci = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, NULL, 0, vk.queue_family_index};
    vkCreateCommandPool(vk.device, &pci, NULL, &pool);
    VkCommandBuffer cmd;
    VkCommandBufferAllocateInfo cai = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, NULL, pool,
                                       VK_COMMAND_BUFFER_LEVEL_PRIMARY, 1};
    vkAllocateCommandBuffers(vk.device, &cai, &cmd);
    VkCommandBufferBeginInfo begin = {VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, NULL,
                                      VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT, NULL};
    vkBeginCommandBuffer(cmd, &begin);
    VkImageMemoryBarrier to = {VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, NULL, VK_ACCESS_MEMORY_WRITE_BIT,
                               VK_ACCESS_TRANSFER_READ_BIT, shown.layout, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                               VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED, shown.image,
                               {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL,
                         1, &to);
    VkBufferImageCopy copy = {0, 0, 0, {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, {0, 0, 0}, {w, h, 1}};
    vkCmdCopyImageToBuffer(cmd, shown.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buffer, 1, &copy);
    VkImageMemoryBarrier back = to;
    back.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    back.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    back.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    back.newLayout = shown.layout;
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, NULL, 0, NULL,
                         1, &back);
    vkEndCommandBuffer(cmd);
    VkSubmitInfo submit = {VK_STRUCTURE_TYPE_SUBMIT_INFO, NULL, 0, NULL, NULL, 1, &cmd, 0, NULL};
    vkQueueSubmit(vk.queue, 1, &submit, VK_NULL_HANDLE);
    vkQueueWaitIdle(vk.queue);

    const uint8_t *px;
    vkMapMemory(vk.device, memory, 0, VK_WHOLE_SIZE, 0, (void **)&px);
    const bool bgra = shown.format == VK_FORMAT_B8G8R8A8_UNORM || shown.format == VK_FORMAT_B8G8R8A8_SRGB;
    FILE *f = fopen(path, "wb");
    fprintf(f, "P6\n%u %u\n255\n", w, h);
    unsigned long lit = 0;
    for (uint32_t i = 0; i < w * h; ++i)
    {
        const uint8_t rgb[3] = {px[i * 4 + (bgra ? 2 : 0)], px[i * 4 + 1], px[i * 4 + (bgra ? 0 : 2)]};
        lit += rgb[0] + rgb[1] + rgb[2] > 48;
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    vkUnmapMemory(vk.device, memory);
    vkDestroyCommandPool(vk.device, pool, NULL);
    vkDestroyBuffer(vk.device, buffer, NULL);
    vkFreeMemory(vk.device, memory, NULL);
    printf("  %s: %ux%u (format %d), %.1f%% of it lit\n", path, w, h, shown.format, 100.0 * lit / (w * h));
    return lit > (unsigned long)w * h / 100;
}

/* ---------------------------------------------------------------- the frontend's callbacks */

static void lg(enum retro_log_level l, const char *fmt, ...)
{
    if (quiet_log && l < RETRO_LOG_WARN)
        return;
    va_list a;
    va_start(a, fmt);
    printf("  core[%d]: ", l);
    vprintf(fmt, a);
    va_end(a);
}

/* The options the app will set (Flycast's defaults otherwise) */
static const char *option(const char *key)
{
    static const struct
    {
        const char *key, *value;
    } set[] = {
        {"reicast_internal_resolution", "640x480"},
        {"reicast_threaded_rendering", "enabled"},
        {"reicast_enable_purupuru", "disabled"},
        {"reicast_allow_service_buttons", "enabled"},
        {"reicast_vblank_pacing", "enabled"},
    };
    for (size_t i = 0; i < sizeof(set) / sizeof(set[0]); ++i)
        if (!strcmp(key, set[i].key))
            return set[i].value;
    return NULL;
}

static bool env(unsigned cmd, void *data)
{
    switch (cmd)
    {
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        ((struct retro_log_callback *)data)->log = lg;
        return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
        *(const char **)data = sysdir;
        return true;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *(const char **)data = savedir;
        return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE:
    {
        struct retro_variable *v = data;
        v->value = option(v->key);
        return v->value != NULL;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        *(bool *)data = false;
        return true;
    case RETRO_ENVIRONMENT_SET_MESSAGE:
        printf("  message: %s\n", ((struct retro_message *)data)->msg);
        return true;
    case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER:
        *(unsigned *)data = RETRO_HW_CONTEXT_VULKAN;
        return true;
    case RETRO_ENVIRONMENT_SET_HW_RENDER:
    {
        struct retro_hw_render_callback *cb = data;
        if (cb->context_type != RETRO_HW_CONTEXT_VULKAN)
            return false;
        hw = *cb;
        return true;
    }
    case RETRO_ENVIRONMENT_SET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE:
        negotiation = data;
        return true;
    case RETRO_ENVIRONMENT_GET_HW_RENDER_INTERFACE:
        *(const struct retro_hw_render_interface **)data = (const struct retro_hw_render_interface *)&hw_interface;
        return true;
    case RETRO_ENVIRONMENT_GET_JIT_CAPABLE:
        *(bool *)data = true;
        return true;
    case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS:
        return true;
    case RETRO_ENVIRONMENT_SET_GEOMETRY:
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO:
    case RETRO_ENVIRONMENT_SET_ROTATION:
        return true;
    default:
        return false;
    }
}

static void video(const void *d, unsigned w, unsigned h, size_t pitch)
{
    (void)pitch;
    ++frames;
    if (!d)
    {
        ++dupes;
        return;
    }
    fw = w, fh = h;
    if (d == RETRO_HW_FRAME_BUFFER_VALID)
        ++hw_frames;
}
static void sample(int16_t l, int16_t r) { (void)l, (void)r; ++samples; }
static size_t batch(const int16_t *d, size_t n) { (void)d; samples += n; return n; }
static void poll(void) {}
static unsigned frame_now;
/* After 20 s, a coin; from 30 s, Start pressed every 2 s, as a player would, so the game leaves its title screen */
static int16_t state(unsigned port, unsigned dev, unsigned idx, unsigned id)
{
    /* a racing game's pedal (R2's analog side): pressed now and then, as Start is, to get through its menus */
    if (port == 0 && dev == RETRO_DEVICE_ANALOG && idx == RETRO_DEVICE_INDEX_ANALOG_BUTTON && id == RETRO_DEVICE_ID_JOYPAD_R2)
        return frame_now >= 1800 && frame_now % 240 >= 60 && frame_now % 240 < 72 ? 0x7fff : 0;
    if (port != 0 || dev != RETRO_DEVICE_JOYPAD)
        return 0;
    const bool coin = frame_now >= 1200 && frame_now < 1206, start = frame_now >= 1800 && frame_now % 120 < 6;
    if (id == RETRO_DEVICE_ID_JOYPAD_MASK)
        return (int16_t)((coin ? 1 << RETRO_DEVICE_ID_JOYPAD_SELECT : 0) | (start ? 1 << RETRO_DEVICE_ID_JOYPAD_START : 0));
    return (id == RETRO_DEVICE_ID_JOYPAD_SELECT && coin) || (id == RETRO_DEVICE_ID_JOYPAD_START && start);
}

static double now(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
    if (argc < 3)
    {
        printf("usage: %s <game.zip> <system folder> [frames] [picture every N frames]\n", argv[0]);
        return 2;
    }
    const char *game = argv[1];
    sysdir = argv[2];
    const unsigned total = argc > 3 ? (unsigned)atoi(argv[3]) : 1800, every = argc > 4 ? (unsigned)atoi(argv[4]) : 600;
    quiet_log = getenv("FLYCAST_VERBOSE") == NULL;

    struct retro_system_info si;
    fc_retro_get_system_info(&si);
    printf("core %s %s, need_fullpath %d, exts %s\n", si.library_name, si.library_version, si.need_fullpath,
           si.valid_extensions);
    fc_retro_set_environment(env);
    fc_retro_set_video_refresh(video);
    fc_retro_set_audio_sample(sample);
    fc_retro_set_audio_sample_batch(batch);
    fc_retro_set_input_poll(poll);
    fc_retro_set_input_state(state);
    fc_retro_init();
    struct retro_game_info gi = {game, NULL, 0, NULL};
    if (!fc_retro_load_game(&gi))
    {
        printf("FAIL: load\n");
        return 1;
    }
    if (!hw.context_reset || !vk_start())
    {
        printf("FAIL: no Vulkan renderer\n");
        return 1;
    }
    fc_retro_set_controller_port_device(0, RETRO_DEVICE_JOYPAD);
    struct retro_system_av_info av;
    fc_retro_get_system_av_info(&av);
    printf("av: %ux%u (max %ux%u, aspect %.3f) %.3f fps %.0f Hz\n", av.geometry.base_width, av.geometry.base_height,
           av.geometry.max_width, av.geometry.max_height, av.geometry.aspect_ratio, av.timing.fps,
           av.timing.sample_rate);

    const double start = now();
    bool picture = false;
    for (frame_now = 1; frame_now <= total; ++frame_now)
    {
        fc_retro_run();
        if (frame_now % every == 0 || frame_now == total)
        {
            char path[64];
            snprintf(path, sizeof(path), "frame-%05u.ppm", frame_now);
            printf("frame %u, %.1f s in, %.0f fps\n", frame_now, now() - start, frame_now / (now() - start));
            picture = write_picture(path) || picture;
        }
    }
    const double took = now() - start;
    printf("frames %u (%u drawn by the GPU, %u repeated) in %.1f s: %.0f fps, last %ux%u, audio %zu (%.0f per "
           "frame)\n",
           frames, hw_frames, dupes, took, total / took, fw, fh, samples, samples / (double)total);

    size_t ss = fc_retro_serialize_size();
    void *st = malloc(ss);
    bool ok = ss && fc_retro_serialize(st, ss) && fc_retro_unserialize(st, ss);
    printf("state %zu bytes: %s\n", ss, ok ? "saved and restored" : "FAIL");
    for (unsigned i = 0; i < 10; ++i)
        fc_retro_run();
    printf("save RAM %zu bytes\n", fc_retro_get_memory_size(RETRO_MEMORY_SAVE_RAM));
    fc_retro_unload_game();
    fc_retro_deinit();
    /* (with Vblank Pacing a frame the game didn't draw is repeated: a 30 fps game draws half of them, a loading
     * screen fewer) */
    const bool pass = frames >= total && hw_frames > total / 10 && samples > total * 500 && ok && picture;
    printf("%s\n", pass ? "PASS" : "FAIL");
    return pass ? 0 : 1;
}
