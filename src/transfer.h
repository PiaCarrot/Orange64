#pragma once
#include "gbc_cart.h"
#include "transfer_device.h"
#include "save.h"

// One PC-to-PC swap, or one read-only box copy to an empty PC box.
typedef struct {
    unsigned source, from, target, to;
    bool import;
} TransferPlan;

typedef enum {
    LINK_OK, LINK_SAVED, LINK_LOCKED, LINK_NO_MEMORY, LINK_DIFFERENT, LINK_READ_FAILED,
    LINK_INVALID, LINK_NOT_EMPTY, LINK_EMPTY, LINK_CART, LINK_WRITE_FAILED,
    LINK_INTERRUPTED, LINK_CORRUPT, LINK_RESTART, LINK_UNDONE, LINK_FINISHED,
    LINK_BUSY
} LinkResult;

// Read in batches so that sound, progress and controller input stay live.
// Every operation starts with a new header check. Changes are approved on
// one snapshot and applied only after a second complete, matching read.
typedef struct {
    GbcCart cart;
    const TransferDevice *owner;
    uint8_t *data;
    unsigned page;
    bool verifying, connected;
    GbcResult error;
} LinkReader;
LinkResult transfer_read(LinkReader *reader,const TransferDevice *device,unsigned port,
                         bool verify,unsigned pages);
void transfer_close(LinkReader *reader);
LinkResult transfer_validate(const GbcCart *gb,const Boxes *pc,TransferPlan plan,GbcResult *error);
LinkResult transfer_commit(LinkReader *reader,const TransferDevice *gb,const SaveDevice *dev,
                           SaveMenu *menu,Adventure *a,const Game *g,int64_t stamp,TransferPlan plan);
LinkResult transfer_recover(LinkReader *reader,const TransferDevice *gb,const SaveDevice *dev,
                            const SaveInfo *playing);
const char *transfer_message(LinkResult result,GbcResult error);
