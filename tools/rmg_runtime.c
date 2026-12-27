// Compatibility build only. Keep the pinned SDK's PI queue, entropy sources
// and random sequence. Mupen64Plus in RMG 0.9.2 traps on XKPHYS PI reads
// and lacks the 64-bit LLD/SCD instructions used by the SDK's atomics.
#include <stdatomic.h>
#include "interrupt_internal.h"

// A single N64 CPU with interrupt exclusion provides the two atomic
// operations used by entropy.c and rand.c. All state remains 64 bits.
static inline bool swap_if_equal(_Atomic uint64_t *address, uint64_t *old, uint64_t next) {
    uint32_t sr = __disable_interrupts();
    uint64_t current = *address;
    bool equal = current == *old;
    if (equal) *address = next;
    else *old = current;
    __enable_interrupts(sr);
    return equal;
}

static inline uint64_t fetch_xor(_Atomic uint64_t *address, uint64_t mask) {
    uint32_t sr = __disable_interrupts();
    uint64_t current = *address;
    *address = current ^ mask;
    __enable_interrupts(sr);
    return current;
}

#undef atomic_compare_exchange_weak_explicit
#undef atomic_fetch_xor_explicit
#define atomic_compare_exchange_weak_explicit(p,e,d,a,b) swap_if_equal((p),(e),(d))
#define atomic_fetch_xor_explicit(p,e,a) fetch_xor((p),(e))
#include "entropy.c"
#include "rand.c"
#undef atomic_compare_exchange_weak_explicit
#undef atomic_fetch_xor_explicit

// The cartridge, FlashRAM and debug port are all reachable through KSEG1.
// Sign-extend this pointer when passing it to the SDK's 64-bit helpers.
#include "n64sys.h"
#undef VirtualUncachedAddr64
#define VirtualUncachedAddr64(p) ((vaddr64_t)(long)VirtualUncachedAddr(p))
#include "dma.c"
