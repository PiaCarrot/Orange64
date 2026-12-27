#pragma once
#include <libdragon.h>

// Every pose transfer owns its destination cache lines, even when
// the compressed PI range ends halfway through the last line.
static inline void read_motion(void *dst,uint32_t source,unsigned bytes) {
    data_cache_hit_invalidate(dst,(bytes+15u)&~15u);
    dma_wait_finished(dma_read_raw_async(dst,source,bytes));
}
