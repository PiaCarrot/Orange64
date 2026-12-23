"""Run isolated controller sessions and pass only the FlashRAM across power cycles.

From the project root under Linux, run /usr/bin/python3 tests/cart_restart.py
with IW_ROM set to the candidate cartridge. Does not open an emulator's Saves
folder, restore a savestate, or import host files into the regular game.
"""
import array
import ctypes as c
import os
from pathlib import Path
import struct
import subprocess
import sys
import zlib

import n64
import record

folder = Path(os.getenv("IW_SAVE_TEST", "build/power-cycle"))
size, bank, sector, commit = 131072, 65536, 16384, 4608
def swap(data):
    words = array.array("I")
    words.frombytes(data)
    assert words.itemsize == 4
    if sys.byteorder == "little":
        words.byteswap()
    return words.tobytes()

def check(raw, which, expected_version=1):
    off = which*bank
    head = raw[off+commit:off+commit+22]
    magic, version, length, serial, used, crc = struct.unpack(">8sHHIHI",head)
    expected_length={1:4198,2:4266}[expected_version]
    assert (magic,version,length)==(b"IW64SAVE",expected_version,expected_length), (magic,version,length)
    assert used%52==0 and used<=32656
    payload = raw[off:off+length]+raw[off+sector:off+sector+used]
    assert zlib.crc32(head[:18]+payload)==crc
    return serial

def install_flash(path=None):
    """Copy a disposable 128 KiB fixture into the isolated core, never back to path."""
    lib=n64.lib
    lib.retro_get_memory_data.restype=c.c_void_p
    lib.retro_get_memory_size.restype=c.c_size_t
    count=lib.retro_get_memory_size(0)
    addr=lib.retro_get_memory_data(0)
    # ParaLLEl's volatile frontend block ends with the cartridge flash,
    # after controller paks, SRAM and EEPROM. Exclude all of those devices.
    assert addr and count==296960, (addr,count)
    flash=addr+count-size
    if path is not None:
        src=Path(path).read_bytes()
        assert len(src)==size
        c.memmove(flash,swap(src),size)
    return flash

def run(name, source, route):
    folder.mkdir(exist_ok=True, parents=True)
    n64.start(os.getenv("IW_ROM","IslandWalker64.z64"))
    flash=install_flash(None if source=="-" else folder/(source+".flash"))
    last_serial=None
    timing=os.getenv('IW_TRACE')
    free,peak=999999,0
    for i,arg in enumerate(n64.inputs(route)):
        n,*keys=map(int,arg.split(","))
        for _ in range(n):
            frame=n64.advance(set(keys))
            if timing and frame:
                data,w,h,pitch=frame
                fields=[sum(1<<i for i in range(12) if data[(6+5*(k//6))*pitch+
                     8*(14+(k%6)*48+4*i)+1]>127) for k in range(7)]
                if fields[0]&255==0x49:
                    assert fields[0]>>8==n64.memory
                    last_serial=fields[1]
                    free=min(free,fields[6]*2)
                    peak=max(peak,fields[2])
                elif last_serial is not None:
                    record.save_picture(folder/f"{name}-failed.png",frame)
                    raise AssertionError("Timing ROM stopped during "+arg)
        record.save_picture(folder/f"{name}-{i:02d}.png",frame)
    if timing:
        assert last_serial and free>0
        print(f"Checked {n64.memory} MiB trace through frame {last_serial}, min sampled free {free} KiB, peak {peak/10:g} ms")
    data=swap(c.string_at(flash,size))
    n64.finish()
    (folder/f"{name}.flash").write_bytes(data)
    print(name, *[data[i*bank+commit:i*bank+commit+18].hex() for i in [0,1]], flush=True)

def session(name,source,route,**settings):
    subprocess.run([sys.executable,__file__,name,source,*route.split()],
                   env={**os.environ, **settings},check=True)
    return (folder/f"{name}.flash").read_bytes()

def stress():
    folder.mkdir(exist_ok=True,parents=True)
    fixture=subprocess.check_output([os.getenv('IW_FIXTURE','build/test_save'),'--full-fixture'])
    assert len(fixture)==size
    (folder/'full.flash').write_bytes(fixture)
    data=session("stress","full","156 12,0 90 13,3 14 13,12 20 12,5 20 12,0 17 13,11 21 13,1 20 13,10 16 12,0 80 14,1 36")
    assert check(data,0)==1 and check(data,1)==2 and data[:bank]==fixture[:bank]
    assert data[sector:sector+31200]==data[bank+sector:bank+sector+31200]
    again=session("reload","stress","152 12,0 75 14,3 15 14,12 21 12,5 14 14,0 56")
    assert again==data
    print("Cold loaded, saved and reloaded all 600 slots, intact.")

def gym():
    # Stand in front of Cissy. No badge, no TM, a full PC and six party
    # members. Dragonite's single Aerial Ace slot keeps input deterministic.
    folder.mkdir(exist_ok=True,parents=True)
    fixture=subprocess.check_output(["build/expedition","cissy"],
                      env={**os.environ,"IW_TIME":"50400","IW_FULL_PC":"1"})
    assert len(fixture)==size and check(fixture,0,2)==1
    (folder/"gym-start.flash").write_bytes(fixture)
    options={"IW_DRAM":"4","IW_TIME":"14:00:00"}
    start="156 12,0 96 "
    # The VS introduction, command prompts, victory jingle and reward
    # conversation all wait for input. Allow extra A presses to reach
    # the end of Cissy's speech, then use B to finish any repeat talk.
    save="8,1 16 "*3+"45 12,12 23 12,10 29 10,0 123 10,1 33"
    victory=session("gym-won","gym-start",start+"8,0 16 "*100+save,**options)
    assert check(victory,1,2)==2 and victory[:bank]==fixture[:bank]
    # A second conversation must not start another duel or duplicate Scald.
    later=session("gym-again","gym-won",start+"8,0 16 "*3+save,**options)
    assert check(later,0,2)==3 and later[bank:]==victory[bank:]
    discs=331+434+72+1756
    scald=discs+48  # TM49
    assert struct.unpack_from(">II",fixture,4198)==(0,0) and fixture[scald]==0
    assert struct.unpack_from(">H",fixture,commit+16)==(31200,)
    for data in (victory[bank:],later[:bank]):
        assert data[79:81]==bytes([9,27]) and data[331]==6  # Mikan, Gym
        assert struct.unpack_from(">II",data,4198)==(0x60,0x3f<<19)
        assert data[scald]==1 and data[362]==fixture[362]-3  # lead PP
        assert struct.unpack_from(">I",data,67)==(4600,)  # 3,000 plus 1,600
        assert struct.unpack_from(">H",data,commit+16)==(31200,)
        assert data[sector:sector+31200]==fixture[sector:sector+31200]
    print("Cissy, six Gym wins, Coral-Eye Badge, single Scald and payout survived reload with 600 PC records intact.")

def upgrade(path):
    # The source is a disposable two-save field fixture. Copy it once.
    # All further output uses the same isolated directory as the cold boots.
    data = Path(path).read_bytes()
    assert len(data) == size and check(data,0)==1 and check(data,1)==2
    assert data[bank:bank+8] == b"Orange\0\0" and data[bank+23]==1
    folder.mkdir(parents=True,exist_ok=True)
    (folder/"legacy.flash").write_bytes(data)
    saved=session("upgrade","legacy","146 12,0 78 14,3 17 14,10 20 12,0 72 12,1 28")
    assert check(saved,0)==3 and saved[bank:]==data[bank:]
    # Name, trainer ID, starter, doll, play time, player and quick-play flag.
    assert saved[:14]==data[bank:bank+14] and saved[22:24]==data[bank+22:bank+24]
    assert saved[18:22]>=data[bank+18:bank+22]
    assert saved[sector:bank]==data[bank+sector:]
    assert session("continued","upgrade","146 12,0 78 14,3 20 14,20 36")==saved
    print("v1 field save survived ROM replacement and a second power cycle. Trainer",int.from_bytes(saved[8:10],"big"))

def check_story(first, second):
    # v1 stores the IslandWalker party immediately after the active box
    # number and both 70-byte Dex bitfields. The separate 16-bit indices
    # are little-endian, even though the N64 save header is big-endian.
    assert check(first,0)==1 and check(second,1)==2
    assert second[:bank]==first[:bank]
    a,b=first[:4198],second[bank:bank+4198]
    assert a[:8]==b"Orange\0\0" and a[10:12]==b"\0\x04" and not a[23]
    assert a[80]==4 and a[331:334]==bytes((1,4,255)) # Lab B1F, one Charmander
    assert a[339+32]==5 and a[339+6:339+8]==a[8:10]  # Level and OT ID
    assert struct.unpack_from("<4H",a,331+434)==(4,0x310,10,45) # Oran, Scratch, Growl
    # Only elapsed play time, island time and the RTC stamp may advance.
    assert a[:18]==b[:18] and a[22:178]==b[22:178] and a[190:]==b[190:]
    assert b[18:22]>a[18:22]
    old,stamp=struct.unpack_from(">IQ",a,178)
    now,later=struct.unpack_from(">IQ",b,178)
    assert 7*3600<later-stamp<8*3600 and (old+later-stamp)%86400==now
    print("Story reload, lab, trainer, level 5 Charmander, Oran Berry, clock and second save passed.")

def story():
    import time
    os.environ["IW_RTC_DAY"]=str(int(time.time())//86400)
    route=" ".join(n64.inputs(["opening"]))
    first=session("story","-",route+" 80 10,12 20 12,10 17 11,0 84 10,1 22",
                  IW_TIME="13:00:00",IW_DRAM="4")
    # Continue, inspect the party, then write a second generation in the PC.
    second=session("later","story","164 12,0 102 12,20 30 12,0 36 12,1 21 12,1 21 "
                   "12,12 21 12,10 16 12,0 73 12,1 22",IW_TIME="20:30:00",IW_DRAM="8")
    check_story(first,second)

def test():
    # Save in the field on Valencia. Boot a different process and make
    # select the last destination (Altering Cave) and save in the new format.
    first=session("first","-","124 12,12 46 14,3 12 16,10 14 8,0 45 16,0 20")
    assert check(first,0)==1
    assert first[:7]==b"Orange\0"
    second=session("second","first","124 12,0 66 14,3 14 14,4 16 16,0 80 14,3 15 16,10 12 8,0 48 14,1 13")
    assert check(second,0)==1 and check(second,1,2)==2
    assert first[:bank]==second[:bank] and first[79]==0 and second[bank+79]==12
    assert struct.unpack_from(">BH",second,bank+4198+17)==(5,1|(1<<12))
    assert first[331:331+434+72]==second[bank+331:bank+331+434+72]
    third=session("third","second","124 12,0 77 15,3 14 14,20 26")
    assert third==second
    bad=bytearray(second)
    bad[bank+12]^=1
    (folder/"bad.flash").write_bytes(bad)
    recovered=session("recovered","bad","124 12,0 75 12,0 27 15,3 11 15,10 11 12,0 65")
    assert check(recovered,0)==1 and check(recovered,1)==2
    assert recovered[:bank]==first[:bank]
    # A new game that is dismissed before saving must not mutate either bank.
    cancelled=session("cancel","second","124 11,5 16 13,0 22 12,1 32")
    assert cancelled==second
    print("FlashRAM process restart, backup load, repair and cancellation passed.")

if __name__=="__main__":
    if sys.argv[1:2]==['--upgrade']:
        upgrade(sys.argv[2])
    elif sys.argv[1:]==['--gym']:
        gym()
    elif sys.argv[1:]==['--story']:
        story()
    elif sys.argv[1:]==['--stress']:
        stress()
    elif len(sys.argv)>1:
        run(*sys.argv[1:3],sys.argv[3:])
    else:
        test()
