#pragma once

// Select the layout for both the game and tools/air_routes.py here.
// A separate test build may override with -DAIR_WIDE=1 and AIR_WIDE=1
// in the packer's environment. Existing world coordinates do not move.
#ifndef AIR_WIDE
#define AIR_WIDE 0
#endif
#if AIR_WIDE != 0 && AIR_WIDE != 1
#error "AIR_WIDE must be 0 or 1"
#endif

// The packer reads the same two columns. The wide layout adds room on
// all four coasts, especially north and east. Keep origins tile-aligned.
enum {
    AIR_COLUMNS    = AIR_WIDE ? 112   : 68,
    AIR_ROWS       = AIR_WIDE ? 96    : 54,
    AIR_ORIGIN_X   = AIR_WIDE ? -256  : -64,
    AIR_ORIGIN_Z   = AIR_WIDE ? -1136 : -624,
    AIR_CAPACITY   = AIR_WIDE ? 4096  : 1280,
    AIR_BASE_BYTES = AIR_WIDE ? 128   : 32
};
