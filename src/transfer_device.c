#include "transfer_device.h"
#include "gbc_cart.h"
#include <string.h>
#ifndef TRANSFER_DEVICE_TEST
#include "scene.h" // libdragon and sound_service
#endif

// libdragon tpak_read/write discard Joybus errors. Use the same 16 KiB
// windows, but check every 32-byte exchange, including register writes.
enum {
    POWER=0x8000, WINDOW=0xa000, STATUS=0xb000, CART=0xc000, RAM=0xe000,
    POWER_ON=0x84, POWER_OFF=0xfe, RAM_ENABLE=0x0a,
    PAGES_PER_BANK=GBC_BANK_SIZE/GBC_PAGE_SIZE
};
_Static_assert(GBC_PAGE_SIZE==32 && PAGES_PER_BANK==256, "MBC30 RAM pages");

typedef struct {
    unsigned port, bank;
    bool powered, online, latched;
    const char *error;
} CartridgeSession;

static CartridgeSession pak;

static bool fail(const char *reason) {
    if(!pak.error) pak.error=reason;
    pak.online=false;
    return false;
}

static bool present(void) {
    if(exception_reset_time()) return fail("Console is resetting.");
    if(joypad_get_accessory_type(pak.port)!=JOYPAD_ACCESSORY_TYPE_TRANSFER_PAK)
        return fail("Transfer Pak disconnected.");
    return true;
}

static bool checked(int result) {
    switch(result) {
    case JOYBUS_ACCESSORY_IO_STATUS_OK: return true;
    case JOYBUS_ACCESSORY_IO_STATUS_BAD_CRC: return fail("Transfer Pak data error.");
    case JOYBUS_ACCESSORY_IO_STATUS_NO_DEVICE: return fail("Controller disconnected.");
    default: return fail("Transfer Pak disconnected.");
    }
}

static bool command(uint16_t address, uint8_t value) {
    uint8_t data[GBC_PAGE_SIZE];
    memset(data,value,sizeof(data));
    return present() && checked(joybus_accessory_write(pak.port,address,data));
}

// libdragon's Transfer Pak enable sequence waits 200 ms after power-on
// and again after enabling access. Keep the sound mixer fed meanwhile.
static bool settle(void) {
    for(unsigned i=0;i<10;i++) {
        if(!present()) return false;
        sound_service();
        wait_ms(20);
    }
    return true;
}

static bool ready(bool booting) {
    uint8_t data[GBC_PAGE_SIZE];
    const unsigned required=TPAK_STATUS_READY|TPAK_STATUS_POWERED;
    const unsigned reset=TPAK_STATUS_WAS_RESET|TPAK_STATUS_IS_RESETTING;
    // RMG 0.9.2's transferpak.c reports 8d, then 89 indefinitely.
    // Recognize that exact startup sequence across multiple samples.
    // A fresh reset (8d), changed status or removal aborts live I/O.
    bool latch=booting;
    for(unsigned i=0;;i++) {
        if(!present() || !checked(joybus_accessory_read(pak.port,STATUS,data))) return false;
        if(data[0]&TPAK_STATUS_REMOVED) return fail("No Game Boy cartridge.");
        if(!booting && pak.latched)return data[0]==0x89 || fail("Cartridge reset. Reconnect.");
        if((data[0]&required)==required && !(data[0]&reset)) return true;
        latch=latch && data[0]==(i?0x89:0x8d);
        if(latch && i==4) {pak.latched=true;return true;}
        if(!booting || i>=4) break;
        sound_service();
        wait_ms(20);
    }
    return fail(booting?"Cartridge did not start.":"Cartridge reset. Reconnect.");
}

static void close_cart(void) {
    if(pak.powered && present()) {
        // Do not issue MBC writes on a failed session. On an orderly
        // close, disable battery RAM before turning cartridge power off.
        if(pak.online && ready(false) && command(WINDOW,0)) command(CART,0);
        command(POWER,POWER_OFF);
    }
    pak.powered=pak.online=false;
}

static bool start_cart(void) {
    pak.powered=true; // even a failed acknowledgment might have powered it
    if(!command(POWER,POWER_ON) || !settle() ||
       !command(STATUS,1) || !settle() || !ready(true) || !command(WINDOW,0))
        return false;
    // Read 96 bytes because the 80-byte header ends halfway through a
    // Joybus page. Never touch cartridge registers before identifying it.
    uint8_t header[3*GBC_PAGE_SIZE];
    for(unsigned off=0;off<sizeof(header);off+=GBC_PAGE_SIZE) {
        if(!present() || !checked(joybus_accessory_read(pak.port,CART+0x100+off,header+off)))
            return false;
    }
    if(!ready(false)) return false;
    if(!gbc_header_valid(header)) return fail("Insert IslandWalker for GBC.");
    if(!command(CART,RAM_ENABLE) || !ready(false)) return false;
    pak.online=true;
    return true;
}

static bool open_cart(unsigned port) {
    close_cart();
    pak=(CartridgeSession){.bank=8};
    if(port>JOYPAD_PORT_COUNT) return fail("Invalid controller port.");
    if(port==JOYPAD_PORT_COUNT) {
        for(port=0;port<JOYPAD_PORT_COUNT;port++)
            if(joypad_get_accessory_type(port)==JOYPAD_ACCESSORY_TYPE_TRANSFER_PAK) break;
    }
    if(port==JOYPAD_PORT_COUNT || joypad_get_accessory_type(port)!=JOYPAD_ACCESSORY_TYPE_TRANSFER_PAK)
        return fail("Connect a Transfer Pak.");
    pak.port=port;
    if(start_cart()) return true;
    close_cart();
    return false;
}

static bool select_page(unsigned page, const uint8_t *data, bool writing) {
    if(!pak.online) return fail("Reconnect the Transfer Pak.");
    if(!data || page>=GBC_PAGE_COUNT) return fail("Invalid cartridge page.");
    sound_service();
    unsigned bank=page/PAGES_PER_BANK;
    if(!ready(false)) return false;
    if(bank!=pak.bank || writing) {
        // MBC30 selects banks 0..7 at GB $4000 in window 1. Window 2
        // maps GB $a000-$bfff to Pak $e000-$ffff. Never select the RTC.
        if(!command(WINDOW,1) || !command(CART,bank) || !command(WINDOW,2))
            return false;
        pak.bank=bank;
        if(writing && !ready(false)) return false;
    }
    return true;
}

static uint16_t page_address(unsigned page) {
    return RAM+(page%PAGES_PER_BANK)*GBC_PAGE_SIZE;
}

static bool read_page(unsigned page, uint8_t *data) {
    uint8_t temp[GBC_PAGE_SIZE];
    if(!select_page(page,data,false) || !present() ||
       !checked(joybus_accessory_read(pak.port,page_address(page),temp)) ||
       !ready(false)) return false;
    memcpy(data,temp,sizeof(temp));
    return true;
}

static bool write_page(unsigned page, const uint8_t *data) {
    // A lost write acknowledgment leaves the outcome unknown. Never
    // retry automatically. Recovery uses the journal and a fresh snapshot.
    uint8_t verify[GBC_PAGE_SIZE];
    if(!select_page(page,data,true) || !present() ||
       !checked(joybus_accessory_write(pak.port,page_address(page),data)) ||
       !ready(false) || !checked(joybus_accessory_read(pak.port,page_address(page),verify)) ||
       !ready(false)) return false;
    if(memcmp(verify,data,sizeof(verify))) return fail("Cartridge write did not verify.");
    return true;
}

static const char *problem(void) {
    return pak.error?pak.error:"";
}

const TransferDevice *transfer_cartridge(void) {
    static const TransferDevice device={open_cart,read_page,write_page,close_cart,problem};
    return &device;
}
