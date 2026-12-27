#include "scene.h"
#include "score_archive.h"
#include "cries.h"
#include "rustle.h"
#include "skate_audio.h"
#include <math.h>

// All game mixing runs between completed frames. Keep those RSP commands
// in the regular queue. Switching priority for every short MIDI event can
// strand a pending high-priority request on the ParaLLEl RSP. Preserve the
// normal SDK behavior everywhere outside this synchronous mixer call.
static bool mixing;
static uint32_t mix_fence[4] __attribute__((aligned(16)));
void __real_rspq_highpri_begin(void);
void __real_rspq_highpri_end(void);
void __real_rspq_highpri_sync(void);
void __wrap_rspq_highpri_begin(void) {
    if (!mixing) __real_rspq_highpri_begin();
}
void __wrap_rspq_highpri_end(void) {
    // The mixer may split a poll at every note boundary. Publish the
    // command tail and its completion token together at the final sync.
    if(!mixing)__real_rspq_highpri_end();
}
void __wrap_rspq_highpri_sync(void) {
    if (mixing) {
        // Keep this synchronous with sample-buffer reuse. The RSP queue
        // starts DMEM with its immutable vector shifts (80 40 20 ...).
        // One ordered DMA after the mix gives us a completion marker
        // independent of any SP interrupt raised in the display pass.
        volatile uint32_t *ready=UncachedAddr(mix_fence);
        ready[0]=0;
        MEMORY_BARRIER();
        rspq_dma_to_rdram(mix_fence,0,8,false);
        rspq_flush();
        RSP_WAIT_LOOP(200) {
            if(ready[0])break;
        }
    }
    else __real_rspq_highpri_sync();
}

// Each player owns eight MIDI channels. The two players alternate for
// crossfades, independent of how many arrangements are on the cartridge.
enum { VOICES=18, RATE=22050, FADE=RATE/3, MAX_FRAMES=512 };
typedef struct {
    ScoreFile file;
    int base, cue;
    Score score;
    MidiEvent event;
    int gain;
    uint32_t frames,attack[8];
    uint8_t velocity[8];
    bool active,finished;
} Music;
static Music tracks[2];
static sf64_synth_t *synth;
static midi_target_t *controls;
static int current=-1;
static bool muted;
static unsigned starving;
static int request,sea;
static bool fast_rustle;
static SkateVoice skate;
static short music[MAX_FRAMES*2] __attribute__((aligned(16)));

static int play_notes(void *arg) {
    Music *m=arg;
    do {
        MidiEvent e=m->event;
        if (!e.status) {
            // End of a single fanfare. Returning zero cancels this mixer
            // event. Let its envelopes decay until the cue changes.
            m->finished=true;
            return 0;
        }
        // Split the 16 MIDI channels into two groups. Move percussion
        // to slot 7 in each group and explicitly select GM drum bank 128.
        int source=e.status&15;
        assert(source<=6 || source==9);
        int ch=m->base+(source==9?7:source);
        switch (e.status>>4) {
        case 8: sf64_synth_note_off(synth,ch,e.key); break;
        case 9: {
            if(e.value && (unsigned)(ch-m->base)<8) {
                m->attack[ch-m->base]=m->frames;
                m->velocity[ch-m->base]=e.value;
            }
            uint32_t id=sf64_synth_note_on(synth,ch,e.key,e.value);
            assert(id || !e.value);
            break;
        }
        case 11:
            // RPN 0,0 (CC101/100, then 6/38) sets bend sensitivity.
            // Leave expression exclusively to the crossfade envelopes.
            if (e.key==7 || e.key==10 || e.key==101 || e.key==100 ||
                e.key==6 || e.key==38)
                controls->ops->control_change(controls,ch,e.key,e.value,m->frames);
            break;
        case 14:
            sf64_synth_set_pitch_bend(synth,ch,score_wheel(e));
            break;
        case 12: {
            bool ok=sf64_synth_set_program(synth,ch,source==9?128:0,e.key);
            assert(ok);
            break;
        }
        }
        m->event=score_next(&m->score);
    } while (!m->event.delay);
    return m->event.delay;
}

static void expression(Music *m,int value) {
    for (int ch=m->base;ch<m->base+8;ch++) sf64_synth_set_expression(synth,ch,value);
}

static void envelopes(void *arg,int samples) {
    (void)arg;
    sf64_synth_process(synth,samples);
    for (int i=0;i<2;i++) {
        Music *m=&tracks[i];
        if (!m->active) continue;
        m->frames+=samples;
        bool audible=i==current && !muted;
        if (m->gain==(audible?FADE:0)) continue;
        m->gain+=audible?samples:-samples;
        if (m->gain<0) m->gain=0;
        if (m->gain>FADE) m->gain=FADE;
        // SF64 squares CC11. Compensate so linear fades overlap evenly.
        expression(m,(int)(127.f*sqrtf(m->gain/(float)FADE)+.5f));
    }
}

// Each crossfade player owns one aligned score page. Read from the cartridge
// only on a page boundary, a repeat or a change of score. A second player
// must never invalidate the first player's currently scheduled note.
static const uint8_t *score_page(void *ctx,size_t offset,size_t bytes) {
    Music *m=ctx;
    return score_file_page(&m->file,offset,bytes);
}

static void retire(Music *m) {
    if (!m->finished) mixer_remove_event(play_notes,m);
    for (int ch=m->base;ch<m->base+8;ch++) {
        sf64_synth_mute_channel(synth,ch,true);
        // Reset just this player's pitch, range and other controllers
        // after its last voice stops, leaving the other channels intact.
        controls->ops->control_change(controls,ch,121,0,m->frames);
        sf64_synth_mute_channel(synth,ch,false);
    }
    m->active=false;
    m->gain=0;
}

static void select_music(int cue,bool audition,bool replay) {
    bool once=cue==MUSIC_OPENING || cue==MUSIC_TITLE || cue==MUSIC_HEAL || (cue>=MUSIC_MEDAL_NONE && cue<=MUSIC_MEDAL_PLATINUM);
    // Reversing direction near a map seam should reverse the fade rather
    // than restart the intro. A third request waits for a vacant player.
    for(int i=0;i<2;i++) if(tracks[i].active && tracks[i].cue==cue) {
        if(once && (replay || i!=current)) {
            retire(&tracks[i]);
            break;
        }
        current=i;
        return;
    }
    // The Music Room can silence the old player before requesting
    // the next cue. Do not fade out the new song's opening attack.
    bool fanfare=cue==MUSIC_TRAINER_VICTORY || cue==MUSIC_GYM_VICTORY || cue==MUSIC_WILD_VICTORY;
    bool full=current<0 || (!muted && (once || fanfare ||
        (audition && !tracks[0].gain && !tracks[1].gain)));
    if(tracks[0].active && tracks[1].active)return;
    current=tracks[0].active?1:0;
    Music *m=&tracks[current];
    m->cue=cue;
    m->frames=0;
    for(int i=0;i<8;i++)m->velocity[i]=0;
    assert((unsigned)cue<MUSIC_COUNT);
    bool opened=score_file_open(&m->file,dfs_rom_addr("scores.bin"),dfs_rom_size("scores.bin"),cue,MUSIC_COUNT);
    assert(opened);
    if(!opened)return;
    score_stream(&m->score,score_page,m,m->file.size,audio_get_frequency());
    m->event=score_next(&m->score);
    m->active=true;
    m->finished=false;
    m->gain=full?FADE:0;
    expression(m,full?127:0);
    mixer_add_event(m->event.delay,play_notes,m);
}

static void stop_faded(void) {
    for (int i=0;i<2;i++) {
        Music *m=&tracks[i];
        if (!m->active || i==current || m->gain) continue;
        retire(m);
    }
}

unsigned audio_starves(void) {return starving;}

static inline int16_t limit(int sample) {
    return sample<-32768?-32768:sample>32767?32767:sample;
}

// The mixer writes a cached scratch buffer by DMA. Mix the little procedural
// effects and surf into the uncached AI output only after the RSP has finished.
// The mixer is idle until the opening cue or a skip. Borrow its aligned
// input page to stream the studio credit at half rate.
#include "current.h"
static pi_addr_t current_rom;
static unsigned current_bytes;
static CurrentStream ocean;
static int current_prev;
static bool current_active;
static bool current_refill(CurrentStream *s) {
    if(!current_bytes)return false;
    unsigned bytes=current_bytes<sizeof(music)?current_bytes:sizeof(music);
    data_cache_hit_invalidate(music,bytes);
    dma_wait_finished(dma_read_async(music,current_rom,bytes));
    current_bytes-=bytes;
    current_rom+=bytes;
    s->p=(uint8_t *)music;
    s->end=s->p+bytes;
    return true;
}
void sound_current(bool active) {
    if(current_active==active)return;
    current_active=active;
    if(active) {
        current_rom=dfs_rom_addr("current.dpc");
        current_bytes=dfs_rom_size("current.dpc");
        assert(current_rom && current_bytes && !(current_bytes&15));
        ocean=(CurrentStream){.left=CURRENT_FRAMES};
        current_prev=0;
    }
}
static void current_block(short *out,int count) {
    assert(!(count&1) && count<=MAX_FRAMES);
    for(int i=0;i<count/2;i++) {
        int y=current_next(&ocean);
        out[0]=out[1]=(current_prev+y)/2;
        out[2]=out[3]=y;
        current_prev=y;
        out+=4;
    }
}
static void fill(short *out,int count) {
    if(current_active) {
        current_block(out,count);
        return;
    }
    // AI buffers are eight-byte aligned. Write one big-endian stereo
    // frame per uncached store instead of crossing the bus twice.
    typedef uint32_t Stereo __attribute__((may_alias));
    Stereo *dst=(Stereo *)out;
    static unsigned noise=1,age,kind,tidal;
    static int wash,room;
    static int16_t delay[2048];
    static unsigned write;
    stop_faded();
    data_cache_hit_invalidate(music,sizeof(music));
    mixing=true;
    mixer_poll(music,count);
    mixing=false;
    const int16_t *effect=sfx_block(music,count);
    cry_mix(music,count);
    static Rustle brush;
    bool skateboard=skate.level || skate.goal || skate.impact;
    if (request) {
        kind=request; request=0; age=0;
        if(kind==RUSTLE)rustle_start(&brush,noise,fast_rustle);
    }
    // 512 samples per buffer. The surf changes by one volume step per
    // 1024 samples, so a single triangle sample is enough for this block.
    int volume=sea?sea+(int)(tidal<32768?tidal:65535-tidal)/1024:0;
    tidal=(tidal+count)&65535;
    for (int i=0;i<count;i++) {
        noise=noise*1664525u+1013904223u;
        int sample=(int)(noise>>16)-32768;
        wash+=(sample-wash)>>4;
        int v=wash*volume>>10;
        // A shortcut can interrupt the prelude at any sample.
        if(current_prev) {
            v+=current_prev;
            current_prev=current_prev*15/16;
        }
        if(skateboard)v+=skate_next(&skate,sample);
        if (effect) v+=effect[i];
        if (kind==STEP || kind==SPLASH) {
            v+= (kind==STEP?wash:sample/3)*(int)(1200-age)/10800;
            if (++age>=1200) kind=0;
        } else if (kind==RUSTLE) {
            v+=rustle_next(&brush,age,sample);
            if (++age>=(unsigned)(brush.delay+brush.tail)) kind=0;
        }
        // Low-passed reflections at 21, 39 and 63 ms, shared by both
        // scores. Footsteps and the menu stay clear of this delay line.
        int l=music[2*i],r=music[2*i+1];
        int a=delay[(write-463)&2047],b=delay[(write-860)&2047];
        int c=delay[(write-1389)&2047];
        room+=(((l+r)>>1)+(c>>2)-room)>>1;
        delay[write]=limit(room);
        write=(write+1)&2047;
        int wet=2*(a+b+c);
        uint16_t left=limit(v+l+((wet+a)>>5));
        uint16_t right=limit(v+r+((wet+b)>>5));
        *dst++=((uint32_t)left<<16)|right;
    }
}

// Report what the sequencer is actually playing, even while a third
// request waits for one of the two crossfade slots. These are decaying
// note velocities, independent of the volume of the sound effects.
MusicView sound_track(void) {
    MusicView view={0};
    if(current<0)return view;
    const Music *m=&tracks[current];
    view.cue=m->cue;
    view.elapsed=m->frames/audio_get_frequency();
    view.loops=m->finished?1:m->score.loops;
    for(int i=0;i<8;i++) {
        unsigned age=m->frames-m->attack[i];
        if(age<RATE/3 && m->velocity[i] && m->gain>0)
            view.notes[i]=m->velocity[i]*(RATE/3-age)/(RATE/3)*m->gain/FADE;
    }
    return view;
}
void sound_title(unsigned cue,char dest[32]) {
    static const char *const scores[]={
#define CUE(tag,title,source) title,
#include "scores.def"
#undef CUE
    };
    _Static_assert(sizeof(scores)/sizeof(scores[0])==MUSIC_COUNT,"Music cue mismatch");
    const char *s=cue<MUSIC_COUNT?scores[cue]:"";
    int i=0;
    while(i<31 && s[i] && s[i]!='.') {
        dest[i]=s[i]=='-'?' ':s[i];i++;
    }
    dest[i]=0;
}
void sound_init(void) {
    // Leave enough queued samples for a cold start of the outdoor
    // renderer and a score crossfade in the same video interval.
    audio_init(RATE,AUDIO_INIT_LATENCY_MS(125));
    assert(audio_get_buffer_length()<=MAX_FRAMES);
    data_cache_hit_invalidate(mix_fence,sizeof(mix_fence));
    mixer_init(VOICES);
    mixer_set_vol(1.85f);
    for (int i=0;i<VOICES;i++) mixer_ch_set_limits(i,16,60000,0);
    sf64_bank_t *bank=sf64_load("rom:/IslandWalker64.sf64");
    synth=sf64_synth_create(bank);
    controls=sf64_synth_midi_target(synth);
    sf64_synth_set_channels(synth,0,VOICES,MIXER_PRIORITY_MUSIC);
    for (int i=0;i<2;i++) tracks[i].base=8*i;
    mixer_add_soft_event(envelopes,NULL);
}

static bool started;

static void refill(void) {
    int needed=audio_get_num_buffers()-audio_get_queued_buffers();
    while (needed-- > 0 && audio_can_write()) {
        fill(audio_write_begin(),audio_get_buffer_length());
        audio_write_end();
    }
}

// The PI is idle between cartridge page commands. Top up the same mixer
// there without consuming frame events a second time.
void sound_service(void) {
    if(!started)return;
    if(!audio_get_queued_buffers())starving++;
    refill();
}

void sound_update(const Game *g) {
    if (started && !audio_get_queued_buffers()) starving++;
    muted=g->mute_music;
    // The nurse stops the score while loading the machine. Release the
    // previous player normally and keep the user's mute preference intact.
    // Silence can also belong to a map (Fukuhara's past).
    int cue=island_music(g);
    if(cue==MUSIC_NONE || (g->cue==MUSIC_NONE && !g->audition))current=-1;
    else select_music(cue,g->audition!=0,g->replay_music);
    sea=g->audition?0:g->sailing?65:15;
    skate_frame(&skate,g);
    if (g->cry) cry_start(g->cry);
    if ((!g->mount.skating && g->sound==STEP) || g->sound==SPLASH || g->sound==RUSTLE) {
        request=g->sound;
        fast_rustle=g->speed>WALK_SPEED+.7f;
    }
    if (g->sound==GOT) sfx_start(SFX_ITEM);
    if (g->overlay_sfx) sfx_start(g->overlay_sfx);
    if (g->sfx) sfx_start(g->sfx);
    else if (g->sound==OPEN) sfx_start(SFX_MENU);
    else if (g->sound==PING) sfx_start(SFX_READ_TEXT_2);
    refill();
    started=true;
}
