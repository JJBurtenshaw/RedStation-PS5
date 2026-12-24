/*
 * ChihiroStation: the console memory test of xbased's needs (cores/xbased/probe/xbased_probe.c), run once inside the
 * app itself, whose memory comes from a big app's budget rather than a payload's: its report in
 * /data/ChihiroStation/xbased-probe-app.log. Only while xbased's core is being ported (docs/CHIHIRO.md).
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "../SwanStationPS5.h"
#if defined(STATION_CHIHIRO) && defined(__PROSPERO__)
#define XBASED_PROBE_IN_APP 1
#include "../../cores/xbased/probe/xbased_probe.c"
#endif
