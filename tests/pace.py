"""Log the 30 Hz gameplay test on a local ParaLLEl libretro core.
Pass groups of VI ticks and held button IDs, for example 120 30,12 240,6,1.
The frame serial comes from the displayed image, not wall-clock speed.
"""
from collections import Counter
from pathlib import Path
import os,sys
import n64

def read(last):
 if last is None: return None
 raw,w,h,pitch=last
 assert w==640 and h==240 and n64.pix==1
 codes=[sum((1<<i) if raw[(6+5*(k//6))*pitch+8*(14+(k%6)*48+4*i)+1]>127 else 0 for i in range(12)) for k in range(7)]
 if codes[0]&255!=0x49:return None
 assert codes[0] >>8==n64.memory,('unexpected RDRAM size',codes[0]>>8)
 return codes[1:]

n64.start(os.getenv('IW_ROM','Frames.z64'),os.getenv('IW_AUDIO'))
if os.getenv('IW_FLASH'):
 from cart_restart import install_flash
 install_flash(os.environ['IW_FLASH'])
n=0
prev=previous_vi=None
all_gaps=[]
free=set()
out=Path(os.getenv('IW_CSV','build/pace.csv')).open('w')
print('vi,serial,vi_gap,work_ms,x,z,delta_ms',file=out)
for section,s in enumerate(n64.inputs(sys.argv[1:]) or ['100','120','20,12','232,6,1']):
 parts=list(map(int,s.split(',')));buttons=set(parts[1:])
 gaps=[];work=[];pos=None
 for i in range(parts[0]):
  frame=n64.advance(buttons);n+=1
  code=read(frame)
  if not code:
   if previous_vi is not None and n-previous_vi>12:
    from record import save_picture
    # The inspector draws its title a few VIs before it fills in the reason.
    for _ in range(90): frame=n64.advance(set())
    save_picture(Path('build/failed-%s.png'%Path(out.name).stem),frame)
    raise RuntimeError(f'Trace ended at VI {previous_vi}')
   continue
  serial,ms,u,v,dt,space=code
  free.add(space*2)
  pos=(u/16,v/16)
  if serial==prev:continue
  if prev is not None:
   assert (serial-prev)%4096==1,(prev,serial,n)
   gap=n-previous_vi
   gaps.append(gap)
   work.append(ms/10)
   print(n,serial,gap,ms/10,*pos,dt/10,sep=',',file=out)
  previous_vi=n;prev=serial
 if section>0:all_gaps.extend(gaps)
 if section>0 and parts[0]>90 and not work:raise RuntimeError("No completed frames")
 if work:
  print(s,'fps',round(60*len(gaps)/sum(gaps),2),'work',round(sum(work)/len(work),1),max(work),
         'pos',pos,'gaps',dict(Counter(gaps)),flush=True)
assert free and min(free)>0,'No valid RDRAM trace'
assert previous_vi is not None and n-previous_vi<6,('Replay ended without scanout',previous_vi,n)
print('Reported RDRAM',n64.memory,'MiB, minimum sampled heap free',min(free),'KiB')
if all_gaps:
 print('Total after warmup',round(60*len(all_gaps)/sum(all_gaps),3),
       'fps',len(all_gaps),'frames, gaps',dict(Counter(all_gaps)),flush=True)
out.close()
n64.finish()
