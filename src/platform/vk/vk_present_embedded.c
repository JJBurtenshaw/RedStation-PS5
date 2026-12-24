/*
 * The screen of a Station inside another app (STATION_EMBEDDED, src/embed.h): vk_present.c's calls, on the host's
 * Vulkan screen instead of a display of the Station's own. The interface is drawn by the GPU as in vk_present.c
 * (vk_ui.inc, the same list of textured triangles), recorded into the host's frame through embed_present; the CPU
 * canvas goes through embed_present_rgba when the GPU interface can't start. There is no game picture here: a game
 * runs in the host, after the Station has handed it over.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"

#include "../../SwanStationPS5.h" /* the profile: STATION_EMBEDDED */
#include "vk_present.h"
#include "vk_present_hw.h"

#if defined(SwanStationPS5_VULKAN) && defined(STATION_EMBEDDED)

#include "../../embed.h"
#include "shaders_ui_spv.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#define FRAMES 4 /* at least the host's frames in flight */

#define VK_FUNCS(X)                                                                                                    \
    X(vkFreeDescriptorSets) X(vkDestroyImageView) X(vkDestroyImage) X(vkFreeMemory) X(vkDeviceWaitIdle)              \
    X(vkCreateBuffer) X(vkGetBufferMemoryRequirements) X(vkBindBufferMemory) X(vkMapMemory) X(vkCreateImage)          \
    X(vkGetImageMemoryRequirements) X(vkBindImageMemory) X(vkCreateImageView) X(vkAllocateDescriptorSets)             \
    X(vkAllocateCommandBuffers) X(vkBeginCommandBuffer) X(vkCmdPipelineBarrier) X(vkCmdCopyBufferToImage)             \
    X(vkCmdBlitImage) X(vkEndCommandBuffer) X(vkQueueSubmit) X(vkQueueWaitIdle) X(vkFreeCommandBuffers)               \
    X(vkDestroyBuffer) X(vkUpdateDescriptorSets) X(vkDestroyPipeline) X(vkDestroyPipelineLayout) X(vkDestroySampler) \
    X(vkDestroyDescriptorPool) X(vkCreatePipelineLayout) X(vkCreateShaderModule) X(vkCreateGraphicsPipelines)         \
    X(vkDestroyShaderModule) X(vkCreateSampler) X(vkCreateDescriptorPool) X(vkCmdBindPipeline)                        \
    X(vkCmdBindVertexBuffers) X(vkCmdPushConstants) X(vkCmdSetScissor) X(vkCmdBindDescriptorSets) X(vkCmdDraw)        \
    X(vkCreateDescriptorSetLayout) X(vkDestroyDescriptorSetLayout) X(vkCreateCommandPool) X(vkDestroyCommandPool)    \
    X(vkCmdSetViewport) X(vkCmdClearAttachments) X(vkAllocateMemory)

#define DECLARE(name) static PFN_##name name;
VK_FUNCS(DECLARE)
static PFN_vkGetPhysicalDeviceMemoryProperties vkGetPhysicalDeviceMemoryProperties;
static PFN_vkGetDeviceProcAddr vkGetDeviceProcAddr;

static struct
{
    bool open;
    VkInstance instance;
    VkPhysicalDevice gpu;
    VkDevice device;
    VkQueue queue;
    uint32_t family;
    VkFormat format;
    VkExtent2D extent;
    int frames;
    VkSwapchainKHR swapchain; /* vk_ui.inc asks whether the screen is up: a non-null stand-in once open */
    VkRenderPass pass;        /* none: the host draws with dynamic rendering */
    VkDescriptorSetLayout set_layout;
    VkCommandPool commands;
    int cw, ch; /* the canvas, the interface's coordinates */
    char description[160];
} V;

#define CHECK(call, what)                                                                                              \
    do                                                                                                                 \
    {                                                                                                                  \
        VkResult r_ = (call);                                                                                          \
        if (r_ != VK_SUCCESS)                                                                                          \
        {                                                                                                              \
            snprintf(error, size, "%s failed (%d)", what, (int)r_);                                                    \
            return false;                                                                                              \
        }                                                                                                              \
    } while (0)

static bool allocate(VkMemoryRequirements req, VkMemoryPropertyFlags want, VkDeviceMemory *out)
{
    VkPhysicalDeviceMemoryProperties m;
    vkGetPhysicalDeviceMemoryProperties(V.gpu, &m);
    for (uint32_t i = 0; i < m.memoryTypeCount; ++i)
        if ((req.memoryTypeBits & (1u << i)) && (m.memoryTypes[i].propertyFlags & want) == want)
        {
            VkMemoryAllocateInfo info = {VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
            info.allocationSize = req.size;
            info.memoryTypeIndex = i;
            return vkAllocateMemory(V.device, &info, NULL, out) == VK_SUCCESS;
        }
    return false;
}

/* the host's dynamic rendering, for vk_ui.inc's pipelines */
static VkPipelineRenderingCreateInfo ui_rendering = {VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
#define VKP_UI_PIPELINE_PNEXT (&ui_rendering)

#include "vk_ui.inc"

/* ---------------------------------------------------------------- the screen */

bool vkp_open(int canvas_w, int canvas_h, char *error, size_t size)
{
    if (V.open)
        return true;
    EmbedScreen s;
    memset(&s, 0, sizeof(s));
    if (!embed_screen(&s) || !s.device || !s.get_instance_proc_addr)
    {
        snprintf(error, size, "the host's screen is not open");
        return false;
    }
    V.instance = (VkInstance)s.instance;
    V.gpu = (VkPhysicalDevice)s.gpu;
    V.device = (VkDevice)s.device;
    V.queue = (VkQueue)s.queue;
    V.family = s.family;
    V.format = (VkFormat)s.format;
    V.extent.width = (uint32_t)s.width;
    V.extent.height = (uint32_t)s.height;
    V.frames = s.frames;
    if (V.frames > FRAMES)
    {
        snprintf(error, size, "the host has %d frames in flight (at most %d)", V.frames, FRAMES);
        return false;
    }
    V.cw = canvas_w;
    V.ch = canvas_h;
    PFN_vkGetInstanceProcAddr gipa = (PFN_vkGetInstanceProcAddr)s.get_instance_proc_addr;
    vkGetPhysicalDeviceMemoryProperties =
        (PFN_vkGetPhysicalDeviceMemoryProperties)gipa(V.instance, "vkGetPhysicalDeviceMemoryProperties");
    vkGetDeviceProcAddr = (PFN_vkGetDeviceProcAddr)gipa(V.instance, "vkGetDeviceProcAddr");
    if (!vkGetPhysicalDeviceMemoryProperties || !vkGetDeviceProcAddr)
    {
        snprintf(error, size, "Vulkan's instance functions are missing");
        return false;
    }
#define LOAD(name)                                                                                                     \
    name = (PFN_##name)vkGetDeviceProcAddr(V.device, #name);                                                           \
    if (!name)                                                                                                         \
    {                                                                                                                  \
        snprintf(error, size, "%s is missing", #name);                                                                 \
        return false;                                                                                                  \
    }
    VK_FUNCS(LOAD)
#undef LOAD

    VkDescriptorSetLayoutBinding binding = {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1,
                                            VK_SHADER_STAGE_FRAGMENT_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo dl = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dl.bindingCount = 1;
    dl.pBindings = &binding;
    CHECK(vkCreateDescriptorSetLayout(V.device, &dl, NULL, &V.set_layout), "descriptor set layout");
    VkCommandPoolCreateInfo cp = {VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cp.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    cp.queueFamilyIndex = V.family;
    CHECK(vkCreateCommandPool(V.device, &cp, NULL, &V.commands), "command pool");
    ui_rendering.colorAttachmentCount = 1;
    ui_rendering.pColorAttachmentFormats = &V.format;
    V.swapchain = (VkSwapchainKHR)(uintptr_t)1; /* never used as a handle */
    snprintf(V.description, sizeof(V.description), "%s (Supermodel's screen)", embed_describe());
    V.open = true;
    SwanStationPS5_log("screen: the host's, %ux%u, format %d, %d frames in flight", V.extent.width, V.extent.height,
                       (int)V.format, V.frames);
    return true;
}

void vkp_close(void)
{
    if (!V.open)
        return;
    vkDeviceWaitIdle(V.device);
    ui_destroy();
    if (V.commands)
        vkDestroyCommandPool(V.device, V.commands, NULL);
    if (V.set_layout)
        vkDestroyDescriptorSetLayout(V.device, V.set_layout, NULL);
    V.commands = VK_NULL_HANDLE;
    V.set_layout = VK_NULL_HANDLE;
    V.swapchain = VK_NULL_HANDLE;
    V.open = false;
}

const char *vkp_describe(void)
{
    return V.open ? V.description : "closed";
}

bool vkp_begin_frame(void)
{
    return V.open;
}

static void draw_ui(void *command_buffer, int phase, int slot, void *user)
{
    (void)user;
    VkCommandBuffer cb = (VkCommandBuffer)command_buffer;
    if (slot < 0 || slot >= FRAMES)
        return;
    if (phase == 0)
    {
        ui_prepare(slot);
        return;
    }
    VkViewport viewport = {0, 0, (float)V.extent.width, (float)V.extent.height, 0, 1};
    vkCmdSetViewport(cb, 0, 1, &viewport);
    VkRect2D full = {{0, 0}, V.extent};
    vkCmdSetScissor(cb, 0, 1, &full);
    if (U.clear[0] > 0 || U.clear[1] > 0 || U.clear[2] > 0)
    {
        VkClearAttachment clear = {VK_IMAGE_ASPECT_COLOR_BIT, 0};
        memcpy(clear.clearValue.color.float32, U.clear, sizeof(U.clear));
        VkClearRect rect = {full, 0, 1};
        vkCmdClearAttachments(cb, 1, &clear, 1, &rect);
    }
    ui_record(cb, slot, 0, U.nbatches);
}

void vkp_present_ui(void)
{
    if (!V.open)
        return;
    embed_present(draw_ui, NULL);
    ++U.stamp;
    ui_collect(false);
}

void vkp_present(const uint32_t *pixels, size_t pitch_bytes)
{
    if (V.open && pixels)
        embed_present_rgba(pixels, V.cw, V.ch, (int)(pitch_bytes / 4));
}

double vkp_display_hz(void)
{
    return embed_display_hz();
}

int vkp_screen_height(void)
{
    return 0;
}

bool vkp_set_mode(int width, int height, char *error, size_t size)
{
    (void)width, (void)height;
    snprintf(error, size, "the screen is Supermodel's");
    return false;
}

/* ---------------------------------------------------------------- no PS VR2 headset here (RedStation's 3D shelf) */

bool vkp_ui_stereo(void) { return false; }

/* ---------------------------------------------------------------- no game picture here */

bool vkp_game_image_ready(void) { return false; }
void vkp_prepare_game(int shader, bool fsr) { (void)shader, (void)fsr; }
void vkp_set_colour(float brightness, float saturation, float warmth, float sharpen)
{
    (void)brightness, (void)saturation, (void)warmth, (void)sharpen;
}
void vkp_set_game_nearest(bool nearest) { (void)nearest; }
void vkp_set_framegen(int generated, double core_hz, double speed, bool nominal)
{
    (void)generated, (void)core_hz, (void)speed, (void)nominal;
}
void vkp_set_fsr(bool on) { (void)on; }
int vkp_framegen_times(void) { return 0; }
double vkp_framegen_hz(void) { return 0; }
void vkp_frame_repeated(void) {}
void vkp_want_high_refresh(bool on) { (void)on; }
void vkp_want_size(int width, int height) { (void)width, (void)height; }
void vkp_show_game(float x, float y, float w, float h, float crop, int shader, int tex_w, int tex_h, int lines)
{
    (void)x, (void)y, (void)w, (void)h, (void)crop, (void)shader, (void)tex_w, (void)tex_h, (void)lines;
}
bool vkp_present_stats(double *median_ms, double *min_ms, int *count, unsigned *window)
{
    (void)median_ms, (void)min_ms, (void)count, (void)window;
    return false;
}

void vkp_hw_context(VkInstance *instance, VkPhysicalDevice *gpu, VkSurfaceKHR *surface,
                    PFN_vkGetInstanceProcAddr *get_instance_proc_addr)
{
    *instance = V.instance;
    *gpu = V.gpu;
    *surface = VK_NULL_HANDLE;
    *get_instance_proc_addr = NULL;
}
void vkp_hw_device(VkDevice *device, VkQueue *queue, uint32_t *family, PFN_vkGetDeviceProcAddr *get_device_proc_addr)
{
    *device = V.device;
    *queue = V.queue;
    *family = V.family;
    *get_device_proc_addr = vkGetDeviceProcAddr;
}
bool vkp_adopt_device(VkDevice device, VkQueue queue, uint32_t family, char *error, size_t size)
{
    (void)device, (void)queue, (void)family;
    snprintf(error, size, "no core renders here");
    return false;
}
void vkp_set_game_image(VkImage image, VkImageView view, VkImageLayout layout) { (void)image, (void)view, (void)layout; }
bool vkp_ui_game_texture(int id) { (void)id; return false; }
bool vkp_capture_game(uint8_t *rgba, int w, int h, int src_w, int src_h)
{
    (void)rgba, (void)w, (void)h, (void)src_w, (void)src_h;
    return false;
}
bool vkp_capture_begin(int w, int h, int src_w, int src_h)
{
    (void)w, (void)h, (void)src_w, (void)src_h;
    return false;
}
int vkp_capture_poll(uint8_t *rgba, int w, int h, bool wait)
{
    (void)rgba, (void)w, (void)h, (void)wait;
    return -1;
}
uint32_t vkp_sync_index(void) { return 0; }
uint32_t vkp_sync_index_mask(void) { return 1; }
void vkp_wait_sync_index(void) {}

#endif
