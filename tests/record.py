"""Record the playable, uninstrumented North American cartridge at 30 fps.

From the project root, run /usr/bin/python3 tests/record.py tour or animation.
Each controller group also yields a native-size frame under build/<route>/.
"""
from pathlib import Path
import struct
import subprocess
import sys,os
import zlib
import n64

def save_picture(path,frame):
    data,w,h,pitch=frame
    assert w==640 and h==240 and n64.pix==1 and pitch==2560
    # The core returns the doubled horizontal VI scanout. Sample one pixel
    # per pair to make an unscaled 320x240 inspection frame.
    def chunk(tag,raw):
        return struct.pack('>I',len(raw))+tag+raw+struct.pack('>I',zlib.crc32(tag+raw))
    rows=[]
    for y in range(h):
        row=data[y*pitch:(y+1)*pitch]
        rgb=bytearray(320*3)
        rgb[0::3]=row[2::8]
        rgb[1::3]=row[1::8]
        rgb[2::3]=row[::8]
        rows.append(b'\0'+rgb)
    header=struct.pack('>IIBBBBB',320,240,8,2,0,0,0)
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',header)+
                     chunk(b'IDAT',zlib.compress(b''.join(rows)))+chunk(b'IEND',b''))

def record(name):
    filename={'games':'Island-Games.mp4','conch':'Conch-Walk.mp4','wild':'Wild-Encounter.mp4','safari':'Safari.mp4','effects':'Island-Moves.mp4','trainer':'Trainer.mp4','capture':'Critical-Capture.mp4','rockets':'Rockets.mp4','impact':'Impact.mp4','shadows':'Route-49-Shadows.mp4','moveshow':'Move-Reel.mp4','fieldtrial':'Field-Trial.mp4','megaduo':'Mega-Doubles.mp4','reveal':'Butterfree.mp4','bedroom':'Bedroom.mp4','chair':'Orange-Chair.mp4','opening':'Opening.mp4','lecture':'Professor-Ivy.mp4','trees':'Cut-and-Harvest.mp4',
              'tour':'IslandWalker64.mp4','animation':'Animations.mp4','movement':'Movement.mp4',
              'spin':'Orange-Spin.mp4','banks':'Route-49-Ledges.mp4','coast':'Tidal-Flats.mp4',
              'pickup':'Orange-Pickup.mp4','chat':'Islanders.mp4','grove':'Valencia-Trail.mp4',
              'duel':'Wild-Battle.mp4','swap':'Switch.mp4','flee':'Escape.mp4','flight':'Wingull.mp4','pack':'Bag-and-Party.mp4','summary':'Summary.mp4',
              'titles':'Location-Names.mp4','prints':'Footprints.mp4','hangar':'Blimp-Hangar.mp4',
              'night':'Moonlight.mp4','patio':'Ivy-Research.mp4','clock':'Island-Time.mp4','foliage':'Tall-Grass.mp4','rustle':'Route-49-Grass.mp4','idles':'Orange-Idles.mp4'}[name]
    output=Path('build')/('daycycle' if name=='clock' else name)
    output.mkdir(parents=True,exist_ok=True)
    silent=output/'silent.mp4'
    sound=output/'game.raw'
    n64.start(os.getenv('IW_ROM','IslandWalker64.z64'),sound)
    command=['ffmpeg','-loglevel','error','-y','-f','rawvideo','-pixel_format','bgr0',
             '-framerate','30','-video_size','640x240','-i','pipe:0',
             '-vf','scale=960:720:flags=neighbor,setsar=1,format=yuv420p',
             '-c:v','libx264','-preset','veryfast','-crf','16',str(silent)]
    process=subprocess.Popen(command,stdin=subprocess.PIPE)
    tick=frames=0
    try:
        for j,group in enumerate(n64.inputs([name])):
            vi,*keys=map(int,group.split(','))
            for _ in range(vi):
                if not frames:before=n64.audio_out.tell()//4
                frame=n64.advance(set(keys))
                tick+=1
                # Start at the first nonblack frame after boot, then sample
                # every second refresh. Do not interpolate any game frames.
                if not frames:
                    if name=='wild' and tick<322:continue
                    if name in ('capture','moveshow','impact','effects') and tick<207:continue
                    if not frame or not any(frame[0][1::256]):continue
                    first=tick
                    skip=before
                if (tick-first)%2:continue
                raw,w,h,pitch=frame
                assert (w,h,pitch,n64.pix)==(640,240,2560,1)
                process.stdin.write(raw)
                frames+=1
            save_picture(output/('%02d.png'%j),frame)
            print(j,group,tick,frames,flush=True)
        refresh,rate=n64.timing()
    finally:
        process.stdin.close()
        n64.finish()
    assert process.wait()==0
    seconds=frames/30
    samples=sound.stat().st_size//4
    # The emulator can submit audio several VIs before the first
    # visible frame. Trim precisely those boot samples and use the
    # cartridge clock, normalized to the 60 VI/s recording timebase.
    assert 59<refresh<61 and 22000<rate<22100
    hz=round(rate*60/refresh)
    print('refresh',refresh,'rate',rate,'skip',skip,'encode',hz)
    drift=(samples-skip)/hz-seconds
    print('first',first,'frames',frames,'seconds',seconds,'samples',samples,'drift',drift,flush=True)
    assert abs(drift)<.12
    # Pad the last fraction of a frame if needed.
    movie=output/filename
    subprocess.run(['ffmpeg','-loglevel','error','-y','-i',str(silent),'-f','s16le',
                    '-ar',str(hz),'-ac','2','-skip_initial_bytes',str(skip*4),'-i',str(sound),'-codec:v','copy',
                    '-c:a','aac','-b:a','128k','-ar','44100','-af','apad',
                    '-t','%.6f'%seconds,'-movflags','+faststart',str(movie)],check=True)
    print(movie)

if __name__=='__main__':
    record(sys.argv[1])
