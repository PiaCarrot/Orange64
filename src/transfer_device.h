#pragma once
#include <stdbool.h>
#include <stdint.h>

// The controller's Transfer Pak owns one powered cartridge at a time.
// Ports 0..3 select a specific controller. Port 4 selects the first Pak.
// Pages are aligned, 32-byte IslandWalker SRAM blocks numbered 0..2047.
// Each false return invalidates the session. Close before reopening.
typedef struct {
    bool (*open)(unsigned port);
    bool (*read)(unsigned page, uint8_t *data);
    bool (*write)(unsigned page, const uint8_t *data);
    void (*close)(void);
    const char *(*error)(void);
} TransferDevice;

const TransferDevice *transfer_cartridge(void);
