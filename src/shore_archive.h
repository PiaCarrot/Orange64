#pragma once
#include <stdbool.h>
#include <stdint.h>

// Each district retains its 16-byte entry. IWS1 uses a header bit per
// district. IWS2 tags the distant offset instead, leaving both header
// words clear. District zero's horizon always lives in a separate file.
#define SHORE_FAR_TAG UINT32_C(0x80000000)
enum { SHORE_IWS1=0x49575331, SHORE_IWS2=0x49575332, SHORE_MAX_BANKS=128 };

static inline bool shore_archive_header(uint32_t magic,unsigned count,
                                        uint32_t flags,uint32_t reserved) {
    if(!count || count>SHORE_MAX_BANKS || reserved)return false;
    if(count>32)return magic==SHORE_IWS2 && !flags;
    return magic==SHORE_IWS1 && !(flags&1u) && (count==32 || !(flags>>count));
}

static inline bool shore_packed(unsigned count,unsigned id,uint32_t flags,uint32_t far) {
    return count<=32 ? (flags&(1u<<(id&31)))!=0 : (far&SHORE_FAR_TAG)!=0;
}

static inline uint32_t shore_far_offset(unsigned count,uint32_t far) {
    return count<=32 ? far : far&~SHORE_FAR_TAG;
}

static inline bool shore_archive_entry(unsigned count,unsigned id,uint32_t meta,
        uint32_t bytes,uint32_t near,uint32_t tagged,uint32_t end) {
    uint32_t far=shore_far_offset(count,tagged);
    if(bytes<=3760 || bytes>24576 || end>=SHORE_FAR_TAG ||
       ((meta|bytes|end|far)&15u) || meta>=end || bytes>end-meta)return false;
    if(!id)return meta==16*(count+1) && !near && !tagged && meta+bytes==end;
    return near==meta+bytes && near<far && far<end;
}
