#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

void *__wrap_sys_hw_memset(void *, uint8_t, size_t);
void *__wrap_sys_hw_memset16(void *, uint16_t, size_t);
void *__wrap_sys_hw_memset32(void *, uint32_t, size_t);
void *__wrap_sys_hw_memset64(void *, uint64_t, size_t);

// Include both guard bytes, zero length requests and partial final pixels.
#define CHECK(fill, value) do { \
    memset(buf, 0xea, sizeof(buf)); \
    assert(fill(buf+start, value, n) == buf+start); \
    for (size_t i=0; i<sizeof(buf); i++) { \
        uint8_t want = i>=start && i<start+n \
            ? ((const uint8_t *)&value)[(i-start)%sizeof(value)] : 0xea; \
        assert(buf[i] == want); \
    } \
} while (0)

int main(void) {
    uint8_t buf[112], byte=0xa7;
    uint16_t half=0xa954;
    uint32_t word=0xa954fe32;
    uint64_t pair=UINT64_C(0xa954fe320079bbcd);
    for (size_t start=1; start<=8; start++)
        for (size_t n=0; n<=96; n++) {
            CHECK(__wrap_sys_hw_memset, byte);
            CHECK(__wrap_sys_hw_memset16, half);
            CHECK(__wrap_sys_hw_memset32, word);
            CHECK(__wrap_sys_hw_memset64, pair);
        }
    puts("Display clears passed for all four pattern widths, offsets and tails");
}
