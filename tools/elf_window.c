// Host-only adapter for the RDK's n64elfcompress. Unlike streamed asset
// readers, the boot loader already holds the whole decompressed executable.
// Its LZ4 decoder accepts the full unsigned 16-bit match distance.
#include <stdbool.h>
#include "assetcomp.h"

extern __typeof__(asset_compress_mem_raw) __real_asset_compress_mem_raw;

void __wrap_asset_compress_mem_raw(int level, const uint8_t *input, int length,
                                   uint8_t **output, int *size, int *window, int *margin) {
    if (level == 1 && !*window && length > 8192) *window = 64 * 1024;
    __real_asset_compress_mem_raw(level, input, length, output, size, window, margin);
}
