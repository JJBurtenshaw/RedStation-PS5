/*
 * ChihiroStation: what xbased's core asks of the parts left out of the PS5's build (tools/build-xbased.sh): the
 * network (libslirp, the NIC), disc drives (GDOX), the Communicator's microphone (SDL) and librashader's shader
 * presets. Each answers as xbased does when the part isn't there.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "native/dev/dev.h"
#include "native/dev/usb.h"
#include "native/net/net.h"
#include "native/state/sections.h"
#include "native/core/gdox_image.h"
#include "hw/xbox/hle/vk/slang.h"

#include <stdio.h>

/* no network: the console's NIC isn't there (a Chihiro's media board network play stays off) */
bool nc_net_option(const char *arg)
{
    (void)arg;
    return false;
}
NcNetMode nc_net_mode(void) { return NC_NET_OFF; }
void nc_net_start(void) {}
void nc_dev_nvnet_init(struct NcVm *vm) { (void)vm; }
void nc_dev_nvnet_phy_init(void) {}
uint32_t nc_dev_nvnet_link_state(void) { return 0; }
bool nc_nic_state_save(NcBuf *b)
{
    (void)b;
    return true;
}
bool nc_nic_state_load(NcRd *r, unsigned v)
{
    (void)r, (void)v;
    return true;
}
void nc_nic_state_absent(void) {}

/* no disc drives: every descriptor is a file's */
bool nc_gdox_attach(int fd)
{
    (void)fd;
    return false;
}
void nc_gdox_detach(int fd) { (void)fd; }
bool nc_gdox_is(int fd)
{
    (void)fd;
    return false;
}
bool nc_gdox_read(int fd, void *buf, size_t len, uint64_t off)
{
    (void)fd, (void)buf, (void)len, (void)off;
    return false;
}
uint64_t nc_gdox_size(int fd)
{
    (void)fd;
    return 0;
}

/* no Communicator */
NcUsbDev *nc_comm_new(void) { return NULL; }

/* no librashader presets */
bool hle_slang_ready(char *why, size_t n)
{
    snprintf(why, n, "no shader presets on the PS5");
    return false;
}
HleSlang *hle_slang_new(const char *path, char *why, size_t n)
{
    (void)path;
    snprintf(why, n, "no shader presets on the PS5");
    return NULL;
}
bool hle_slang_frame(HleSlang *s, VkCommandBuffer cb, uint64_t frame, const HleSlangImg *in, const HleSlangImg *out,
                     const float vp[4], uint32_t sub, uint32_t nsub, float fps)
{
    (void)s, (void)cb, (void)frame, (void)in, (void)out, (void)vp, (void)sub, (void)nsub, (void)fps;
    return false;
}
void hle_slang_free(HleSlang *s) { (void)s; }
