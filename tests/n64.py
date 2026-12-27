"""Small, headless ParaLLEl N64 adapter for controller and scanout tests."""
from ctypes import *
import os
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from library import optional_sdk

root=(Path(os.environ['IW_CORE_DIR']).expanduser().resolve() if os.getenv('IW_CORE_DIR')
      else optional_sdk('test/parallel_n64_libretro.so').parent)
lib=CDLL(str(root/'parallel_n64_libretro.so'))
class Var(Structure):
 _fields_=[('key',c_char_p),('value',c_char_p)]
class Info(Structure):
 _fields_=[('path',c_char_p),('data',c_void_p),('size',c_size_t),('meta',c_char_p)]
options={b'parallel-n64-gfxplugin':b'angrylion',b'parallel-n64-rspplugin':b'parallel',b'parallel-n64-angrylion-multithread':b'off',b'parallel-n64-cpucore':b'dynamic_recompiler'}
memory=int(os.getenv('IW_DRAM','8'))
assert memory in (4,8)
options[b'parallel-n64-disable_expmem']=b'disabled' if memory==4 else b'enabled'
refdir=str(root).encode()
pix=0
@CFUNCTYPE(c_bool,c_uint,c_void_p)
def env(cmd,data):
 global pix
 if cmd in (9,31,30):
  cast(data,POINTER(c_char_p))[0]=refdir
  return True
 if cmd==15:
  v=cast(data,POINTER(Var))[0]
  if v.key not in options:return False
  v.value=options[v.key]
  return True
 if cmd==16:
  vs=cast(data,POINTER(Var))
  i=0
  while vs[i].key:
   v=vs[i]
   options.setdefault(v.key,v.value.split(b'; ')[-1].split(b'|')[0]);i+=1
  return True
 if cmd==10:
  pix=cast(data,POINTER(c_int))[0];return True
 if cmd==3:
  cast(data,POINTER(c_bool))[0]=True;return True
 if cmd==17:
  cast(data,POINTER(c_bool))[0]=False;return True
 return cmd in (1,2,8,11,18,32,35,36)
last=None
@CFUNCTYPE(None,c_void_p,c_uint,c_uint,c_size_t)
def video(data,w,h,pitch):
 global last
 if data and data!=c_void_p(-1).value:last=(string_at(data,pitch*h),w,h,pitch)
@CFUNCTYPE(None,c_int16,c_int16)
def audio(l,r):pass
@CFUNCTYPE(c_size_t,c_void_p,c_size_t)
def batch(p,n):
 if audio_out:audio_out.write(string_at(p,n*4))
 return n
@CFUNCTYPE(None)
def poll():pass
@CFUNCTYPE(c_int16,c_uint,c_uint,c_uint,c_uint)
def pad(port,device,index,id):
 if port: return 0
 if device==5:
  if index==0:
   # Replay analog stick positions separately from the D-pad. Each
   # component is a signed percentage, with up positive in the file.
   if axes:return axes[id]
   return 0
  if index==1 and id==1: return -32767 if 20 in buttons else 32767 if 21 in buttons else 0
  if index==1 and id==0: return -32767 if 22 in buttons else 32767 if 23 in buttons else 0
  return 0
 return int(id in buttons)

def local_clock(value):
 """Give this emulator process a local clock face without setting host time."""
 import time
 h,m,s=map(int,value.split(':'))
 assert 0<=h<24 and 0<=m<60 and 0<=s<60
 desired=h*3600+m*60+s
 # POSIX TZ expresses the amount added to local time to obtain UTC.
 # A paired restart test fixes the day as well. Choosing the nearest
 # time independently can move the later boot back one calendar day.
 now=int(time.time())
 day=os.getenv('IW_RTC_DAY')
 gap=now-int(day)*86400-desired if day else (now-desired+43200)%86400-43200
 assert abs(gap)<86400
 hours,tail=divmod(abs(gap),3600)
 os.environ['TZ']='IWK%s%02d:%02d:%02d'%('-' if gap<0 else '+',hours,tail//60,tail%60)
 time.tzset()

def start(rom,audio_path=None,*,image=None):
 global buttons,audio_out,buf,info
 lib.retro_set_environment(env)
 lib.retro_set_video_refresh(video)
 lib.retro_set_audio_sample(audio)
 lib.retro_set_audio_sample_batch(batch)
 lib.retro_set_input_poll(poll)
 lib.retro_set_input_state(pad)
 buttons=set()
 audio_out=open(audio_path,'wb') if audio_path else None
 lib.retro_init()
 path=Path(rom).absolute()
 # Keep one writable copy, including when a diagnostic supplies sparse
 # test markers without writing a full cartridge image to disk.
 if image is None:
  with path.open('rb') as file:
   image=bytearray(os.fstat(file.fileno()).st_size)
   if file.readinto(image)!=len(image):raise EOFError(path)
 buf=(c_ubyte*len(image)).from_buffer(image)
 info=Info(str(path).encode(),cast(buf,c_void_p),len(image),None)
 if os.getenv("IW_TIME"):local_clock(os.environ["IW_TIME"])
 assert lib.retro_load_game(byref(info))
 lib.retro_set_controller_port_device(0,1)
class Timing(Structure):
 _fields_=[('fps',c_double), ('sample_rate',c_double)]
class Geometry(Structure):
 _fields_=[('base_width',c_uint),('base_height',c_uint),
           ('max_width',c_uint),('max_height',c_uint),('aspect_ratio',c_float)]
class AVInfo(Structure):
 _fields_=[('geometry',Geometry),('timing',Timing)]

def timing():
 info=AVInfo()
 lib.retro_get_system_av_info(byref(info))
 return info.timing.fps, info.timing.sample_rate

axes=None
def advance(keys):
 global buttons,axes
 buttons=keys
 axes=None
 for code in keys:
  if code>=100000:
   x,y=divmod(code-100000,1000)
   assert 0<=x<=200 and 0<=y<=200
   axes=(round((x-100)*327.67),round((100-y)*327.67))
 lib.retro_run()
 return last

def finish():
 lib.retro_unload_game()
 lib.retro_deinit()
 if audio_out:audio_out.close()

def inputs(values):
 if len(values)==1 and not values[0].split(',')[0].isdecimal():
  for line in Path(__file__).with_name('play.txt').read_text().splitlines():
   args=line.split()
   if args and args[0]==values[0]:return args[1:]
  raise ValueError('Unknown route '+values[0])
 return values
