/*
 * StereoStation: the two C library functions MAME's subset uses that the app's PS5 libraries don't have, linked into
 * MAME's archive (tools/build-mame.sh) and kept local to it. Neither is used by the four games.
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <errno.h>
#include <stdio.h>

/* asio's network interface names (MAME's networking): none */
char *if_indextoname(unsigned int index, char *name)
{
    (void)index;
    (void)name;
    errno = ENXIO;
    return NULL;
}

/* a temporary file (libjpeg's backing store, Lua's io.tmpfile): none */
FILE *tmpfile(void)
{
    errno = ENOSYS;
    return NULL;
}
