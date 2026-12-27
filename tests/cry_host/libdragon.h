// Host-only PI shim for the real cry mixer. The test checks each DMA
// against either the directory or the payload of the active recording.
#pragma once
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
typedef uintptr_t pi_addr_t;
static pi_addr_t dfs_rom_addr(const char *name);
static unsigned dfs_rom_size(const char *name);
static void data_cache_hit_invalidate(void *dst, unsigned n) {
    assert(!((uintptr_t)dst & 15) && n && !(n & 15));
}
static int dma_read_async(void *dst, pi_addr_t source, unsigned n);
static void dma_wait_finished(int status) { assert(status==0); }
