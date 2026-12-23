#include <stdint.h>
#include <string.h>

// The preview SDK clears its display buffers with MI repeat mode. On ares
// v134 this aborts during display_init, before even the error screen can be
// cleared. Use ordinary CPU stores for initialization and console graphics.
// Gameplay still clears the frame and depth buffers on the RDP.
void *__wrap_sys_hw_memset(void *dst, uint8_t value, size_t bytes) {
    return memset(dst, value, bytes);
}

// Pattern lengths are in bytes, including any partial pixel at the end.
// memcpy preserves native byte order and allows unaligned destinations.
static inline void *fill_pattern(void *dst, const void *value, size_t size, size_t bytes) {
    uint8_t *out = dst;
    while (bytes >= size) {
        memcpy(out, value, size);
        out += size;
        bytes -= size;
    }
    if (bytes) memcpy(out, value, bytes);
    return dst;
}

void *__wrap_sys_hw_memset16(void *dst, uint16_t value, size_t bytes) {
    return fill_pattern(dst, &value, sizeof(value), bytes);
}

void *__wrap_sys_hw_memset32(void *dst, uint32_t value, size_t bytes) {
    return fill_pattern(dst, &value, sizeof(value), bytes);
}

void *__wrap_sys_hw_memset64(void *dst, uint64_t value, size_t bytes) {
    return fill_pattern(dst, &value, sizeof(value), bytes);
}
