"""Join native Move viewer takes. Do not time-stretch the picture or sound."""
import argparse
import subprocess
from pathlib import Path


def join(root, moves, path):
    args=['ffmpeg','-nostdin','-loglevel','error','-y']
    filters=[]
    for i, move in enumerate(moves):
        movie=root/f'{move:03d}'/'move.mp4'
        assert movie.is_file(), movie
        args+=['-i',str(movie)]
        total=sum(1 for _ in (movie.parent/'timing.csv').open())-1
        # A replay can take as long as four VIs to present its first frame.
        start,stop=4,total-3
        assert stop>start
        filters+= [f'[{i}:v]trim=start_frame={start}:end_frame={stop},setpts=PTS-STARTPTS[v{i}]',
                   f'[{i}:a]atrim=start={start/30}:end={stop/30},asetpts=PTS-STARTPTS,'
                   f'afade=t=in:st=0:d=0.018,afade=t=out:st={(stop-start)/30-.028}:d=0.028[a{i}]']
    filters.append(''.join(f'[v{k}][a{k}]' for k in range(len(moves)))+
                   f'concat=n={len(moves)}:v=1:a=1[v][a]')
    subprocess.run(args+['-filter_complex',';'.join(filters),'-map','[v]','-map','[a]',
        '-c:v','libx264','-preset','fast','-crf','13','-threads','4','-c:a','aac','-b:a','160k',
        '-movflags','+faststart',str(path)],check=True)
    subprocess.run(['ffprobe','-v','error','-show_entries','stream=codec_name,duration,width,height',
                    '-of','compact',str(path)],check=True)


if __name__=='__main__':
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('directory',type=Path)
    ap.add_argument('output',type=Path)
    ap.add_argument('moves',type=int,nargs='+')
    args=ap.parse_args()
    join(args.directory,args.moves,args.output)
