/* Included in the private copy of rspq.c for the RMG build.
 * Mupen64Plus runs a paraLLEl RSP slice on an SP_STATUS write. In RMG 0.9.2
 * TASKDONE aliases SIG2, normal BREAK loses HALT, and an RSP DPC_END can
 * set MI_INTR_DP without delivering a CPU interrupt. Use the queue's real
 * completion markers. Never run this replacement on a console. */
#include "mi.h"
#include "interrupt_internal.h"
#include "rdpq.h"

static uint32_t rmg_idle_pc;
static void (*rmg_dp_handler)(void);

static void rmg_dispatch(void) {
    // Discard early DP interrupts from the initial empty command list.
    if (rmg_dp_handler && (*SP_STATUS & SP_STATUS_SIG_RDPSYNCFULL))
        rmg_dp_handler();
}

void __real_register_DP_handler(void (*handler)(void));
void __real_unregister_DP_handler(void (*handler)(void));

void __wrap_register_DP_handler(void (*handler)(void)) {
    rmg_dp_handler = handler;
    __real_register_DP_handler(rmg_dispatch);
}

void __wrap_unregister_DP_handler(void (*handler)(void)) {
    assertf(handler == rmg_dp_handler, "Unexpected DP handler");
    __real_unregister_DP_handler(rmg_dispatch);
    rmg_dp_handler = NULL;
}

static void rmg_service_dp(void) {
    // Same ordering as the SDK interrupt handler. Exclude a simultaneous
    // CPU acknowledgement so display_show runs exactly once per frame.
    uint32_t sr = __disable_interrupts();
    if (rmg_dp_handler && (*MI_INTERRUPT & MI_INTERRUPT_DP)) {
        *MI_MODE = MI_WMODE_CLR_DPINT;
        MEMORY_BARRIER();
        rmg_dispatch();
    }
    __enable_interrupts(sr);
}

static void rmg_flush(void) {
    rmg_service_dp();
    MEMORY_BARRIER();
    *SP_STATUS = SP_WSTATUS_SET_SIG_MORE | SP_WSTATUS_CLEAR_SIG_SYNCPOINT |
                 SP_WSTATUS_CLEAR_HALT | SP_WSTATUS_CLEAR_BROKE;
    MEMORY_BARRIER();
    // A busy slice can yield before it reads the queue terminator. A
    // status write resumes the slice without enqueuing the commands twice.
    RSP_WAIT_LOOP(200) {
        rmg_service_dp();
        if (*SP_PC == rmg_idle_pc) break;
        *SP_STATUS = SP_WSTATUS_CLEAR_SIG_SYNCPOINT;
        MEMORY_BARRIER();
    }
}

static rspq_syncpoint_t rmg_syncpoint(void) {
    // The pinned RSPQ keeps a constant vector at DMEM 0. Fence the same
    // way as the audio mixer, independent of the overloaded SIG2 bit.
    static uint32_t stamp[4] __attribute__((aligned(16)));
    volatile uint32_t *ready = UncachedAddr(stamp);
    ready[0] = 0;
    MEMORY_BARRIER();
    rspq_dma_to_rdram(stamp, 0, 8, false);
    rspq_flush_internal();
    RSP_WAIT_LOOP(200) {
        if (ready[0] == 0x80402010u) break;
        *SP_STATUS = SP_WSTATUS_CLEAR_SIG_SYNCPOINT;
        MEMORY_BARRIER();
        rmg_service_dp();
    }
    __rspq_syncpoints_done[0] = ++rspq_syncpoints_genid;
    data_cache_hit_writeback(&__rspq_syncpoints_done[0], 4);
    return rspq_syncpoints_genid;
}

void __real___rdpq_clear_z(const uint16_t *z);
void __wrap___rdpq_clear_z(const uint16_t *z) {
    // The plugin reads alternating DMEM and IMEM pages during the SDK's
    // repeating depth DMA. Use its standard RDP fill path instead.
    if (z) rdpq_set_fill_color(color_from_packed16(*z));
    __real___rdpq_clear_z(NULL);
}
