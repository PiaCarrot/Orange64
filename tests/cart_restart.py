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
    expected_length={1:4198,2:4266,3:4414,4:4504,5:4518,6:4520,7:4524,8:5476}[expected_version]
    assert (magic,version,length)==(b"IW64SAVE",expected_version,expected_length), (magic,version,length)
    assert used%52==0 and used<=32656
    payload = (raw[off:off+4524]+raw[off+commit+128:off+commit+128+952]
               if version==8 else raw[off:off+length])
    payload += raw[off+sector:off+sector+used]
    assert zlib.crc32(head[:18]+payload)==crc
    return serial

def install_flash(path=None):
    """Install 128 KiB of disposable FlashRAM from bytes or a read-only fixture."""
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
        src=path if isinstance(path,bytes) else Path(path).read_bytes()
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

def boutique():
    """Buy in Kinnow, power cycle, wear Classic and keep ownership."""
    folder.mkdir(exist_ok=True,parents=True)
    raw=subprocess.check_output(["build/expedition","boutique","1"],
                                env={**os.environ,"IW_TIME":"43200"})
    assert len(raw)==size and check(raw,0,4)==1
    (folder/"shop.flash").write_bytes(raw)
    options={"IW_DRAM":"8","IW_TIME":"12:00:00"}
    door="156 12,0 110 9,0 72 "
    leave="9,1 78 14,3 24 12,10 29 10,0 124 10,1 33"
    paid=session("bought","shop",door+"9,5 13 "*3+"9,0 19 9,0 22 9,0 16 "+leave,**options)
    assert paid[:bank]==raw[:bank] and check(paid,1,7)==2
    assert paid[bank+4520:bank+4524]==bytes([1,0,17,4])
    assert struct.unpack_from(">I",paid,bank+67)[0]==11200
    again=session("classic","bought",door+"9,12 20 9,5 18 9,0 20 "+leave,**options)
    assert again[bank:]==paid[bank:] and check(again,0,7)==3
    assert again[4520:4524]==bytes([1,0,17,0])
    assert again[67:71]==paid[bank+67:bank+71]
    print("Citrus Boutique kept the purchase and charge through both saves.")

def transfer():
    """Real PC screens and FlashRAM, synthetic GBC transport, no live cartridges."""
    folder.mkdir(exist_ok=True,parents=True)
    original=subprocess.check_output(["build/expedition","cabinet"])
    assert len(original)==size and check(original,0,1)==1
    (folder/"cabinet.flash").write_bytes(original)
    controls="166 12,0 112 10,3 17 10,12 19 10,11 19 10,0 181 "
    approve="10,0 17 10,0 24 10,6 20 10,0 237 10,0 20 10,11 18 10,0 186"
    options={"IW_DRAM":"8","IW_TIME":"12:00:00","IW_ROM":"TransferTest.z64"}
    missing=session("no-pak","cabinet",controls,IW_DRAM="8",IW_ROM="IslandWalker64.z64")
    assert missing==original
    traded=session("traded","cabinet",controls+approve,**options)
    assert check(traded,1,1)==2 and traded[:3*sector]==original[:3*sector]
    assert traded[3*sector:3*sector+8]==b"IW64TP01"
    assert traded[-sector:]==bytes([255])*sector
    assert traded[bank+sector]==131 and traded[bank+sector+52:bank+sector+1664]==original[sector+52:sector+1664]
    copied=session("imported","cabinet",controls+"10,12 19 "+approve,**options)
    assert check(copied,1,5)==2 and copied[:bank]==original[:bank]
    assert copied[bank+sector:bank+sector+1664]==original[sector:sector+1664]
    # The first empty box is #3. Preserve the hole before slot 20.
    directory=bank+2698+100
    assert copied[directory:directory+20]==bytes([33,34,35]+[0]*16+[36])
    assert copied[bank+sector+1664]==131 and copied[-sector:]==bytes([255])*sector
    print("No accessory, trade and box import passed in separate controller sessions.")

def gym_fixture():
    # Stand in front of Cissy. No badge, no TM, a full PC and six party
    # members. Dragonite's single Aerial Ace slot keeps input deterministic.
    fixture=subprocess.check_output(["build/expedition","cissy"],
                      env={**os.environ,"IW_TIME":"50400","IW_FULL_PC":"1"})
    assert len(fixture)==size and check(fixture,0,2)==1
    return fixture


def gym():
    folder.mkdir(exist_ok=True,parents=True)
    fixture=gym_fixture()
    (folder/"gym-start.flash").write_bytes(fixture)
    options={"IW_DRAM":"8","IW_TIME":"14:00:00"}
    start="156 12,0 96 "
    # The VS introduction, command prompts, victory jingle and reward
    # conversation all wait for input. Finish the reward dialogue with B
    # so a fast win can't accept the new Wave Race invitation.
    save="8,1 16 "*16+"45 12,12 23 12,10 29 10,0 123 10,1 33"
    # Decline Shift after Horsea and Corsola. B also
    # advances the last knockout line if a frame lands early.
    duel="8,0 16 "*41+"8,1 16 "*6+"8,0 16 "*10+"8,1 16 "*5+"8,0 16 "*29
    victory=session("gym-won","gym-start",start+duel+save,**options)
    assert check(victory,1,5)==2 and victory[:bank]==fixture[:bank]
    # A second conversation must not start another duel or duplicate Scald.
    later=session("gym-again","gym-won",start+"8,0 16 "+save,**options)
    assert check(later,0,5)==3 and later[bank:]==victory[bank:]
    discs=331+434+72+1756
    scald=discs+48  # TM49
    assert struct.unpack_from(">II",fixture,4198)==(0,0) and fixture[scald]==0
    assert struct.unpack_from(">H",fixture,commit+16)==(31200,)
    for data in (victory[bank:],later[:bank]):
        assert data[79:81]==bytes([9,27]) and data[331]==6  # Mikan, Gym
        assert struct.unpack_from(">II",data,4198)==(0x60,0x3f<<19)
        # Seeing Galarian Corsola triggers v5. Neither ordinary Corsola
        # nor a catch of the opponent should appear after a reboot.
        assert data[191+446//8] & (1 << (446%8))
        assert not data[191+222//8] & (1 << (222%8))
        assert not data[261+446//8] & (1 << (446%8))
        assert data[scald]==1 and data[362]==fixture[362]-3  # lead PP
        assert struct.unpack_from(">I",data,67)==(4600,)  # 3,000 plus 1,600
        assert struct.unpack_from(">H",data,commit+16)==(31200,)
        assert data[sector:sector+31200]==fixture[sector:sector+31200]
    print("Cissy, six Gym wins, Coral-Eye Badge, single Scald and payout survived reload with 600 PC records intact.")

def yambera():
    # Visit with a complete Pinkan save in FlashRAM. Return from a
    # conversation, visit twice, then continue and save on the real map.
    folder.mkdir(exist_ok=True,parents=True)
    fixture=subprocess.check_output([os.getenv("IW_FIXTURE","build/test_save"),"--pinkan-fixture"])
    assert len(fixture)==size and check(fixture,0,3)==3 and check(fixture,1,2)==2
    (folder/"visitor.flash").write_bytes(fixture)
    # Leave during the north arch argument. The A press advances a page
    # and the Start press must still exit while the script owns control.
    visit="170 9,20 72 9,0 22 96,1,5 306 9,0 80 10,3 76"
    views=" 10,20 50 10,0 49 10,12 42"+" 10,0 42"*5+" 10,3 76"
    data=session("visited","visitor",visit+views,IW_DRAM="8",IW_TIME="13:00:00")
    assert data==fixture, "Yambera changed a save bank"
    # Returning from town goes to the title choices. Let Dragonite finish
    # the 3.7 s flyby and Pinkan fade in before opening the Start menu.
    saved=session("went-home","visitor",visit+views+" 13,0 316 12,3 36 13,10 30 12,0 120 10,1 30",
                  IW_DRAM="8",IW_TIME="13:00:00")
    assert check(saved,1,3)==4 and saved[:bank]==fixture[:bank]
    assert saved[bank+79:bank+81]==fixture[79:81]
    assert saved[bank+sector:bank+sector+31200]==fixture[sector:sector+31200]
    print("Two Yambera visits left FlashRAM intact. Continue and save retained Pinkan and all 600 PC records.")

def pinkan():
    # Boot from the complete v3 fixture over its v2 backup. Keep all 600
    # occupied PC slots, the feeder, prize cabinet and racing time intact.
    folder.mkdir(exist_ok=True,parents=True)
    fixture=subprocess.check_output([os.getenv("IW_FIXTURE","build/test_save"),"--pinkan-fixture"])
    assert len(fixture)==size and check(fixture,0,3)==3 and check(fixture,1,2)==2
    (folder/"pinkan-start.flash").write_bytes(fixture)
    # Exercise all three L-button trials and return to the title before
    # loading the real team. No byte of either save bank may change.
    assert session("island-games","pinkan-start","games")==fixture
    saved=session("pinkan-saved","pinkan-start","156 12,0 96 14,3 19 13,10 24 12,0 110 12,1 33")
    assert check(saved,1,3)==4 and saved[:bank]==fixture[:bank]
    assert saved[bank+79]==26 and saved[bank+331]==6
    assert saved[bank+sector:bank+sector+31200]==fixture[sector:sector+31200]
    assert saved[bank+4298:bank+4414]==fixture[4298:4414]
    assert session("pinkan-reload","pinkan-saved","156 12,0 92 12,3 24 12,20 28")==saved
    print("Island Games left both banks intact. Pinkan v3 save, story flags, race time, feeder and all 600 PC records survived a cold boot.")

    # Sunburst needs several cold sector reads. Press Start during the
    # reveal and save from the Start menu. Swallowing that press leaves bank 1 empty.
    field=subprocess.check_output(["build/expedition","field","18","140.5","146.5","0","0",".24","7"],
                                  env={**os.environ,"IW_TIME":"46800","IW_FULL_PC":"1"})
    assert len(field)==size and check(field,0,3)==1
    (folder/"sunburst-start.flash").write_bytes(field)
    early=session("sunburst-early","sunburst-start","166 12,0 38 13,3 28 13,10 24 12,0 110 12,1 33",
                  IW_DRAM="8",IW_TIME="13:00:00")
    assert check(early,1,3)==2 and early[:bank]==field[:bank] and early[bank+79]==18
    assert early[bank+sector:bank+sector+31200]==field[sector:sector+31200]
    print("Start opened the menu on Continue at Sunburst. All 600 records saved to the other bank.")

def menu():
    # A legacy cartridge with no registration. Register the skateboard,
    # choose Fast/Set, save from the new menu and cold-boot a second time.
    folder.mkdir(exist_ok=True,parents=True)
    raw=subprocess.check_output(["build/expedition","menu"])
    assert len(raw)==size and check(raw,0,4)==1
    (folder/"before.flash").write_bytes(raw)
    boot="166 12,0 90 "
    register="12,3 18 10,21 15 "+"10,10 12 "*3+"10,5 15 10,0 15 10,5 15 10,0 24 10,0 19 12,1 22 "
    settings="10,4 16 10,4 16 10,0 24 10,5 14 10,5 14 10,5 14 10,7 14 10,11 14 10,11 14 10,7 16 10,1 16 "
    commit_menu="10,4 15 12,0 24 11,0 120 11,1 30"
    changed=session("registered","before",boot+register+settings+commit_menu,IW_DRAM="8")
    assert raw[:bank]==changed[:bank] and check(changed,1,5)==2
    assert struct.unpack_from(">HB",changed,bank+4504)==(0x100,5)
    # Mount and dismount from L+R, without visiting the Pack, then use
    # the shoulder Save shortcut. Both generations keep the same item.
    again=session("confirm","registered",boot+"12,10,11 96 12,10,11 96 12,3 20 13,10 21 13,0 130 12,1 28",IW_DRAM="8")
    assert again[bank:]==changed[bank:] and check(again,0,5)==3
    assert struct.unpack_from(">HB",again,4504)==(0x100,5)
    # Exercise four tabs through actual Joybus edges. Enable Auto Run, skip
    # attack animations and nickname prompts, enable low-HP alerts, silence
    # dialogue, wrap left to Dusk and turn on Inverse. Leave the rest alone.
    enter="12,3 18 10,4 16 10,4 16 10,0 24 "
    down="10,5 14 "
    flip="10,7 14 "
    tab="10,11 18 "
    choose=down+flip+down+flip+down*2+flip+tab+down+flip+down*3+flip
    choose+=tab+down+"10,6 14 "+tab+"10,4 14 "+flip+"10,1 18 "
    prefs=session("preferences","confirm",boot+enter+choose+commit_menu,IW_DRAM="8")
    assert prefs[:bank]==again[:bank] and check(prefs,1,6)==4
    assert struct.unpack_from(">HB",prefs,bank+4504)==(0x100,5)
    assert struct.unpack_from(">H",prefs,bank+4518)==(0x9b5,)
    reboot=session("options","preferences",boot+"12,3 20 13,10 21 13,0 130 12,1 28",IW_DRAM="8")
    assert reboot[bank:]==prefs[bank:] and check(reboot,0,6)==5
    assert reboot[4504:4520]==prefs[bank+4504:bank+4520]
    print("Start, L+R, item registration, all four option tabs and v4/v5/v6 cold boots passed.")


def storage():
    """Keep split stacks, PC ordering and forecasted money through two cold starts."""
    folder.mkdir(exist_ok=True,parents=True)
    raw=subprocess.check_output(["build/expedition","storage"])
    assert len(raw)==size and check(raw,0,1)==1
    (folder/"origin.flash").write_bytes(raw)
    start="166 12,0 112 10,3 17 10,12 19 "
    down,ok,back,all_items="10,5 15 ","10,0 23 ","10,1 21 ","10,12 20 "
    save=back+"13,10 21 13,0 130 12,1 28"
    # Ask Oak for a rating, then withdraw all 13 from the SECOND stack.
    rate="10,20 18 "+ok+back
    items=down*2+ok
    take=down+ok+all_items+ok
    # Sort, inspect Oran Berry, reject one Toss, accept another, and
    # move the remaining five berries down a row. Deposit 11 with Mom.
    order="10,22 19 10,23 21 "+back
    toss="10,21 18 "+ok
    move="10,20 18 "+down+ok
    transfer=back+down+ok*2+"10,6 16 10,4 16 10,7 16 10,4 16 "+ok
    changed=session("arranged","origin",start+rate+items+take+order+toss+ok+
                    toss+"10,6 18 "+ok+move+transfer+save,IW_DRAM="8")
    assert raw[:bank]==changed[:bank] and check(changed,1,1)==2
    def stacks(data,pc=True):
        offset=837+(0x5ae if pc else 0x48a)
        width=3 if pc else 2
        start=offset+1
        assert data[start+data[offset]*width]==255
        return [struct.unpack_from(">HB" if pc else ">BB",data,start+i*width)
                for i in range(data[offset])]
    original=stacks(raw)
    assert original[:2]==[(0x410,99),(0x410,13)]
    expected=[original[i] for i in [6,7,4,3]]+[(0x310,5),original[0],original[5]]
    new=changed[bank:]
    assert stacks(new)==expected, stacks(new)
    assert stacks(new,False)==stacks(raw,False)+[(16,13)],stacks(new,False)
    assert struct.unpack_from(">II",new,67)==(2989,11)
    # Check the same PC order after reloading. Withdraw the savings via Z.
    recall=down*3+ok+down+ok+all_items+ok
    again=session("withdrawn","arranged",start+recall+save,IW_DRAM="8")
    assert again[bank:]==new and check(again,0,1)==3
    assert stacks(again)==expected and stacks(again,False)==stacks(new,False)
    assert struct.unpack_from(">II",again,67)==(3000,0)
    print("Oak, split stacks, Info, Toss, Move, Sort, deposit and withdrawal persisted across boots.")


def checkout():
    """Sell three Repels using Z, then back out of a sale worth more than the wallet can hold."""
    folder.mkdir(exist_ok=True,parents=True)
    raw=subprocess.check_output(["build/expedition","wallet","530"])
    version=struct.unpack_from(">H",raw,commit+8)[0]
    assert len(raw)==size and check(raw,0,version)==1
    (folder/"seller.flash").write_bytes(raw)
    enter="166 12,0 120 10,0 35 10,5 16 10,0 25 10,0 23 "
    save="10,1 23 10,1 20 10,1 48 10,3 21 13,10 21 13,0 130 12,1 28"
    first=session("sold","seller",enter+"10,12 20 10,0 22 10,0 30 10,0 25 "+save,IW_DRAM="8")
    assert first[:bank]==raw[:bank] and check(first,1,version)==2
    new=first[bank:]
    offset=837
    # First Bag pocket holds one stack of item 4 (Repel), at 175 each.
    assert struct.unpack_from(">I",raw,67)==(9999469,)
    assert struct.unpack_from(">BHBB",raw,offset)==(1,4,12,255)
    assert struct.unpack_from(">BHBB",new,offset)==(1,4,9,255)
    assert new[offset+4:4198]==raw[offset+4:4198]
    assert struct.unpack_from(">I",new,67)==(9999994,)
    again=session("declined","sold",enter+"10,0 22 10,0 30 "+save,IW_DRAM="8")
    assert again[bank:]==new and check(again,0,version)==3
    assert struct.unpack_from(">I",again,67)==(9999994,)
    assert again[837:4198]==new[837:4198]
    print("Z sold three Repels. A second sale with only 5 left before the cap defaulted to No after reboot.")


def lesson():
    """Use TM24, then try to overwrite a move without explicitly consenting."""
    folder.mkdir(exist_ok=True,parents=True)
    raw=subprocess.check_output(["build/expedition","lesson"])
    version=struct.unpack_from(">H",raw,commit+8)[0]
    assert len(raw)==size and check(raw,0,version)==1
    (folder/"learn-start.flash").write_bytes(raw)
    boot="166 12,0 120 10,3 18 10,5 16 10,5 16 10,0 22 "
    compare="10,0 19 10,0 22 10,0 20 "
    save="10,1 25 13,10 21 13,0 130 12,1 28"
    # Select the locked Surf, dismiss the warning, return to Water Pulse
    # and explicitly approve losing its PP Up.
    replace="10,5 20 10,0 20 10,0 20 10,4 22 10,0 21 10,6 20 10,0 35 10,0 21 "
    first=session("lesson-yes","learn-start",boot+compare+replace+save,IW_DRAM="8")
    assert first[:bank]==raw[:bank] and check(first,1,version)==2
    new=first[bank:]
    moves=331+434+4
    pp=331+8+23
    assert struct.unpack_from("<4H",raw,moves)==(350,57,34,58)
    assert struct.unpack_from("<4H",new,moves)==(85,57,34,58)
    assert raw[pp]==(64|20) and new[pp]==15
    assert raw[pp+1:pp+4]==new[pp+1:pp+4]
    assert new[moves+8:4198]==raw[moves+8:4198]
    # HM07 Waterfall is two rows down. Choose No using A alone and
    # back out through Compare, Party and Bag. The disc remains reusable.
    cancel="10,5 17 10,5 18 "+compare+"10,0 20 10,0 21 10,1 19 10,1 21 "
    again=session("lesson-no","lesson-yes",boot+cancel+save,IW_DRAM="8")
    assert again[bank:]==new and check(again,0,version)==3
    assert again[331:4198]==new[331:4198]
    print("TM24 replaced Water Pulse, Surf stayed locked and HM07 defaulted to No across two cold boots.")


def handoff():
    """Move an item through a box swap and a party handoff with no Bag writes."""
    folder.mkdir(exist_ok=True,parents=True)
    raw=subprocess.check_output(["build/expedition","cabinet"])
    assert len(raw)==size and check(raw,0,1)==1
    (folder/"origin.flash").write_bytes(raw)
    boot="166 12,0 112 10,3 17 10,12 14 10,5 16 10,0 30 "
    move="10,21 21 10,5 13 10,5 13 10,0 30 "
    save="10,1 26 13,10 21 13,0 130 12,1 28"
    cross=move+"10,11 27 10,0 28 "+move+"10,12 25 10,5 18 10,5 18 10,5 25 10,0 39 "
    changed=session("handoff","origin",boot+cross+save,IW_DRAM="8")
    assert raw[:bank]==changed[:bank] and check(changed,1,1)==2
    new=changed[bank:]
    assert new[190]==1  # Box 2 is now active.
    def stored(data,n):
        start=sector+52*n
        return data[start+1] | (data[start+34]<<8)
    def party(data,n):
        return struct.unpack_from('<H',data,331+434+12*n+2)[0]
    def items(data):
        return stored(data,0),stored(data,20),party(data,3)
    assert items(raw)==(227,784,0) and items(new)==(784,0,227)
    assert raw[331+434+72:4198]==new[331+434+72:4198]
    assert raw[sector+52:sector+52*20]==new[sector+52:sector+52*20]
    assert raw[sector+52*21:sector+52*32]==new[sector+52*21:sector+52*32]
    # A new process must accept both updated checksums. An aborted
    # move back to the grid cannot leave an item in the cursor or Bag.
    cancel="10,12 25 10,5 18 10,5 18 10,5 25 "+move+"10,12 20 10,1 29 "
    again=session("handoffback","handoff",boot+cancel+save,IW_DRAM="8")
    assert again[bank:]==new and check(again,0,1)==3
    assert again[331:4198]==new[331:4198]
    assert again[sector:sector+52*32]==new[sector:sector+52*32]
    print("PC item swap, party handoff, cold boot and cancellation preserved both items and the Bag.")

def registration(boxed=False):
    """Catch Crystal Onix with the ordinary Bag and inspect both Flash banks."""
    folder.mkdir(exist_ok=True,parents=True)
    tag="boxed" if boxed else "party"
    raw=subprocess.check_output(["build/expedition","register"]+(["box"] if boxed else []))
    version=struct.unpack_from(">H",raw,commit+8)[0]
    assert len(raw)==size and check(raw,0,version)==1
    (folder/(tag+"-before.flash")).write_bytes(raw)
    boot="156 12,0 62 "
    toss=("72 10,0 42 10,0 78 10,0 82 10,0 120 60 10,5 19 10,5 22 10,0 26 "
          "10,0 30 10,0 38 120 12,0 90 12,0 120 10,0 110 10,0 115 ")
    view="10,12 45 58,23 34 10,20 58 56,22 18 10,12 36 10,0 93 10,1 46 "
    # Brock, Mateo and Brock again share five pages after either catch.
    # Sample their walk past Orange and the return to the field camera
    # before opening the menu.
    farewell="10,1 18 "*5+"24 29 54 "
    save="10,3 25 13,10 21 13,0 130 12,1 28"
    result=session(tag+"-catch",tag+"-before",boot+toss+view+farewell+save,IW_DRAM="8")
    assert result[:bank]==raw[:bank]
    new=result[bank:]
    current=struct.unpack_from(">H",new,commit+8)[0]
    assert check(result,1,current)==2
    # The catch records EAST_ONIX. Mateo's farewell sets EAST_PASSION
    # and EAST_B1F_END, which clear the NPCs and open the way back.
    east=4308
    before=struct.unpack_from(">I",raw,east)[0]
    finished=(1<<4)|(1<<5)|(1<<14)
    assert not (before&finished)
    assert struct.unpack_from(">I",new,east)[0]==(before|finished)
    # Crystal Onix is 481. Only its new sighting and caught flag should be
    # added to the isolated starting Dex. Each saved mask is 70 bytes.
    flags=bytearray(raw[191:331])
    for start in [0,70]:
        assert not flags[start+481//8]&(1<<(481%8))
        flags[start+481//8]|=1<<(481%8)
    assert new[191:331]==flags
    used=struct.unpack_from(">H",new,commit+16)[0]
    assert used==(52 if boxed else 0)
    if boxed:
        assert new[331]==6 and new[sector]+(new[sector+33]<<8)==481
        assert new[sector+29]&63==1  # Master Ball
    else:
        assert new[331]==3 and struct.unpack_from("<H",new,331+434+12*2)[0]==481
        assert new[331+8+49*2+29]&63==1
    # A second boot and save cannot duplicate the catch or lose the ball.
    again=session(tag+"-again",tag+"-catch",boot+"72 "+save,IW_DRAM="8")
    assert check(again,0,current)==3 and again[bank:]==new
    assert again[191:4198]==new[191:4198]
    assert again[east:east+4]==new[east:east+4]
    assert again[sector:sector+used]==new[sector:sector+used]
    print(tag,"catch, new entry, rotation, cry, units, destination and cold boot passed.")

def research():
    """One explicit transfer, then a cancelled one after a fresh boot."""
    folder.mkdir(exist_ok=True,parents=True)
    raw=subprocess.check_output(["build/expedition","cabinet"])
    assert len(raw)==size and check(raw,0,1)==1
    (folder/"lab.flash").write_bytes(raw)
    boot="166 12,0 112 10,3 17 10,12 14 10,5 16 10,0 30 "
    ask="10,22 18 10,5 14 10,5 14 10,5 14 10,0 45 "
    save="10,1 26 13,10 21 13,0 130 12,1 28"
    # Slot 1 is holding a stone and cannot be sent. Slot 2 is
    # Galarian Meowth. Refuse once on the default, then confirm.
    route=boot+ask+"10,1 21 10,7 16 "+ask+"10,0 32 "+ask+"10,7 30 10,0 48 10,0 25 "
    sent=session("sent","lab",route+save,IW_DRAM="8")
    assert sent[:bank]==raw[:bank] and check(sent,1,1)==2
    new=sent[bank:]
    meta=4198-1500
    assert new[331:331+434+72]==raw[331:331+434+72]  # same party and move order
    assert new[331+434+72:meta]!=raw[331+434+72:meta]  # received the gift
    assert new[meta+1]==0 and new[meta:meta+1]==raw[meta:meta+1]
    assert new[meta+2:meta+20]==raw[meta+2:meta+20]
    assert new[meta+20]==raw[meta+20] and not new[meta+21]
    assert new[meta+22:4198]==raw[meta+22:4198]
    assert new[sector:sector+52]==raw[sector:sector+52]
    assert new[sector+52:sector+104]==bytes(52)
    assert new[sector+104:sector+32*52]==raw[sector+104:sector+32*52]
    # Pick another member, highlight Yes, press B and save again.
    later=session("returned","sent",boot+"10,7 17 10,7 17 "+ask+"10,7 30 10,1 28 "+save,IW_DRAM="8")
    assert later[bank:]==new and check(later,0,1)==3
    assert later[331:4198]==new[331:4198] and later[sector:sector+32*52]==new[sector:sector+32*52]
    print("Research sent exactly one stored member, refused a held item and persisted the gift across a cold boot.")

def cabinet():
    """A true controller round trip through Party and the storage grid."""
    folder.mkdir(exist_ok=True,parents=True)
    raw=subprocess.check_output(["build/expedition","cabinet"])
    assert len(raw)==size and check(raw,0,1)==1
    (folder/"team.flash").write_bytes(raw)
    boot="166 12,0 112 "
    # Put Slash first. Open Boxes, take the Gardevoirite, name the box
    # Ace, preview the next theme, accept and jump to Box 2.
    moves="10,3 19 10,20 25 10,0 18 10,5 15 10,5 14 10,0 26 10,0 20 10,5 21 10,0 21 10,1 19 10,1 25 "
    boxes="10,12 18 10,5 16 10,0 31 "
    take="10,21 21 10,5 13 10,0 25 10,0 28 "
    rename="10,22 16 10,0 19 10,0 15 10,5 14 10,7 13 10,7 13 10,0 14 10,7 12 10,7 13 10,0 18 10,3 30 "
    theme="10,22 19 10,5 14 10,0 24 10,7 22 10,0 21 "
    jump="10,22 18 10,5 13 10,5 13 10,0 26 10,7 16 10,0 23 10,1 26 "
    save="13,10 21 13,0 130 12,1 28"
    changed=session("boxed","team",boot+moves+boxes+take+rename+theme+jump+save,IW_DRAM="8")
    assert raw[:bank]==changed[:bank] and check(changed,1,1)==2
    new=changed[bank:]
    assert new[190]==1  # active box (zero based)
    indices=331+434+4
    assert new[indices:indices+4]==raw[indices+2:indices+4]+raw[indices:indices+2]
    meta=4198-1500
    assert new[meta+40:meta+50]==bytes([0x80,0xa2,0xa4]+[0x50]*6+[19])
    assert new[meta:meta+40]==raw[meta:meta+40] and new[meta+50:4198]==raw[meta+50:4198]
    assert raw[sector+1]==0xe3 and new[sector+1]==new[sector+34]==0
    assert raw[sector+52:sector+32*52]==new[sector+52:sector+32*52]
    # Reloading validates every boxed checksum. Return to Box 1, inspect
    # the stored member with C-up, cycle with R, then save a third time.
    inspect="10,10 26 10,20 40 10,11 36 10,1 22 10,1 22 "
    again=session("readbox","boxed",boot+"10,3 19 "+boxes+inspect+save,IW_DRAM="8")
    assert again[bank:]==new and check(again,0,1)==3 and not again[190]
    assert again[indices:4198]==new[indices:4198]
    assert again[sector:sector+32*52]==new[sector:sector+32*52]
    print("Moves, stored items, box names, themes, active box and 32 boxed records survived a cold boot.")


def eastern():
    # Load a disposable v3 cartridge one chart step west of Route 56.
    # Pass only the raw FlashRAM to the next process, never the CPU state.
    folder.mkdir(exist_ok=True,parents=True)
    def fixture(*args):
        return subprocess.check_output(["build/expedition",*args],
            env={**os.environ,"IW_FULL_PC":"1","IW_TIME":"46800"})
    start="166 12,0 105 "
    save="14,3 24 13,10 24 12,0 125 12,1 36"
    visit="14,3 24 "+"10,5 12 "*3+"12,0 27 10,5 22 12,0 157 "
    trials=[("east-cross",fixture("field","26"),3,27,0,visit),
            ("east-floor",fixture("navel-return"),4,47,176,""),
            ("east-gym",fixture("sea-ruby"),4,50,9,"")]
    for label,original,version,area,local,move in trials:
        assert len(original)==size and check(original,0,version)==1
        assert struct.unpack_from(">H",original,commit+16)==(31200,)
        (folder/(label+".flash")).write_bytes(original)
        changed=session(label+"-save",label,start+move+save,IW_DRAM="8",IW_TIME="13:00:00")
        assert check(changed,1,4)==2 and changed[:bank]==original[:bank]
        after=changed[bank:]
        assert (after[79],after[4503])==(area,local), (label,after[79],after[4503])
        again=session(label+"-reload",label+"-save",start+save,IW_DRAM="8",IW_TIME="13:00:00")
        assert check(again,0,4)==3 and again[bank:]==after
        assert again[79:81]==after[79:81] and again[4414:4504]==after[4414:4504]
        for raw in (again,after):
            assert raw[sector:sector+31200]==original[sector:sector+31200]
        print(label,"v%d to v4, area %d, local %d and 600 PC records survived two cold boots." %
              (version,area,local))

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
    assert a[:8]==b"Orange\0\0" and a[10:12]==b"\0\x04" and not a[23] and a[24]==1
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
                  IW_TIME="13:00:00",IW_DRAM="8")
    # Continue, inspect the party, then write a second generation in the PC.
    second=session("later","story","164 12,0 102 12,20 30 12,0 36 12,1 21 12,1 21 "
                   "12,12 21 12,10 16 12,0 73 12,1 22",IW_TIME="20:30:00",IW_DRAM="8")
    check_story(first,second)

def test():
    # Save on Valencia. Cold boot, go backwards on the chart to the last
    # destination (Navel Gym), then commit the new extended record.
    first=session("first","-","124 12,12 46 14,3 12 16,10 14 8,0 45 16,0 20")
    assert check(first,0,5)==1
    # The starter trio includes Partner Lapras only. Both the seen and
    # caught fields must remember 419 without granting regular Lapras.
    for start in (191,261):
        assert first[start+419//8] & (1 << (419%8))
        assert not first[start+131//8] & (1 << (131%8))
    assert first[4504:4518]==bytes(14)
    assert first[:7]==b"Orange\0"
    open_chart="14,3 18 "+"10,5 12 "*3+"12,0 28 "
    second=session("second","first","124 12,0 66 "+open_chart+"14,4 16 16,0 105 14,3 15 16,10 12 8,0 48 14,1 13")
    assert check(second,0,5)==1 and check(second,1,5)==2
    assert first[:bank]==second[:bank] and first[79]==0 and second[bank+79]==50
    assert struct.unpack_from(">BH",second,bank+4198+17)==(19,1)
    assert struct.unpack_from(">H",second,bank+4298)==(0,)
    assert struct.unpack_from(">I",second,bank+4494)==(1<<(50-32),)
    assert first[331:331+434+72]==second[bank+331:bank+331+434+72]
    third=session("third","second","124 12,0 77 15,3 14 14,20 26")
    assert third==second
    bad=bytearray(second)
    bad[bank+12]^=1
    (folder/"bad.flash").write_bytes(bad)
    recovered=session("recovered","bad","124 12,0 75 12,0 27 15,3 11 15,10 11 12,0 65")
    assert check(recovered,0,5)==1 and check(recovered,1,5)==2
    assert recovered[:bank]==first[:bank]
    # A new game that is dismissed before saving must not mutate either bank.
    # B skips to the logo. Allow the selector to appear, choose New Game,
    # wait out the Dragonite flyby and cancel during the first wake-up prompt.
    cancelled=session("cancel","second","124 12,1 72 11,5 16 13,0 270 12,1 32")
    assert cancelled==second
    print("FlashRAM process restart, backup load, repair and cancellation passed.")

if __name__=="__main__":
    if sys.argv[1:2]==['--upgrade']:
        upgrade(sys.argv[2])
    elif sys.argv[1:]==['--yambera']:
        yambera()
    elif sys.argv[1:]==['--pinkan']:
        pinkan()
    elif sys.argv[1:]==['--menu']:
        menu()
    elif sys.argv[1:]==['--storage']:
        storage()
    elif sys.argv[1:]==['--checkout']:
        checkout()
    elif sys.argv[1:]==['--lesson']:
        lesson()
    elif sys.argv[1:]==['--handoff']:
        handoff()
    elif sys.argv[1:]==['--capture']:
        registration()
    elif sys.argv[1:]==['--capture-box']:
        registration(True)
    elif sys.argv[1:]==['--research']:
        research()
    elif sys.argv[1:]==['--cabinet']:
        cabinet()
    elif sys.argv[1:]==['--eastern']:
        eastern()
    elif sys.argv[1:]==['--boutique']:
        boutique()
    elif sys.argv[1:]==['--transfer']:
        transfer()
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
