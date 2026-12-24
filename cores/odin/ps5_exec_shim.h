/*
 * OdinStation - executable memory for Odin's code generation on the PS5 (tools/build-odin.sh puts this in front of
 * Odin's machine/core/host_code.cpp only, with -include).
 *
 * Odin asks mmap for read-write-execute memory at addresses near its own code (HostCode's take_near). The PS5 refuses
 * execute at map time; its executable memory comes from the platform layer (ps5platform/exec.h), which places a
 * region within +/-2 GiB of an anchor itself. So here: a request at an address is refused at once, which sends
 * take_near on to its last try, a request anywhere; that one is served from a pool.
 *
 * The pool: one region of the layer's, ODINSTATION_POOL_BYTES or the request if larger, cut into the buffers Odin asks
 * for, in turn (Hikaru: two SH-4s of 32 MB and two ARM7s of 8 MB). A buffer given back is forgotten; the region goes
 * back to the layer when every buffer cut from it has.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef ODINSTATION_PS5_EXEC_SHIM_H
#define ODINSTATION_PS5_EXEC_SHIM_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>

#include <ps5platform/exec.h>

/* The core logs each region and buffer (cores/odin/odin_libretro.cpp): where the generated code is, to read a
 * crash's rip by */
#ifdef __cplusplus
extern "C"
#endif
void odinstation_exec_note(const char *what, void *base, size_t bytes);

#define ODINSTATION_POOL_BYTES ((size_t)96 << 20)
#define ODINSTATION_POOLS 8
#define ODINSTATION_ALIGN ((size_t)64 << 10)

struct odinstation_pool {
	uint8_t *base;
	size_t bytes, used;
	unsigned buffers; /* given out and not yet back */
};
static struct odinstation_pool odinstation_pools[ODINSTATION_POOLS];

static inline void *odinstation_take(size_t bytes)
{
	bytes = (bytes + ODINSTATION_ALIGN - 1) & ~(ODINSTATION_ALIGN - 1);
	for (int i = 0; i < ODINSTATION_POOLS; i++) {
		struct odinstation_pool *p = &odinstation_pools[i];
		if (p->base && p->bytes - p->used >= bytes) {
			uint8_t *buffer = p->base + p->used;
			p->used += bytes;
			p->buffers++;
			odinstation_exec_note("buffer", buffer, bytes);
			return buffer;
		}
	}
	for (int i = 0; i < ODINSTATION_POOLS; i++) {
		struct odinstation_pool *p = &odinstation_pools[i];
		if (p->base)
			continue;
		const size_t size = bytes > ODINSTATION_POOL_BYTES ? bytes : ODINSTATION_POOL_BYTES;
		void *region = ps5_exec_allocate(size, (uintptr_t)&odinstation_take);
		odinstation_exec_note(region ? "region" : "REFUSED region", region, size);
		if (!region)
			return NULL;
		p->base = (uint8_t *)region;
		p->bytes = size;
		p->used = bytes;
		p->buffers = 1;
		odinstation_exec_note("buffer", region, bytes);
		return region;
	}
	return NULL;
}

/* 0: it was a buffer of a pool */
static inline int odinstation_give_back(void *address, size_t bytes)
{
	for (int i = 0; i < ODINSTATION_POOLS; i++) {
		struct odinstation_pool *p = &odinstation_pools[i];
		if (!p->base || (uint8_t *)address < p->base || (uint8_t *)address >= p->base + p->bytes)
			continue;
		odinstation_exec_note("buffer back", address, bytes);
		if (--p->buffers == 0) {
			odinstation_exec_note("region back", p->base, p->bytes);
			ps5_exec_release(p->base);
			memset(p, 0, sizeof(*p));
		}
		return 0;
	}
	return -1;
}

static inline void *odinstation_mmap(void *address, size_t bytes, int prot, int flags, int fd, off_t offset)
{
	if (!(prot & PROT_EXEC))
		return mmap(address, bytes, prot, flags, fd, offset);
	if (address)
		return MAP_FAILED;
	void *code = odinstation_take(bytes);
	return code ? code : MAP_FAILED;
}

static inline int odinstation_munmap(void *address, size_t bytes)
{
	if (odinstation_give_back(address, bytes) == 0)
		return 0;
	return munmap(address, bytes);
}

#define mmap odinstation_mmap
#define munmap odinstation_munmap

#endif
