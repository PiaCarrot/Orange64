#pragma once
#include "transfer.h"

enum { PAK_OFF, PAK_CONNECT, PAK_READING, PAK_SOURCE, PAK_TARGET, PAK_CONFIRM,
       PAK_VERIFY, PAK_SAVING, PAK_REPORT };
typedef struct TransferMenu {
    unsigned page,port;
    bool recovery,yes,done,retry;
    MenuRepeat keys;
    LinkReader reader;
    TransferPlan plan;
    char text[57];
} TransferMenu;

void transfer_boot(TransferMenu *m,const SaveDevice *dev);
bool transfer_input(TransferMenu *m,const TransferDevice *pak,const SaveDevice *dev,
                    SaveMenu *s,Adventure *a,Game *g,Controls c,float dt,int64_t stamp);
