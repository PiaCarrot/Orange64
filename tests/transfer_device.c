// Host-only mock of libdragon's synchronous Joybus functions. Exercise the
// same driver used on the console without connecting any hardware.
#include "gbc_cart.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

enum {
    JOYPAD_PORT_COUNT=4, JOYPAD_ACCESSORY_TYPE_TRANSFER_PAK=3,
    JOYBUS_ACCESSORY_IO_STATUS_OK=0, JOYBUS_ACCESSORY_IO_STATUS_NO_DEVICE=-1,
    JOYBUS_ACCESSORY_IO_STATUS_NO_PAK=-2, JOYBUS_ACCESSORY_IO_STATUS_BAD_CRC=-3,
    TPAK_STATUS_POWERED=0x80, TPAK_STATUS_REMOVED=0x40, TPAK_STATUS_READY=1,
    TPAK_STATUS_WAS_RESET=4, TPAK_STATUS_IS_RESETTING=8
};

static struct {
    int type[4], selected, window, bank, failure;
    bool power, access, enabled, reset, corrupt, checked, rmg_start;
    unsigned millis, services, io, fail_at, switches, enables;
    unsigned reads, writes, startup_resets, after_read, after_write;
    uint8_t status, header[96], ram[GBC_SRAM_SIZE];
} mock;

static void wait_ms(unsigned long amount) { mock.millis+=amount; }
static void sound_service(void) { mock.services++; }
static unsigned exception_reset_time(void) { return mock.reset; }

static int joypad_get_accessory_type(unsigned port) {
    assert(port<4);
    return mock.type[port];
}

static bool check_header(const uint8_t *header) {
    // Isolate the transport. The GBC format test checks the actual bytes
    // and every mismatch. Here check that all 80 bytes arrived in order.
    for(unsigned i=0;i<GBC_HEADER_SIZE;i++) if(header[i]!=(uint8_t)(i*3+1)) return false;
    mock.checked=true;
    return true;
}

static unsigned index_at(unsigned addr) {
    assert(mock.power && mock.access && mock.enabled && mock.window==2);
    assert(addr>=0xe000 && !(addr%32) && addr<=0xffe0);
    assert(mock.bank>=0 && mock.bank<8);
    return 8192u*mock.bank+addr-0xe000;
}

static int response(unsigned port) {
    assert(mock.type[port]==JOYPAD_ACCESSORY_TYPE_TRANSFER_PAK);
    if(mock.selected==-1) mock.selected=(int)port;
    assert(mock.selected==(int)port);
    // Errors are injected after the request: a CRC error can occur even
    // though the controller or cartridge already applied the write.
    return ++mock.io==mock.fail_at?mock.failure:0;
}

static int joybus_accessory_write(unsigned port,uint16_t addr,const uint8_t *data) {
    if(addr>=0xe000) {
        assert(mock.checked);
        memcpy(mock.ram+index_at(addr),data,32);
        mock.writes++;
        mock.status^=mock.after_write;
    } else {
        for(unsigned i=1;i<32;i++) assert(data[i]==data[0]);
        switch(addr) {
        case 0x8000:
            assert(data[0]==0xfe || data[0]==0x84);
            mock.power=data[0]==0x84;
            if(!mock.power) mock.access=mock.enabled=false;
            break;
        case 0xb000:
            assert(mock.power && mock.millis>=200 && data[0]==1);
            mock.access=true;
            break;
        case 0xa000:
            assert(mock.power && mock.access && data[0]<=2);
            mock.window=data[0];
            break;
        case 0xc000:
            assert(mock.checked && mock.power && mock.access);
            if(mock.window==0) {
                assert(data[0]==0 || data[0]==0x0a);
                mock.enabled=data[0]==0x0a;
                mock.enables+=mock.enabled;
            } else {
                assert(mock.window==1 && data[0]<8 && mock.enabled);
                mock.bank=data[0];
                mock.switches++;
            }
            break;
        default: assert(0);
        }
    }
    return response(port);
}

static int joybus_accessory_read(unsigned port,uint16_t addr,uint8_t *data) {
    assert(mock.power && mock.access && mock.millis>=400);
    if(addr==0xb000) {
        memset(data,mock.status,32);
        if(mock.rmg_start) {
            mock.rmg_start=false;
            assert(mock.status==0x89);
            memset(data,0x8d,32);
        }
        if(mock.startup_resets) {
            mock.startup_resets--;
            data[0]|=TPAK_STATUS_IS_RESETTING;
        }
    } else if(addr>=0xe000) {
        memcpy(data,mock.ram+index_at(addr),32);
        if(mock.corrupt) data[7]^=8;
        mock.reads++;
        mock.status^=mock.after_read;
    } else {
        assert(addr>=0xc100 && addr<=0xc140 && !(addr%32) && mock.window==0);
        memcpy(data,mock.header+addr-0xc100,32);
    }
    return response(port);
}

#define TRANSFER_DEVICE_TEST
#define gbc_header_valid check_header
#include "../src/transfer_device.c"

static const TransferDevice *device;

static void fresh(void) {
    device->close();
    memset(&mock,0,sizeof(mock));
    mock.type[2]=JOYPAD_ACCESSORY_TYPE_TRANSFER_PAK;
    mock.selected=mock.window=mock.bank=-1;
    mock.status=0x81;
    mock.failure=JOYBUS_ACCESSORY_IO_STATUS_BAD_CRC;
    for(unsigned i=0;i<96;i++) mock.header[i]=(uint8_t)(i*3+1);
}

static void expect_error(void) {
    assert(device->error()[0] && strlen(device->error())<37);
    unsigned before=mock.io;
    uint8_t data[32]={0};
    assert(!device->write(0,data) && !device->read(0,data));
    assert(mock.io==before);
    device->close();
    assert(device->error()[0]); // UI may display it after cleanup
}

static void ports(void) {
    fresh();
    assert(!device->open(5) && !mock.io);
    mock.type[2]=1;
    assert(!device->open(2) && !device->open(4) && !mock.io);
    fresh();
    mock.type[3]=JOYPAD_ACCESSORY_TYPE_TRANSFER_PAK;
    mock.type[1]=1;
    mock.startup_resets=2;
    assert(device->open(4) && !device->error()[0] && mock.selected==2);
    assert(mock.millis>=400 && mock.services>=20 && mock.enabled);
    device->close();
    assert(!mock.power && !mock.enabled);
    mock.selected=-1;
    assert(device->open(3) && mock.selected==3);
    fresh();
    mock.header[79]^=1;
    assert(!device->open(2) && !mock.power && !mock.enables);
    expect_error();
    fresh();
    mock.reset=true;
    assert(!device->open(2) && !mock.io);
    fresh();
    mock.status|=TPAK_STATUS_REMOVED;
    assert(!device->open(2) && !mock.enables);
    expect_error();
    fresh();
    mock.startup_resets=100;
    assert(!device->open(2) && mock.millis<1000 && !mock.enables);
    expect_error();
}

static void rmg(void) {
    fresh();
    uint8_t page[32]={0};
    mock.rmg_start=true;
    mock.status=0x89;
    assert(device->open(4));
    for(unsigned i=0;i<8;i++) {
        page[0]=i;
        assert(device->write(i*256,page));
    }
    for(unsigned i=0;i<8;i++)assert(device->read(i*256,page) && page[0]==i);
    mock.status=0x8d;
    assert(!device->write(0,page) && mock.writes==8);
    expect_error();
    fresh();
    mock.status=0x89; // no identifying startup edge
    assert(!device->open(4));
    expect_error();
    fresh();
    mock.status=0x89;
    mock.rmg_start=true;
    assert(device->open(4));
    mock.status=0x81;
    assert(!device->read(0,page));
    expect_error();
}

static void windows(void) {
    fresh();
    assert(device->open(4));
    uint8_t data[32];
    for(unsigned i=0;i<sizeof(mock.ram);i++) mock.ram[i]=(uint8_t)(i*79+i/256+i/8192);
    for(unsigned page=0;page<GBC_PAGE_COUNT;page++) {
        assert(device->read(page,data));
        assert(!memcmp(mock.ram+page*32,data,32));
    }
    assert(mock.switches==8 && mock.reads==2048);
    for(unsigned page=GBC_PAGE_COUNT;page-->0;) {
        for(unsigned i=0;i<32;i++) data[i]=(uint8_t)(i+page+page/256);
        assert(device->write(page,data));
        assert(!memcmp(mock.ram+page*32,data,32));
    }
    assert(mock.writes==2048 && mock.reads==4096);
    assert(!device->write(GBC_PAGE_COUNT,data) && mock.writes==2048);
    expect_error();
    fresh();
    assert(device->open(4) && !device->read(~0u,data));
    expect_error();
    fresh();
    assert(device->open(4) && !device->write(0,NULL) && !mock.writes);
    expect_error();
    fresh();
    assert(device->open(4) && !device->read(0,NULL) && !mock.reads);
    expect_error();
}

static void errors(void) {
    // Inject a lost CRC at each command boundary, including cart setup,
    // status, each header read, both bank switches and RAM verification.
    uint8_t data[32];
    memset(data,0x5a,32);
    fresh();
    assert(device->open(4));
    unsigned startup=mock.io;
    assert(device->read(1536,data));
    unsigned read_cost=mock.io-startup;
    assert(device->write(7,data));
    unsigned write_cost=mock.io-startup-read_cost;
    for(unsigned i=1;i<=startup;i++) {
        fresh();
        mock.fail_at=i;
        assert(!device->open(4) && !mock.power && !mock.writes);
        expect_error();
    }
    for(unsigned i=1;i<=read_cost;i++) {
        fresh();
        assert(device->open(4));
        memset(data,0x5a,32);
        mock.fail_at=mock.io+i;
        assert(!device->read(1536,data) && !mock.writes);
        for(unsigned j=0;j<32;j++) assert(data[j]==0x5a);
        expect_error();
    }
    for(unsigned i=1;i<=write_cost;i++) {
        fresh();
        assert(device->open(4));
        mock.fail_at=mock.io+i;
        assert(!device->write(7,data) && mock.writes<=1);
        expect_error();
    }
    for(int result=-2;result<0;result++) {
        fresh();
        assert(device->open(4));
        mock.failure=result;
        mock.fail_at=mock.io+1;
        assert(!device->write(0,data) && !mock.writes);
        expect_error();
    }
    uint8_t changes[]={0x80,1,4,8,0x40};
    for(unsigned i=0;i<sizeof(changes);i++) {
        fresh();
        assert(device->open(4));
        mock.status^=changes[i];
        assert(!device->write(1000,data) && !mock.writes);
        expect_error();
        fresh();
        assert(device->open(4));
        mock.after_read=changes[i];
        assert(!device->read(900,data));
        expect_error();
        fresh();
        assert(device->open(4));
        mock.after_write=changes[i];
        assert(!device->write(125,data) && mock.writes==1);
        expect_error();
    }
    fresh();
    assert(device->open(4));
    mock.corrupt=true;
    assert(!device->write(2047,data) && mock.writes==1);
    expect_error();
    fresh();
    assert(device->open(4));
    mock.type[2]=1;
    assert(!device->write(1,data) && !mock.writes);
    expect_error();
    fresh();
    assert(device->open(4));
    mock.reset=true;
    assert(!device->write(10,data) && !mock.writes);
    expect_error();
}

int main(void) {
    device=transfer_cartridge();
    ports();
    rmg();
    windows();
    errors();
    puts("Transfer Pak mock passed. 2048 pages, 8 RAM banks, CRC, reset, removal and verification.");
    return 0;
}
