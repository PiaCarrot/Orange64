// Read the sea sectors, tree roots and sorted prop list for this district.
// The prop storage is still idle here, so borrow its beginning for the
// small directory instead of allocating a second persistent book of trees.
static uint16_t prop_start[SCENERY_COUNT+1] __attribute__((aligned(16)));
static union {
    SceneryIndex index;
    SceneryDetails info;
    Prop list[SCENERY_PROPS+4];
} scenery __attribute__((aligned(16)));
_Static_assert(sizeof(shoals)<=SCENERY_PROPS*2,"reef cache exceeds saved space");

static void read_scenery(void *buffer,pi_addr_t src,unsigned len) {
    if(!len)return;
    data_cache_hit_invalidate(buffer,len);
    dma_read(buffer,src,len);
}
static void reset_border(void *room,unsigned bytes);
static void load_scenery(void) {
    pi_addr_t file=dfs_rom_addr("scenery.bin");
    int bytes=dfs_rom_size("scenery.bin");
    assert(file && bytes>=(int)sizeof(scenery.index));
    read_scenery(&scenery.index,file,sizeof(scenery.index));
    assert(scenery.index.magic==SCENERY_MAGIC && scenery.index.districts==DISTRICTS &&
           field_district<DISTRICTS);
    unsigned pos=scenery.index.offset[field_district];
    const SceneryDetails *info=&scenery.info;
    assert(!(pos&15) && pos+sizeof(*info)+sizeof(prop_start)<=(unsigned)bytes);
    read_scenery(&scenery.info,file+pos,sizeof(*info));
    pos+=sizeof(*info);
    assert(info->district==field_district && info->props<=SCENERY_PROPS &&
           info->palms<=PALMS && info->woods<=SCENERY_WOODS);
    memcpy(sea,info->sea,sizeof(sea));
    memset(shore_tag,0,sizeof(shore_tag));
    palm_count=palm_active=0;
    if(!outer_reef) {memset(shoals,0,sizeof(shoals));reef_tick=0;}
    memset(palm_cache,0,sizeof(palm_cache));
    memset(palms,0,sizeof(palms));
    if(banks_detail && !coast_palms)coast_palms=malloc(COAST_PALMS*sizeof(*coast_palms));
    if(coast_palms)memset(coast_palms,0,COAST_PALMS*sizeof(*coast_palms));
    for(unsigned i=0;i<info->palms;i++) {
        int x=info->coconuts[i].x,z=info->coconuts[i].z;
        plant_palm(x+.5f,trunk_y(info->coconuts[i]),z+.5f,seed(x-WEST,z),tile(x,z)=='F');
    }
    init_woods(info);
    group_bank();
    unsigned size=(info->props*sizeof(Prop)+15)&~15u;
    read_scenery(prop_start,file+pos,sizeof(prop_start));
    pos+=sizeof(prop_start);
    assert(prop_start[SCENERY_COUNT]==info->props && pos+size<=(unsigned)bytes);
    read_scenery(scenery.list,file+pos,size);
    memset(&mid_reef,0,sizeof(mid_reef));
    if(sizeof(scenery)-size>=REEF_STORAGE) {
        mid_reef.data=(unsigned char *)&scenery+size;
        size+=REEF_STORAGE;
    }
    reset_border((unsigned char *)&scenery+size,sizeof(scenery)-size);
}
