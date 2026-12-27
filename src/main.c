#include "scene.h"
#include "adventure.h"
#include "departure.h"
#include "monsters.h"
#include <math.h>
#include "passage.inc"

static volatile uint32_t title_fields;
static void title_tick(void) {title_fields++;}

int main(void) {
    debug_init_isviewer();
    // Do this before opening a save, starting the mixer or requesting
    // world pages. Base consoles have room only for the small notice.
    if(get_memory_size()<8*1024*1024) {
        // This picture never changes. Reserve one 150 KiB framebuffer
        // so even the base console has room below libdragon's 64 KiB stack.
        display_init(RESOLUTION_320x240,DEPTH_16_BPP,1,GAMMA_NONE,FILTERS_RESAMPLE);
        surface_t *frame=display_get();
        hud_memory_pak(frame);
        display_show(frame);
        for(;;)wait_ms(250);
    }
    display_init(RESOLUTION_320x240,DEPTH_16_BPP,3,GAMMA_NONE,FILTERS_RESAMPLE);
    // The RDK schedules completed frames on the VI. Keeps gameplay,
    // audio and UI in the same cadence without burning extra CPU time.
    display_set_fps_limit(fminf(30.f,display_get_refresh_rate()*.5f));
    joypad_init();
    bool hardware=rtc_init();
    time_t boot=time(NULL);
    uint32_t clock_tick=TICKS_READ();
    if (boot==(time_t)-1) { hardware=false; boot=0; }
    rdpq_init();
    static Game game;
    static Adventure journey;
    const SaveDevice *cartridge=save_cartridge();
    SaveMenu saves={.info=save_probe(cartridge)};
    TransferMenu link={0};
    transfer_boot(&link,cartridge);
    start_game(&game);
    game.clock.hardware=hardware;
    island_sync(&game.clock,boot,boot);
    // Derive the save timestamp from the same ticks as the clock face,
    // so repeated restarts cannot accumulate a one-second rounding error.
    int64_t date=(int64_t)boot-game.clock.source;
    int prev_source=game.clock.source;
    adventure_init(&journey,&game,(uint32_t)boot^clock_tick);
#if defined(IW_DEPARTURE) || defined(IW_FIELD)
    adventure_quick(&journey,&game);
#else
    story_open(&journey,&game);
#endif
#ifdef IW_DEPARTURE
    departure_start(&game);
#endif
    scene_init();
    hud_init();
    while (!scene_prime(&game)) {}
    static Passage pass;
    sound_init();
#ifndef IW_RMG
    // RMG's cached interpreter can mis-schedule an interrupted SI wait.
    // That build uses the SDK's single-thread polling paths.
    kernel_init();
#endif
    TitleFilm film={.t=-CURRENT_TIME,.launch=-1,.active=journey.mode==PLAY_TITLE};
    FilmShot previous_shot=FILM_OFF;
    float field_seconds=1.f/display_get_refresh_rate();
    uint32_t film_clock=0;
    if(film.active)register_VI_handler(title_tick);
    bool first_frame=true;
    uint32_t last=TICKS_READ();
    for (;;) {
        surface_t *frame=display_get();
        uint32_t now=TICKS_READ();
        float dt=(now-last)/(float)TICKS_PER_SECOND;
        last=now;
        // Real console ticks run through travel, menus and dialogue. Use
        // the raw unsigned interval, independent of the simulation dt cap.
        island_tick(&game.clock,now-clock_tick,TICKS_PER_SECOND);
        clock_tick=now;
        if(game.clock.source<prev_source)date+=DAY_SECONDS;
        prev_source=game.clock.source;
        joypad_poll();
        joypad_inputs_t in=joypad_get_inputs(JOYPAD_PORT_1);
        joypad_buttons_t b=in.btn, p=joypad_get_buttons_pressed(JOYPAD_PORT_1);
        Controls input={
            .orbit=b.c_right-b.c_left, .tilt=b.c_down-b.c_up, .zoom=b.l-b.r,
            .shortcut=b.l && b.r && (p.l || p.r),
            .camera_hold=b.l, .camera_next=p.r, .rise=b.r, .descend=b.z,
            .reset=p.z, .fast=b.b, .reel=b.a, .action=p.a, .start=p.start, .cancel=p.b,
            .team=p.c_up, .bag=p.c_down, .toggle_music=p.c_right, .edit_time=p.c_left,
            .phase_step=p.d_right-p.d_left, .hour_step=p.r-p.l, .minute_step=b.d_up-b.d_down,
            .next=p.d_down||p.d_right||p.r, .prev=p.d_left||p.d_up||p.l
        };
        movement_input(&input,in.stick_x,in.stick_y,b.d_right-b.d_left,b.d_up-b.d_down,b.b || start_auto_run(&journey,&game));
        float cut_dt=fminf(.052f,fmaxf(.001f,dt));
        // Keep film time locked to the one-shot recordings. The cap on
        // movement dt only applies to simulation, never to the music.
        bool film_visible=journey.mode==PLAY_TITLE && !link.page && !saves.page && !pass.phase;
        if(film_visible && !film.active) {
            film=(TitleFilm){.active=true,.t=TITLE_START+1,.launch=-1};
            register_VI_handler(title_tick);
            film_clock=title_fields;
        }
        if(film_visible) {
            // Keep the music on the VI timebase even on emulators that
            // run the CPU counter faster than the video and audio clocks.
            uint32_t fields=title_fields;
            bool proceed=film_step(&film,&input,(fields-film_clock)*field_seconds);
            film_clock=fields;
            if(proceed) {
                game.cue=MUSIC_LAB;
                film.t=TITLE_START+1;
                film.launch=-1;
            }
        }
        if (!pass.phase || (pass.phase==PASS_CONTINUE && pass.elapsed>0)) {
            bool was_map=game.map,was_room=journey.mode==PLAY_ROOM;
            int old_area=game.area;
            bool on_foot=journey.mode==PLAY_FIELD && !was_map && !on_excursion(&game);
            bool was_pond=journey.pond.phase!=POND_OFF;
            bool was_title=journey.mode==PLAY_TITLE;
            bool shopping=journey.mode==PLAY_BOUTIQUE;
            bool was_yambera=journey.mode==PLAY_YAMBERA;
            int town_room=journey.yambera.room;
            int old_view=on_excursion(&game)?game.mount.kind:RIDE_NONE;
            int underwater=old_view==RIDE_DIVE?game.mount.place:-1;
            bool was_duel=journey.mode==PLAY_BATTLE && !journey.duel.demo;
            int room=journey.story.room;
            bool approach=journey.mode==PLAY_FIELD && !was_map && input.action &&
                          !journey.pack.screen && game.dialog<0 && !saves.page;
            if(approach)pass.from=game;
            if (game.clock.editing) input.zoom=0;
            float step=fminf(.125f,fmaxf(dt,.001f));
            int64_t stamp=hardware?date+game.clock.source:-1;
            if(!transfer_input(&link,transfer_cartridge(),cartridge,&saves,&journey,&game,input,step,stamp) &&
               !save_input(&saves,cartridge,&journey,&game,input,step,stamp))
                adventure_update(&journey,&game,input,step);
            if(was_title && journey.mode!=PLAY_TITLE)hud_release_title();
            bool doorway=(was_room && (journey.mode==PLAY_FIELD ||
                             (journey.mode==PLAY_ROOM && room!=journey.story.room))) ||
                            (approach && (journey.mode==PLAY_ROOM || game.sfx==SFX_EXIT_BUILDING ||
                                          (game.area==NAVEL_GYM && game.sfx==SFX_HIT_END_OF_EXP_BAR)));
            bool chart=was_map && !game.map && game.sound==OPEN && journey.mode==PLAY_FIELD;
            if(shopping!=(journey.mode==PLAY_BOUTIQUE)) {
                passage_begin(&pass,&journey,!shopping && approach);
            } else if(was_yambera!=(journey.mode==PLAY_YAMBERA) ||
               (was_yambera && town_room!=journey.yambera.room)) {
                if(was_yambera && journey.mode!=PLAY_YAMBERA)scene_yambera_leave();
                passage_begin(&pass,&journey,false);
            } else if(was_title && (saves.resumed || journey.mode==PLAY_FIELD)) {
                // Continue and Field Test warm the destination under the
                // same fade as a Sea Map arrival, including indoor saves.
                passage_begin(&pass,&journey,false);
                if(saves.resumed)pass.seconds=.115f;
            } else if(was_duel && journey.mode!=PLAY_BATTLE) {
                // The duel has already closed to black behind its last prompt.
                pass.phase=PASS_LOAD;
                pass.elapsed=0;
                pass.outside=journey.mode==PLAY_FIELD && !on_excursion(&game);
            } else if(was_pond!=(journey.pond.phase!=POND_OFF) && journey.mode==PLAY_FIELD && !journey.transition) {
                passage_begin(&pass,&journey,false);
                pass.outside=was_pond;
            } else if(underwater>=0 && game.mount.kind==RIDE_DIVE && game.mount.place!=underwater) {
                passage_begin(&pass,&journey,false);
                pass.outside=false;
            } else if(old_view!=(on_excursion(&game)?game.mount.kind:RIDE_NONE)) {
                if(old_view==RIDE_DIVE)monsters_keep_field(4); // Retire the school before priming land.
                passage_begin(&pass,&journey,false);
                pass.outside=!on_excursion(&game);
            } else if(on_foot && journey.mode==PLAY_FIELD && old_area!=game.area &&
                      (old_area>=FUKUHARA_1F || game.area>=FUKUHARA_1F) &&
                      !on_excursion(&game)) {
                // A ladder, ice fall or scripted warp can change rooms
                // without a door button or even a change of terrain bank.
                bool time_travel=(game.area==FUKUHARA_PAST && old_area==FUKUHARA_2F) ||
                    (old_area==FUKUHARA_2F_PAST && game.area==FUKUHARA_2F);
                passage_begin(&pass,&journey,false);
                if(time_travel) {pass.phase=PASS_LOAD;pass.glow=true;}
            } else if(doorway || chart)
                passage_begin(&pass,&journey,approach && journey.mode==PLAY_ROOM &&
                              pass.from.district==game.district);
            // Walking a continuous shore never uses the doorway fade.
            if((!pass.phase || pass.phase==PASS_CONTINUE) && journey.mode==PLAY_FIELD &&
               (game.crossing || was_room))
                while(!scene_prime(&game))sound_service();
            // An indoor arrival (e.g. after a blackout) has no outdoor view
            // to prime yet. Do not leave saving blocked until the next exit.
            if(journey.mode==PLAY_FIELD || journey.mode==PLAY_ROOM)game.crossing=false;
        } else {
            game.sound=SILENT;
            game.sfx=game.overlay_sfx=SFX_NONE;
            game.cry=0;
        }
        if(film.active && journey.mode!=PLAY_TITLE) {
            unregister_VI_handler(title_tick);
            film.active=false;
        }
        film_visible=film.active && !link.page && !saves.page && !pass.phase;
        FilmShot shot=film_visible?film_shot(film.t):FILM_OFF;
        if(shot!=previous_shot) {
            if(previous_shot!=FILM_OFF)monsters_unload();
            previous_shot=shot;
        }
        if(film_visible) {
            game.cue=film_music(film.t);
            if(film.launch==0)game.cry=BD_MARILL;
        }
        sound_current(film_visible && film.t<0);
        hud_frame(journey.menu.frame);
        if (!first_frame) sound_update(&game);
        if(journey.mode!=PLAY_BOUTIQUE)
            actor_outfit(journey.mode==PLAY_TITLE?OUTFIT_BASE:journey.wardrobe.equipped,false);
        if(link.page) {
            hud_transfer(&link,&journey,frame);
            goto present;
        }
        if(film_visible) {
            scene_film(&game,frame,&film);
            hud_film(frame,&film,saves.info.status==SAVE_VALID);
            if(shot==TITLE_SEA && film.launch<0 && film.t>=TITLE_CHOICES)
                hud_save(&saves,&journey,&game,frame);
            goto present;
        }
        if (pass.phase==PASS_LEAVE || pass.phase==PASS_LOAD) {
            passage_close(&pass,&game,frame,cut_dt,saves.resumed);
            goto present;
        } else if(journey.mode==PLAY_BOUTIQUE) {
            boutique_scene(&game,frame,&journey.boutique,journey.boutique.angle);
            boutique_hud(frame,&journey.boutique,&journey.wardrobe,journey.rewards.money);
        } else if(journey.trials.show_case || (journey.mart.active && journey.mode==PLAY_FIELD)) {
            // Salutations and farewells overlay the island. Refresh the
            // field here so backing out never leaves a stale Buy screen.
            if(journey.mart.active &&
               (journey.mart.screen==MART_GREETING || journey.mart.screen==MART_GOODBYE))
                scene_draw(&game,frame);
            hud_story(&game,&journey,frame);
        } else if(journey.views.active) {
            hud_key_views(&journey,&game,frame);
        } else if(journey.pack.screen) {
            hud_pack(&journey.pack,journey.female,journey.seconds,frame);
        } else if(journey.transition>0) {
            scene_transition(&game,&journey,frame);
        } else if(journey.mode==PLAY_FIELD && journey.pond.phase) {
            scene_pond(&game,&journey,frame);
            hud_pond(&journey,frame);
        } else if(journey.mode==PLAY_FIELD && on_excursion(&game)) {
            scene_excursion(&game,frame);
            hud_draw(&game,frame);
        } else if(journey.mode==PLAY_YAMBERA) {
            scene_yambera(&game,&journey.yambera,frame);
            hud_story(&game,&journey,frame);
            if(journey.yambera.event.fade>0)passage_shade(frame,journey.yambera.event.fade);
        } else if(journey.mode==PLAY_RECORDS) {
            hud_records(&journey,frame);
        } else if(journey.mode==PLAY_GROWTH) {
            scene_growth(&game,&journey,frame);
            hud_growth(&journey,frame);
        } else if(journey.mode==PLAY_PRACTICE && !journey.trials.active) {
            hud_practice(&journey,&game,frame);
        } else if(journey.mode==PLAY_BATTLE) {
            scene_duel(&game,&journey.duel,frame);
            hud_duel(&journey.duel,frame);
        } else if(journey.menu.page && journey.menu.page!=START_MAP &&
                  (journey.mode==PLAY_ROOM || (journey.mode==PLAY_FIELD && game.map))) {
            if(journey.menu.page==START_STATUS || journey.menu.page==START_BADGES)
                scene_card(&game,&journey,frame);
            else if(journey.mode==PLAY_ROOM)scene_story(&game,&journey,frame);
            else scene_draw(&game,frame);
            hud_start(&journey,&game,frame);
        } else if(journey.mode!=PLAY_FIELD && journey.mode!=PLAY_TOUR) {
            scene_story(&game,&journey,frame);
            hud_story(&game,&journey,frame);
        } else {
            // The field renderer knows which rigs are visible or about
            // to enter view. On the chart, only retire borrowed battle slots.
            if(game.map)monsters_enter_field();
            else scene_draw(&game,frame);
            if(journey.mode==PLAY_TOUR || game.direction || game.flight.active ||
               journey.story.line || journey.story.ask ||
               journey.story.fade>0 || (game.guest==ACT_CROSS && !game.map && game.dialog<0))
                hud_story(&game,&journey,frame);
            else hud_draw(&game,frame);
        }
        if(journey.mode==PLAY_FIELD && game.portal>0)
            passage_tint(frame,game.portal,true);
        if(journey.poison>0 && journey.mode==PLAY_FIELD && !game.map)hud_poison(frame,journey.poison);
        if(journey.notice && journey.mode!=PLAY_RECORDS)hud_notice(frame,journey.notice);
        if(saves.page || journey.mode==PLAY_TITLE)hud_save(&saves,&journey,&game,frame);
        if(pass.phase==PASS_REVEAL || pass.phase==PASS_CONTINUE) {
            pass.elapsed+=cut_dt;
            passage_tint(frame,1-passage_ease(&pass),pass.glow);
            if(pass.elapsed>=pass.seconds)pass.phase=PASS_NONE;
        }
present:
        // The first title render can take longer than the audio queue.
        // Start the first cue with its picture, then refill before drawing.
        if (first_frame) {
            sound_update(&game);
            film_clock=title_fields;
            first_frame=false;
        }
        pass.previous=frame;
#ifdef IW_FRAME_TRACE
        // Black/white cells are decoded by tests/pace.py after scanout.
        // In the release build the framebuffer contains no telemetry.
        static unsigned serial;
        static heap_stats_t memory;
        uint32_t work=TICKS_READ()-now;
        assert(audio_starves()==0);
        if (!(serial&127)) sys_get_heap_stats(&memory);
        uint32_t fields[]={0x49u | ((unsigned)get_memory_size()>>20)<<8,++serial,
                           (unsigned)(work*(10000.f/TICKS_PER_SECOND)),(unsigned)(game.x*16),
                           (unsigned)(game.z*16),(unsigned)(10000.f*dt),(unsigned)(memory.free>>11)};
        uint16_t *px=frame->buffer;
        for(int k=0;k<7;k++) for(int i=0;i<12;i++) {
            uint16_t c=(fields[k]&(1u<<i))?0xffff:1;
            for(int y=5;y<9;y++) for(int x=0;x<4;x++)
                px[(y+(k/6)*5)*320+12+(k%6)*48+i*4+x]=c;
        }
#endif
#ifdef IW_HARDWARE
        // Show the live source even if the player previews a custom hour.
        hud_hardware(frame,hardware?(time_t)(date+game.clock.source):(time_t)-1);
#endif
        display_show(frame);
    }
}
