"""Capture and time all indoor layouts and representative conversations."""
import csv
import os
from pathlib import Path
from statistics import mean
import n64
from record import save_picture


def check_finishes(data,pitch,shot):
    # Fixed native camera samples, clear of characters and the telemetry
    # row. A missing header used to reveal the same navy as the cutaway.
    # Check both stair directions, the north door and the lab's wing joint.
    openings={16:((58,14),),17:((51,21),),18:((79,12),(159,10)),69:((281,187),)}
    # Each region sits inside the weave or the unoccupied walking surface.
    # Detect the old cream and gold overlays on the home, Link, Center,
    # Mart, gate and Gym surfaces. Exclude the mat binding.
    surfaces={0:((95,220),),7:((124,133),),8:((220,133),),
              14:((105,206),),15:((130,206),),
              47:((39,162),),60:((176,214),),42:((298,198),(157,197)),
              175:((129,200),),179:((144,199),),184:((181,201),),189:((161,200),)}
    def sample(x,z):
        for row in range(z-4,z+5):
            for col in range(x-7,x+8):
                i=row*pitch+col*8
                yield data[i+2],data[i+1],data[i]
    for x,z in openings.get(shot,()):
        clear=sum(rgb==(32,40,72) for rgb in sample(x,z))
        assert clear<5,('open interior seam',shot,x,z,clear)
    for x,z in surfaces.get(shot,()):
        paint=sum(r>225 and g>200 and b<219 for r,g,b in sample(x,z))
        assert paint<5,('painted floor marker',shot,x,z,paint)
    if shot==74:
        # The carpet used to pick up a dark line from the adjacent atlas
        # tile where the room geometry happens to split the floor.
        def brightness(y):
            return mean(sum(data[y*pitch+x*8:y*pitch+x*8+3])/3 for x in range(30,124))
        dip=(brightness(185)+brightness(187))*.5-brightness(186)
        assert abs(dip)<6,('cottage carpet seam',dip)
    if shot==178:
        # The vase used to cover Orange's face at the Kinnow table.
        leaves=sum(g>r+12 and g>b+30 for r,g,b in sample(197,105))
        assert leaves<5,('obstructed Kinnow conversation',leaves)
    if shot==185:
        # Behind the skate shop clerk both sunset panels should be
        # visible above the counter, clear of shelves and the back wall.
        for x,z in ((155,57),(239,64)):
            amber=sum(r>210 and g<190 and b<120 for r,g,b in sample(x,z))
            assert amber>70,('missing skate shop backdrop',x,z,amber)


def check_lab_mat(data,pitch,shot):
    # Each warp leaves the other half of the runner clear. Use the bare
    # half to find the rug, then check for the blue-grey fascia beneath it.
    # A detached rug two tiles past the door has only dark backdrop below.
    x=132 if shot==69 else 82
    def rgb(y):
        i=pitch*y+x*8
        return data[i+2],data[i+1],data[i]
    red=[]
    for y in range(136,226):
        r,g,b=rgb(y)
        if r-g>88 and r-b>75:red.append(y)
    assert len(red)>10,('missing lab mat',shot,len(red))
    support=0
    for y in range(red[-1]+2,red[-1]+10):
        r,g,b=rgb(y)
        support+=b>90 and g>82 and b>=r
    assert support>=3,('detached lab mat',shot,red[-1],support)


def run():
    out=Path(os.getenv('IW_REPLAY_DIR','build/room-view'))
    out.mkdir(parents=True,exist_ok=True)
    last=-1
    frames=[]
    seen={}
    n64.start(os.getenv('IW_ROM','RoomView.z64'))
    try:
        with (out/'frames.csv').open('w',newline='',buffering=1) as fp:
            log=csv.writer(fp)
            log.writerow(('scene','tick','work_ms'))
            for _ in range(5000):
                frame=n64.advance(set())
                if not frame:continue
                data,_,_,pitch=frame
                magic,shot,tick,work,total=[
                    sum((data[8*(13+k*48+i*4)+2]>127)<<i for i in range(12))
                    for k in range(5)]
                if magic!=0x951 or last==shot*6+tick:continue
                assert total>=204 and shot<total and tick<6,(shot,tick,total)
                assert last+1==shot*6+tick,(last,shot,tick)
                last+=1
                log.writerow((shot,tick,work/10))
                # Keep the final three warm frames and exclude loading.
                if tick>=3:frames.append(work/10)
                if tick!=5:continue
                # Compare full game pixels, excluding the telemetry row.
                # Revisit the previous rooms after swapping atlases and
                # rendering a different staged model in the lab.
                if shot in (0,14,15,65,129,139,149,153,160,162,163):
                    seen[shot]=bytes(data[pitch:])
                elif shot in (34,35,36,38,67,68,154,155,156,168,169,170):
                    prior={34:14,35:0,36:15,38:14,67:0,68:65,154:129,155:139,156:153,168:162,169:163,170:160}[shot]
                    assert seen[prior]==bytes(data[pitch:]), ('stale atlas',shot,prior)
                if shot==total-6:
                    seen[shot]=bytes(data[pitch:])
                if shot==total-5:
                    # The bed and only its own patch of carpet change.
                    assert seen[shot-1]!=bytes(data[pitch:]),'bed still present'
                    clean=0
                    for y in range(167,188):
                        for x in range(271,288):
                            i=y*pitch+x*8
                            clean+=data[i+2]>194 and data[i+1]>177
                    assert clean>320,('missing clean carpet',clean)
                if shot==total-4:
                    assert seen[total-6]==bytes(data[pitch:]),'stale bed or carpet'
                if shot==total-1:
                    # Seven purchased items should be missing from the Curio Shop.
                    assert seen[149]!=bytes(data[pitch:]),'stale Curio Shop inventory'
                if shot in (69,70):check_lab_mat(data,pitch,shot)
                check_finishes(data,pitch,shot)
                if 80<=shot<=102:
                    # The pool has no fourth wall. Looking out through the
                    # entrance used to show the navy clear color in a band
                    # across the top. Scattered rock pixels also match.
                    clear=sum(data[i:i+3]==bytes((72,40,32))
                              for y in range(2,14)
                              for i in range(y*pitch+8*8,y*pitch+8*306,8))
                    assert clear<160,('open gym wall',shot,clear)
                save_picture(out/f'{shot:02}.png',frame)
                if (shot+1)%8==0:
                    costs=frames[-24:]
                    print(f'Rooms {shot-7} to {shot}, {mean(costs):.2f} ms mean, {max(costs):.1f} ms peak',flush=True)
                if shot+1==total:break
            else:
                if frame:save_picture(out/'failure.png',frame)
                raise AssertionError(last)
    finally:
        n64.finish()
    assert len(frames)==total*3
    print(f'{total} room views, {mean(frames):.2f} ms mean, {max(frames):.1f} ms peak')


if __name__=='__main__':
    run()
