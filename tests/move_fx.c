#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include "move_fx.h"

// The source graphics never enter the cartridge. Read the IWM2 reference
// independently, then compare every frame with the compact IWM3 player.
enum { HEADER=10, TILE_BYTES=24, LIMIT=32768 };
typedef struct {
    const uint8_t *data;
    unsigned move, bytes, frames, tiles, actor, target;
} Reference;
extern int decompress_lz4_full_inplace(const uint8_t *,size_t,uint8_t *,size_t);
static FILE *art;
static unsigned intervals, pairs, peak, core_frames;
static unsigned u16(const uint8_t *p) {return (p[0]<<8)|p[1];}
static unsigned u32(const uint8_t *p) {return (u16(p)<<16)|u16(p+2);}

static Reference reference(unsigned key,const MoveFx *f) {
    static uint8_t data[LIMIT], compressed[LIMIT];
    uint8_t e[16];
    assert(!fseek(art,key*16,SEEK_SET) && fread(e,1,16,art)==16);
    unsigned off=u32(e), bytes=u16(e+4), frames=u16(e+6), tiles=u16(e+8);
    unsigned packed=u16(e+14)&32767, n=(frames+1)/2;
    assert(u16(e+10)==f->move && u16(e+12)==f->charge && (u16(e+14)&0x8000));
    assert(bytes<=LIMIT && bytes>=tiles*TILE_BYTES+2*n+HEADER && packed<bytes);
    assert(n==f->frames && f->bytes==((n*FX_FRAME_BYTES+15)&~15u));
    float seconds=frames*(70224.f/4194304.f);
    if(seconds>1.75f)seconds=1.75f+(seconds-1.75f)*.43f;
    assert(f->seconds==fminf(3.25f,seconds));
    assert(!fseek(art,off,SEEK_SET));
    if(packed) {
        assert(fread(compressed,1,packed,art)==packed);
        assert(decompress_lz4_full_inplace(compressed,packed,data,bytes)==(int)bytes);
    } else assert(fread(data,1,bytes,art)==bytes);
    intervals+=frames;
    pairs+=n;
    if(f->bytes>peak)peak=f->bytes;
    return (Reference){data,f->move,bytes,n,tiles,f->actor,f->target};
}

static const uint8_t *reference_frame(const Reference *f,unsigned i) {
    unsigned idx=f->tiles*TILE_BYTES;
    unsigned offset=idx+f->frames*2+u16(f->data+idx+2*i);
    if(offset+HEADER>f->bytes)return NULL;
    const uint8_t *p=f->data+offset;
    if(p[9]>40 || offset+HEADER+p[9]*5>f->bytes)return NULL;
    return p;
}

static inline void cell(uint16_t *fb,const uint8_t *tile,int px,int py,int flags) {
    if(px<=-16 || px>=320 || py<=-16 || py>=240)return;
    uint16_t colors[4]={0,u16(tile+18),u16(tile+20),u16(tile+22)};
    // OAM pixels expand to 2 by 2 screen pixels. Most sprites are entirely
    // on screen, so move clipping and both flip decisions out of the loop.
    if((unsigned)px<=304 && (unsigned)py<=224) {
        const int first=(flags&32)?0:14,step=(flags&32)?2:-2;
        for(int j=0;j<8;j++) {
            unsigned lo=tile[j*2],hi=tile[j*2+1];
            if(!(lo|hi))continue;
            int y=py+2*((flags&64)?7-j:j);
            uint16_t *row=fb+y*320+px;
            for(int x=first;lo|hi;x+=step,lo>>=1,hi>>=1) {
                unsigned ink=(lo&1)|((hi&1)<<1);
                if(!ink)continue;
                row[x]=row[x+1]=row[x+320]=row[x+321]=colors[ink];
            }
        }
        return;
    }
    for(int j=0;j<8;j++) {
        int y=py+2*((flags&64)?7-j:j);
        if(y< -1 || y>239)continue;
        unsigned lo=tile[j*2],hi=tile[j*2+1];
        if(!(lo|hi))continue;
        for(int i=0;i<8;i++) {
            int x=px+2*((flags&32)?i:7-i);
            unsigned index=((lo>>i)&1)|(((hi>>i)&1)<<1);
            if(!index || x< -1 || x>319)continue;
            uint16_t c=colors[index];
            if(y>=0) {
                if(x>=0)fb[320*y+x]=c;
                if(x<319)fb[320*y+x+1]=c;
            }
            if(y<239) {
                if(x>=0)fb[320*(y+1)+x]=c;
                if(x<319)fb[320*(y+1)+x+1]=c;
            }
        }
    }
}

static void paint(const Reference *f,unsigned index,uint16_t *fb,FxPoint from,FxPoint to) {
    const uint8_t *frame=reference_frame(f,index);
    if(!frame || !fb)return;
    int dir=to.x==from.x?((f->actor&1)?-1:1):(to.x>from.x?1:-1);
    // Self-target scripts retain the original canvas around the user.
    if(f->actor==f->target)to=(FxPoint){from.x+dir*184,from.y-104};
    int extra_x=to.x-from.x-dir*184,extra_y=to.y-from.y+104;
    // One precomputed weight per tile from BattleAnimOAMUpdate's X pivot.
    // Even during a camera pan, every tile in a graphic gets the same shift.
    const uint8_t *anchor=frame+HEADER+frame[9]*4;
    // Reverse OAM order leaves the earliest sprite at the front.
    for(int i=frame[9]-1;i>=0;i--) {
        const uint8_t *obj=frame+HEADER+4*i;
        if(obj[3]>=f->tiles)continue;
        // The gray THUNDERBOLT_CORE was a flashing mask over a flat
        // portrait. Its active frames now drive the RSP's two arcs.
        // Keep all original sparks, palette changes and effect timing.
        if(f->move==BD_THUNDERBOLT && (obj[2]&7)==2)continue;
        int x=obj[0]+4,y=obj[1]+4;
        int px=from.x+2*(x-44)*dir+extra_x*anchor[i]/64-8;
        int py=from.y+2*(y-100)+extra_y*anchor[i]/64-8;
        // Waves travel across the whole display independently of the user.
        if(f->move==BD_SURF || f->move==BD_WHIRLPOOL) {
            px=(obj[0]-8)*2;
            py=(obj[1]-16)*2+16;
            if(dir<0)px=304-px;
        }
        cell(fb,f->data+obj[3]*TILE_BYTES,px,py,obj[2]^(dir<0?32:0));
    }
}

static uint16_t pixels[320*240];
static uint32_t checksum;
static unsigned visible, traced, sounds, shake, cries;
static void check(int key,int id,bool charge) {
    MoveFx f;
    assert(move_fx_start(&f,id,0,1,charge));
    assert(f.seconds>0 && f.seconds<=3.25f);
    assert(f.strike>=0 && f.strike<=f.seconds && f.strike==move_fx_impact(&f));
    assert(!charge || move_fx_mesh(&f)==FX_PARTICLES ||
           ((move_fx_path(id)==PATH_FLY || move_fx_path(id)==PATH_DIG) && move_fx_mesh(&f)==FX_TRAVEL));
    memset(pixels,0,sizeof(pixels));
    Reference ref=reference(key,&f);
    int cues=0,last=-1;
    uint8_t skipped=0;
    unsigned best=0;
    bool moved=false;
    for(int i=0;i<f.frames;i++) {
        float u=(i+.25f)*f.seconds/f.frames;
        const uint8_t *p=move_fx_frame(&f,u);
        const uint8_t *raw=reference_frame(&ref,i);
        assert(p && raw && !memcmp(p,raw,HEADER));
        unsigned n=0,core=0;
        for(int j=0;j<raw[9];j++) {
            const uint8_t *o=raw+HEADER+4*j;
            assert(o[3]<ref.tiles && raw[HEADER+4*raw[9]+j]<=64);
            if((unsigned)(o[0]-105)<55 && (unsigned)(o[1]-13)<63)n++;
            core+=(o[2]&7)==2;
        }
        assert(p[FX_CONTACT]==n && p[FX_BOLT_CORE]==core && p[FX_OBJECTS]==raw[9]);
        if(core)core_frames++;
        if(n && n*2>=best)last=i;
        if(n>best)best=n;
        int sound=move_fx_sound(&f,u);
        assert(sound==raw[8] && move_fx_sound(&f,u)==0);
        if(raw[8] && skipped!=255)skipped=raw[8];
        if(sound==255)cries++;
        if(sound)cues++;
        FxPoint a={74,151},b={219,90};
        paint(&ref,i,pixels,a,b);
        paint(&ref,i,pixels,b,a);
        // Every edge, with partial and completely clipped tiles.
        paint(&ref,i,pixels,(FxPoint){-1,-1},(FxPoint){319,239});
        paint(&ref,i,pixels,(FxPoint){320,0},(FxPoint){0,240});
        FxPoint v=move_fx_shake(&f,u);
        if(v.x || v.y)moved=true;
        for(int side=0;side<4;side++) {
            FxPose pose=move_fx_pose(&f,side,u);
            assert(isfinite(pose.x) && isfinite(pose.y) && isfinite(pose.z));
            assert(isfinite(pose.angle) && pose.scale>0);
        }
    }
    float end=(last+1)*f.seconds/f.frames;
    bool wave=move_fx_mesh(&f)==FX_BREAKER || move_fx_mesh(&f)==FX_WHIRL;
    float strike=wave?.78f*f.seconds:last<0?.73f*f.seconds:end-fminf(.24f,end*.23f);
    assert(f.strike==(f.frames<2?0:fmaxf(f.seconds-.53f,fminf(f.seconds,fmaxf(.12f,strike)))));
    assert(f.cursor==f.frames);
    // Missing all the intermediate frames must preserve cry precedence.
    f.cursor=0;
    assert(move_fx_sound(&f,f.seconds)==skipped && f.cursor==f.frames);
    assert(!move_fx_frame(&f,-.1f) && !move_fx_frame(&f,f.seconds));
    if(moved)shake++;
    if(id==BD_EARTHQUAKE)assert(moved);
    // IslandWalker starts the six animation palettes at object slot 2.
    // Thunderbolt alternates gray/yellow and their lightened phases.
    if(id==BD_THUNDERBOLT) {
        bool yellow=false,gray=false,lit=false;
        for(unsigned t=0;t<ref.tiles;t++) {
            const uint8_t *q=ref.data+t*24+18;
            unsigned c=(q[0]<<8)|q[1];
            yellow|=c==((31<<11)|(31<<6)|(7<<1)|1);
            gray|=c==((25<<11)|(25<<6)|(25<<1)|1);
            lit|=c==65535;
        }
        assert(yellow && gray && lit);
    }
    if(id==BD_EMBER)assert(f.frames==31 && cues==4 && ref.tiles!=0);
    if(ref.tiles) {
        int j=0;
        while(j<320*240 && !pixels[j])j++;
        assert(j<320*240);
        visible++;
    }
    // Hash both directions and clipped edges in pixel order, independent of host byte order.
    for(unsigned i=0;i<320*240;i++)checksum=(checksum^pixels[i])*16777619u;
    sounds+=cues;
    traced++;
}

// Four 8x8 tiles at the positions used by Trick Room's travelling square.
// Compress the space between battlers and raise the far end, then mirror.
// A per-tile camera adjustment would leave either holes or an overlap.
static void connected(void) {
    uint8_t sheet[56]={0};
    for(int i=0;i<8;i++)sheet[2*i]=255;
    sheet[18]=sheet[19]=255;
    uint8_t *frame=sheet+26;
    frame[9]=4;
    for(int i=0;i<4;i++) {
        frame[10+4*i]=72+8*(i%2);
        frame[11+4*i]=64+8*(i/2);
        frame[26+i]=22;
    }
    Reference f={.data=sheet,.move=BD_TRICK_ROOM,.bytes=sizeof(sheet),.frames=1,.tiles=1,
              .actor=0,.target=1};
    for(int side=0;side<=1;side++) {
        memset(pixels,0,sizeof(pixels));
        FxPoint from={side?248:72,148},to={side?126:194,92};
        paint(&f,0,pixels,from,to);
        int left=side?181:107;
        for(int y=0;y<240;y++)for(int x=0;x<320;x++)
            assert((pixels[y*320+x]!=0)==((unsigned)(y-92)<32 && (unsigned)(x-left)<32));
    }
    f.bytes--;
    assert(!reference_frame(&f,0));
}
int main(void) {
    connected();
    MoveFx f;
    assert(!move_fx_start(&f,0,0,1,false) && !move_fx_start(&f,570,0,1,false));
    assert(!move_fx_start(&f,1,255,1,false) && !move_fx_start(&f,1,0,-1,false));
    art=fopen("art/moves.bin","rb");
    uint8_t head[16];
    assert(art && fread(head,1,16,art)==16 && !memcmp(head,"IWM2",4));
    assert(u16(head+4)==BD_NUM_ATTACKS && u16(head+6)==8);
    for(int i=1;i<=BD_NUM_ATTACKS;i++)check(i,i,false);
    const int variants[]={13,19,76,91,130,143,289,338};
    for(int i=0;i<8;i++) {
        assert(move_fx_has_charge(variants[i]));
        check(BD_NUM_ATTACKS+1+i,variants[i],true);
    }
    fclose(art);
    printf("Source parity: %u intervals, %u frames (%u with palette 2), %u bytes max\n",
           intervals,pairs,core_frames,peak);
    assert(intervals==69766 && pairs==35026 && peak==2208 && core_frames==13780);
    assert(visible==560 && traced==577 && shake==144 && sounds==2975 && cries==6);
    assert(checksum==0x676b05d7u);
    unsigned match[5]={0};
    for(unsigned i=1;i<=251;i++)for(int j=1;j<=251;j++) {
        int s=i==151?BD_MEW:i==201?BD_UNOWN:i>201?i-2:i>151?i-1:i;
        match[move_action(s,j)]++;
    }
    assert(match[0]==4246 && match[1]==28824 && match[2]==9842 && match[3]==10863 && match[4]==9226);
    assert(move_action(BD_CHIKORITA,BD_POUND)==FX_FIRST);
    assert(move_action(BD_CHARMANDER,BD_EMBER)==FX_EXTRA);
    assert(move_action(BD_WINGULL,BD_POUND)==FX_AUTO);
    assert(move_action(BD_MEW,BD_BEAT_UP+1)==FX_AUTO);
    assert(move_action(BD_CHARMANDER,BD_TACKLE)==FX_FIRST);
    assert(move_action(BD_CHARMANDER,BD_QUICK_ATTACK)==FX_SECOND);
    assert(move_action(BD_BUTTERFREE_VALENCIA,BD_GUST)==move_action(BD_BUTTERFREE,BD_GUST));
    assert(move_fx_start(&f,BD_EMBER,1,0,false));
    assert(move_fx_sound(&f,f.seconds)==80 && f.cursor==f.frames);
    printf("Replayed %u clips (%u sprite, %u shake), %u sounds including %u cries, 63001 body selectors\n",
           traced,visible,shake,sounds,cries);
    return 0;
}
