#pragma once

#include <stdbool.h>
#include <stdint.h>

// A single DED stream shares the current cry's 256-byte PI packet.
// Internal nodes occupy 0..14, leaves 16..31 encode delta = leaf & 15.
typedef struct {
    const uint8_t *p, *end;
    uint16_t prefix[256];
    uint8_t child[15][2];
    uint32_t bits;
    unsigned have, left, rate, phase, a, b;
    bool failed;
} CryDed;

// Supplied by the cartridge reader. A host test uses the same boundary.
static bool ded_refill(CryDed *d);

static inline unsigned ded_rate(unsigned tag) {
    static const unsigned rates[] = { 0, 10512, 13379, 16000, 22050 };
    unsigned code = tag >> 12;
    return code < sizeof(rates)/sizeof(rates[0]) ? rates[code] : 0;
}

// The short tree is always contained in the first packet. Check its
// branch lengths, reject duplicate leaves and bound recursion to 15.
static unsigned ded_tree(CryDed *d, unsigned *nodes, unsigned *seen) {
    if (*nodes >= 15 || d->p == d->end) return 0;
    uint8_t *pair = d->child[(*nodes)++];
    unsigned op = *d->p++;
    if (op < 128) {
        pair[0] = *nodes;
        unsigned left = ded_tree(d, nodes, seen);
        if (!left || left != op) return 0;
        pair[1] = *nodes;
        unsigned right = ded_tree(d, nodes, seen);
        return right ? 8+left+right : 0;
    }
    pair[1] = 16+(op & 15);
    *seen |= 1u << (op & 15);
    if (op < 144) {
        pair[0] = *nodes;
        unsigned left = ded_tree(d, nodes, seen);
        return left ? 9+left : 0;
    }
    if ((op & 240) != 192 || d->p == d->end || *d->p >= 16) return 0;
    *seen |= 1u << *d->p;
    pair[0] = 16+*d->p++;
    return 12;
}

static inline bool ded_byte(CryDed *d) {
    if (d->p == d->end && !ded_refill(d)) return false;
    d->bits = (d->bits << 8) | *d->p++;
    d->have += 8;
    return true;
}

static inline unsigned ded_next(CryDed *d) {
    if (!d->left) return d->b;
    d->left--;
    if (d->have < 8) ded_byte(d);
    // The last valid code can end on the final bit of an aligned packet.
    // Zero-extend the lookup only. Never consume padding beyond the bank.
    unsigned index = d->have >= 8 ? d->bits >> (d->have-8) : d->bits << (8-d->have);
    unsigned entry = d->prefix[index & 255];
    unsigned n = entry & 255, node = entry >> 8;
    if (n > d->have) goto truncated;
    d->have -= n;
    while (node < 16) {
        if (!d->have && !ded_byte(d)) goto truncated;
        node = d->child[node][(d->bits >> --d->have) & 1];
    }
    return (d->b+node) & 15;
truncated:
    d->failed = true;
    d->left = 0;
    return 8;
}

static bool ded_open(CryDed *d, unsigned rate, unsigned frames) {
    if (!rate || rate > 22050 || frames < 512 || frames > 30*22050 || !ded_refill(d)) return false;
    unsigned nodes = 0, seen = 0;
    if (!ded_tree(d, &nodes, &seen) || nodes != 15 || seen != 65535 ||
        d->end-d->p < 3 || *d->p++ != 255) return false;
    unsigned blocks = d->p[0] + 256u*d->p[1];
    d->p += 2;
    // Split the product to keep duration arithmetic 32-bit on VR4300.
    unsigned count = frames/22050*rate + ((frames%22050)*rate+11025)/22050;
    if (blocks != (count+31)/32) return false;
    for (unsigned prefix=0; prefix<256; prefix++) {
        unsigned node = 0, n = 0;
        do {
            node = d->child[node][(prefix >> (7-n)) & 1];
            n++;
        } while (node < 16 && n < 8);
        d->prefix[prefix] = (node << 8) | n;
    }
    d->rate = rate;
    d->bits = d->have = d->phase = 0;
    d->left = count;
    d->failed = false;
    d->b = 8;
    d->a = d->b = ded_next(d);
    d->b = ded_next(d);
    return !d->failed;
}

static inline int ded_sample(CryDed *d) {
    // Unsigned interpolation has a well-defined floor even below center.
    unsigned value = d->a*(22050-d->phase) + d->b*d->phase;
    d->phase += d->rate;
    if (d->phase >= 22050) {
        d->phase -= 22050;
        d->a = d->b;
        d->b = ded_next(d);
    }
    return (int)((value << 12)/22050)-32768;
}
