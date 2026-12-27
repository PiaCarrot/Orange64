"""Convert the supplied Pokémon Stadium and Stadium 2 US model archives.

The packed battle file contains only the selected meshes, motion and textures.
Build with Python 3, NumPy and Pillow. See also tools/battle_sprites.py.
The resource layouts correspond to geo_layout.c, 12D80.c and 17300.c in the
supplied Stadium decompilation. All pointers below are fragment-relative.
"""
import argparse
import math
from collections import Counter, defaultdict
from dataclasses import dataclass
from pathlib import Path
from struct import pack, pack_into, unpack_from
from zipfile import ZipFile

import numpy as np
from PIL import Image, ImageDraw

from battle_sprites import ROOT
from formats.mesh_io import encode, mesh_batches
from stadium_audio import read_rom, u32, yay0

SPECIES = dict(enumerate("""
    bulbasaur ivysaur venusaur charmander charmeleon charizard squirtle wartortle blastoise caterpie
    metapod butterfree weedle kakuna beedrill pidgey pidgeotto pidgeot rattata raticate
    spearow fearow ekans arbok pikachu raichu sandshrew sandslash nidoran_f nidorina
    nidoqueen nidoran_m nidorino nidoking clefairy clefable vulpix ninetales jigglypuff wigglytuff
    zubat golbat oddish gloom vileplume paras parasect venonat venomoth diglett
    dugtrio meowth persian psyduck golduck mankey primeape growlithe arcanine poliwag
    poliwhirl poliwrath abra kadabra alakazam machop machoke machamp bellsprout weepinbell
    victreebel tentacool tentacruel geodude graveler golem ponyta rapidash slowpoke slowbro
    magnemite magneton farfetch_d doduo dodrio seel dewgong grimer muk shellder
    cloyster gastly haunter gengar onix drowzee hypno krabby kingler voltorb
    electrode exeggcute exeggutor cubone marowak hitmonlee hitmonchan lickitung koffing weezing
    rhyhorn rhydon chansey tangela kangaskhan horsea seadra goldeen seaking staryu
    starmie mr__mime scyther jynx electabuzz magmar pinsir tauros magikarp gyarados
    lapras ditto eevee vaporeon jolteon flareon porygon omanyte omastar kabuto
    kabutops aerodactyl snorlax articuno zapdos moltres dratini dragonair dragonite mewtwo mew
""".split(),1))
JOHTO = dict(enumerate("""
    chikorita bayleef meganium cyndaquil quilava typhlosion totodile croconaw feraligatr
    sentret furret hoothoot noctowl ledyba ledian spinarak ariados crobat chinchou lanturn
    pichu cleffa igglybuff togepi togetic natu xatu mareep flaaffy ampharos bellossom
    marill azumarill sudowoodo politoed hoppip skiploom jumpluff aipom sunkern sunflora
    yanma wooper quagsire espeon umbreon murkrow slowking misdreavus unown wobbuffet
    girafarig pineco forretress dunsparce gligar steelix snubbull granbull qwilfish scizor
    shuckle heracross sneasel teddiursa ursaring slugma magcargo swinub piloswine corsola
    remoraid octillery delibird mantine skarmory houndour houndoom kingdra phanpy donphan
    porygon2 stantler smeargle tyrogue hitmontop smoochum elekid magby miltank blissey
    raikou entei suicune larvitar pupitar tyranitar lugia ho_oh celebi
""".split(),152))
GS_ARCHIVE='Pokemon Stadium 2 (USA).zip'
SPECIES.update(JOHTO)


def island_species(species):
    if 152<=species<=200:
        return species-1
    if 202<=species<=251:
        return species-2
    return {151:417,201:418,278:254}.get(species,species)


def read_stadium2(path):
    if path.suffix.lower()=='.zip':
        with ZipFile(path) as source:
            name, = (p for p in source.namelist() if p.lower().endswith('.z64'))
            data=source.read(name)
    else:
        data=path.read_bytes()
    if len(data)!=0x4000000 or data[59:64]!=b'NP3E\x00':
        raise ValueError('Use the supplied Pokémon Stadium 2 (USA) version 1.0 .z64 or ZIP')
    return data


def gs_segment(rom,base,index):
    offset,size=unpack_from('>II',rom,base+index*16)
    return rom[base+offset:base+offset+size]


class ModelFiles:
    """Lossless source fragments from keep_models.py's Full-Poly archive."""
    def __init__(self, folder):
        self.folder=folder

    def read(self, species, ext):
        bank='Stadium' if species<152 else 'Stadium-2'
        source,=(self.folder/bank).glob(f'{species:03}-*.{ext}')
        return source.read_bytes()


def gs_fragment(rom, species):
    # Stadium 2 separates animation tracks from the geometry fragment.
    # Rebase its four local array offsets into the same in-memory image
    # as the original face tracks and display lists.
    index=species+1
    raw=rom.read(species,'model') if isinstance(rom,ModelFiles) else gs_segment(rom,0x27ed000,index)
    data=bytearray(yay0(raw,24) if raw[:8]==b'PERS-SZP' else raw)
    root=((u32(data,44)<<16)+unpack_from('>h',data,50)[0])&0xfffff
    archive=rom.read(species,'motion') if isinstance(rom,ModelFiles) else gs_segment(rom,0x2d7d000,index)
    table=ptr(data,root+12)
    bases=[]
    for i in range(1,u32(archive,12)+1):
        motion=gs_segment(archive,0,i)
        base=len(data)
        header=base+u32(motion,0)
        data.extend(motion)
        bases.append(0x8ff00000+header)
        for offset in range(header+12,header+28,4):
            pack_into('>I',data,offset,0x8ff00000+base+u32(data,offset))
    for j in range(data[root+4]):
        at=table+j*4
        pack_into('>I',data,at,bases[u32(data,at)])
    return bytes(data)

# Numeric IDs of the supplied IslandWalker forms that use the base shape
# with their own color pages. All other regional forms use their exact
# sprite art. The partners have the same shape and colors as their bases.
FORMS = {10:[469],11:[470],12:[471],43:[472],44:[473],45:[474],
         69:[476],70:[477],71:[478,512,551],46:[479],47:[480],95:[481],
         6:[502,503],3:[504],9:[505],15:[506],18:[507],26:[508,509],
         36:[510],65:[511],80:[513],94:[514],115:[515],121:[516],
         127:[517],130:[518],142:[519],149:[520],150:[521,522],
         182:[475],208:[482,526,550],154:[523],160:[524],181:[525],
         212:[527],214:[528],227:[529],229:[530],248:[531]}
PARTNERS = {131:419,147:484,133:485,25:486,148:487,149:488,52:493}
SLOT_BYTES = 37152

# Eyelid pages verified against the cartridge material sheets. Face track
# zero may instead be a mouth, crystal or marking. Leave those alone.
BLINK = {}
for distance,group in [
    (1,[3,16,17,18,19,21,22,28,43,45,50,51,56,57,58,80,82,85,96,99,
        101,109,110,115,129,133,137,142]),
    (2,[1,2,4,5,6,7,8,9,11,12,13,20,23,24,25,26,27,29,30,31,32,33,34,
        35,37,38,40,42,46,52,53,55,59,60,61,66,67,68,69,72,73,74,75,
        78,79,83,86,87,89,91,93,94,97,98,102,103,104,105,106,107,
        108,111,113,114,116,117,118,123,125,126,127,128,130,131,134,
        135,136,141,144,145,146,147,149,150,151]),
    (3,[39,76,81,95,119,148]),
    (1,[163,184,194,221,245]),
    (2,[156,157,158,159,160,164,168,171,173,175,177,178,179,180,181,
        182,183,185,189,190,193,196,197,198,203,204,205,207,208,209,210,
        211,212,214,215,216,217,218,219,222,223,224,225,226,227,228,229,
        232,233,234,236,237,239,240,241,242,243,244,246,248,249,250]),
    (3,[152,153,154,188,201]),
    (4,[191,238])]:
    BLINK.update(dict.fromkeys(group,distance))

# Two characteristic body motions per species. The values are Stadium move
# IDs selecting authentic motion/face pairs. They never decide battle rules.
# See docs/stadium-motion.md for source evidence and the resulting clip IDs.
ATTACKS = {1:(22,33), 4:(33,98), 7:(1,33), 16:(16,33), 19:(45,33),
           25:(84,98), 29:(10,33), 32:(40,33), 130:(55,165), 133:(1,33),
           147:(45,33), 12:(16,33)}
COUNTS = (27,33,21,42,27,13)  # 30 Hz. Keep in sync with src/monsters.c.
# Selected native footsteps in the US cartridges. Each entry gives
# the local clip, first pose and closing pose of a continuous gait.
# Many battle rigs alias clip 1 to idle, so inspect the run inside
# a rush, recovery or charge instead of assuming a shared walk slot.
STRIDES = {
    1:(7,87,93), 4:(4,66,74), 13:(4,95,118), 20:(5,76,101), 29:(5,87,99),
    30:(3,39,49), 31:(4,56,64), 32:(5,86,93), 33:(3,40,52), 39:(3,12,20),
    40:(7,70,87), 44:(4,97,101), 46:(5,61,81), 48:(3,34,40), 52:(3,47,59),
    61:(7,79,93), 66:(7,144,155), 67:(7,76,90), 77:(7,69,80), 78:(6,59,82),
    79:(4,62,74), 80:(4,52,62), 83:(3,52,68), 85:(7,66,78), 96:(3,80,88),
    98:(3,52,60), 99:(3,54,62), 111:(3,52,63), 112:(4,54,64), 122:(4,40,52),
    126:(5,53,69), 135:(9,77,93), 140:(3,36,42), 152:(5,56,68), 155:(3,90,106),
    158:(5,31,43), 167:(5,0,17), 172:(5,26,38), 175:(5,31,43), 185:(5,8,20),
    209:(5,57,62), 210:(5,36,43), 214:(5,49,57), 225:(5,8,19), 235:(3,68,86),
    238:(2,26,38), 240:(3,60,81),
}


def move_table(rom, species):
    if species>=152:
        records = rom.read(species,'moves') if isinstance(rom,ModelFiles) else gs_segment(rom,0x1718000,species)
        assert len(records)==0x1530
        return [records[i:i+20] for i in range(0,20*270,20)],251
    if isinstance(rom,ModelFiles):
        rows=rom.read(species,'moves')
        assert len(rows)==0xb90
        return [rows[i:i+16] for i in range(0,0xb90,16)],165
    base={0:0x70d3a0, 2:0x70e6b0}[rom[63]] + (species-1)*0xb90
    return [rom[base+i:base+i+16] for i in range(0,0xb90,16)],165


def action_rows(rom, species):
    rows,moves=move_table(rom,species)
    def record(index):
        return rows[index]
    hit,ko=record(moves+3),record(moves+2)
    if species in ATTACKS:
        ordinary,critical = (record(x-1) for x in ATTACKS[species])
    else:
        # Prefer a close-range strike and a stronger lunge. A number of
        # species use the very same clip for Quick Attack and Tackle. When
        # that happens, select a genuinely different native clip in order.
        skip = {0,255,hit[0],ko[0]}
        def choose(preferred):
            for move in (*preferred,*range(1,moves+1)):
                row = record(move-1)
                if row[0] not in skip:
                    skip.add(row[0])
                    return row
            if species>=152:
                # 13 Johto rigs have one attacking motion for all 251 moves.
                return ordinary
            raise ValueError(f'Missing attack animation for {species}')
        ordinary = choose((10,1,44,64,22,52,55,84,45,33))
        critical = choose((38,98,163,33,34,63,23,85,53))
    rows = [ordinary,critical,hit,ko]
    assert all(row[0] for row in rows)
    return rows


# When a signature elemental/bodily move has its own unused native attack,
# retain that take before generic motions shared by many unrelated moves.
SIGNATURE={}
for moves,ids in [
    ((22,75,76), (1,2,3,43,44,45,69,70,71,102,103,114,152,153,154,182,187,188,189,191,192)),
    ((52,53,126), (4,5,6,37,38,58,59,77,78,126,136,146,155,156,157,218,219,228,229,240,244,250)),
    ((55,56,57), (7,8,9,54,55,60,61,62,72,73,79,80,86,87,90,91,98,99,116,117,118,119,120,
                   121,129,130,131,134,138,139,140,141,158,159,160,170,171,183,184,186,194,195,
                   199,211,222,223,224,226,230,245)),
    ((84,85,87), (25,26,81,82,100,101,125,135,145,172,179,180,181,239,243)),
    ((93,94,60), (63,64,65,79,80,96,97,122,124,150,151,177,178,196,199,201,202,203,238,249,251)),
    ((16,64,17), (16,17,18,21,22,83,84,85,142,163,164,169,177,178,198,227)),
    ((58,59,62), (86,87,91,124,131,144,215,220,221,225,238)),
    ((82,63), (147,148,149,230,248)),
    ((89,88,90), (27,28,50,51,74,75,76,95,104,105,111,112,185,208,231,232,246,247)),
    ((2,67,69), (56,57,66,67,68,106,107,214,236,237)),
    ((47,3), (35,36,39,40,113,173,174,175,176,242)),
    ((122,95,109), (92,93,94,108,200)),
    ((40,51,124), (13,14,15,23,24,29,30,31,32,33,34,41,42,48,49,88,89,109,110,167,168)),
    ((141,81), (10,11,12,46,47,123,127,165,166,193,204,205,212,213)),
]:
    for species in ids:
        SIGNATURE.setdefault(species,moves)


def extra_action(rom, species):
    """An iconic, or otherwise most frequently used, missing motion."""
    rows,count=move_table(rom,species)
    avoid={0,255,*(row[0] for row in action_rows(rom,species))}
    clips=defaultdict(list)
    for row in rows[:count]:
        if row[0] not in avoid:
            clips[row[0]].append(row)
    if not clips:
        return None
    for move in SIGNATURE.get(species,()):
        if rows[move-1][0] in clips:
            return rows[move-1]
    choices=max(clips.values(),key=len)
    return max(choices,key=lambda row:sum(x[1]==row[1] for x in choices))


def ptr(data, address):
    slot = u32(data, address)
    offset = slot & 0xfffff
    if slot >> 20 != 0x8ff or offset >= len(data):
        raise ValueError(f'Bad fragment pointer {slot:#x} at {address:#x}')
    return offset


def fragment(rom, species):
    if species>=152:
        data=gs_fragment(rom,species)
    else:
        if isinstance(rom,ModelFiles):
            entry=rom.read(species,'model')
        else:
            base = {0: 0x920000, 2: 0x919000}[rom[63]]
            assert u32(rom, base + 12) == 215
            entry=gs_segment(rom,base,species)
        # Starmie's fragment is stored verbatim in the US cartridge.
        data = yay0(entry, 24) if entry[:8] == b'PERS-SZP' else entry
    assert data[8:16] == b'FRAGMENT'
    # The entry stub returns a descriptor via LUI and signed ADDIU.
    addr = (u32(data, 44) << 16) + unpack_from('>h', data, 50)[0]
    root = addr & 0xfffff
    index, layouts, motions, faces = unpack_from('>HHBB', data, root)
    assert index == species and layouts == 1
    def table(p, count):
        offset = ptr(data, p)
        return [ptr(data, offset+4*i) for i in range(count)]
    return data, table(root+8, 1)[0], table(root+12, motions), table(root+16, faces)


def hierarchy(data, pc):
    sizes = {1:4, 3:8, 4:4, 5:4, 6:4, 8:12, 9:4, 0x14:12, 0x28:4, 0x29:4, 0x17:20, 0x18:8,
             0x1c:16, 0x1d:28, 0x1e:8, 0x21:16, 0x22:8, 0x23:16, 0x24:4, 0x25:4}
    stack = []
    for _ in range(10000):
        cmd = data[pc]
        yield pc, cmd
        if cmd == 1:
            assert not stack
            return
        if cmd == 3:
            stack.append(pc+8)
            pc = ptr(data, pc+4)
        elif cmd == 4:
            pc = stack.pop()
        else:
            pc += sizes[cmd]
    raise ValueError('Unterminated geometry hierarchy')


def display_list(data, pc):
    for addr in range(pc, len(data), 8):
        if data[addr] == 0xdf:
            return
        yield addr, data[addr]
    raise ValueError('Unterminated display list')


def rgba5551(raw):
    rgb = [((raw >> shift) & 31) * 255 // 31 for shift in (11, 6, 1)]
    return np.stack([*rgb, (raw & 1) * 255], axis=-1).astype('uint8')


def texture(data, layout, texno, palno):
    info = ptr(data, layout+8) + 12*texno
    fmt, depth, w, h, count = unpack_from('>BBHHH', data, info)
    assert count == w*h and count <= (4096 if depth==1 else 2048)
    addr = ptr(data, info+8)
    if fmt == 0 and depth == 2:
        raw = np.frombuffer(data, '>u2', count, addr).reshape(h,w)
        pixels = rgba5551(raw)
    elif fmt == 0 and depth == 3:
        pixels = np.frombuffer(data,'u1',4*count,addr).reshape(h,w,4)
    elif fmt == 2 and depth in (0, 1) and palno >= 0:
        palette = ptr(data, layout+12) + 12*palno
        inks = u32(data, palette)
        table = np.frombuffer(data, '>u2', inks, ptr(data, palette+4))
        if depth == 0:
            raw = np.frombuffer(data, 'u1', count//2, addr)
            raw = np.stack([raw >> 4, raw & 15], axis=-1).reshape(h,w)
        else:
            raw = np.frombuffer(data, 'u1', count, addr).reshape(h,w)
        pixels = rgba5551(table[raw])
    elif fmt == 4 and depth == 1:
        raw = np.frombuffer(data, 'u1', count, addr).reshape(h,w)
        pixels = np.stack([raw,raw,raw,np.full_like(raw,255)],axis=-1)
    elif fmt == 3 and depth == 2:
        raw = np.frombuffer(data, 'u1', count*2, addr).reshape(h,w,2)
        pixels = raw[:,:,[0,0,0,1]]
    elif fmt == 3 and depth == 1:
        raw=np.frombuffer(data,'u1',count,addr).reshape(h,w)
        shade=(raw>>4)*17
        pixels=np.stack([shade,shade,shade,(raw&15)*17],axis=-1)
    else:
        raise ValueError((texno, fmt, depth, palno))
    return Image.fromarray(pixels)


@dataclass
class Joint:
    parent: int
    slot: int
    flags: int
    track: int
    bind: tuple


def cluster_triangles(triangles):
    """Keep nearby triangles sharing vertices in the same Tiny3D upload."""
    adjacent=defaultdict(set)
    points=[]
    for i,tri in enumerate(triangles):
        points.append(frozenset(tri))
        for v in tri:
            adjacent[v].add(i)
    remaining=set(range(len(triangles)))
    active=set()
    batch=set()
    ordered=[]
    count=0
    def score(i):
        return len(points[i]-batch),sum(len(adjacent[v]) for v in points[i]),i
    while remaining:
        pick=min(active,key=score) if active else min(remaining)
        if len(batch|points[pick])>54 or count==96:
            count=0
            active.clear()
            batch.clear()
            continue
        count+=1
        remaining.remove(pick)
        batch.update(points[pick])
        for v in triangles[pick]:
            adjacent[v].discard(pick)
            active.update(adjacent[v])
        active.discard(pick)
        ordered.append(triangles[pick])
    def vertices(faces):
        active=set()
        total=count=0
        for tri in faces:
            if len(active.union(tri))>54 or count==96:
                total+=(len(active)+1)&~1
                active.clear()
                count=0
            active.update(tri)
            count+=1
        return total+((len(active)+1)&~1)
    assert Counter(ordered)==Counter(triangles)
    return ordered if vertices(ordered)<vertices(triangles) else triangles


class Model:
    def __init__(self, rom, species):
        self.pbr=False
        self.stride=species in STRIDES
        self.species = species
        data, layout, self.motion, self.faces = fragment(rom, species)
        self.data = data
        self.layout = layout
        self.actions = action_rows(rom,species)
        extra=extra_action(rom,species)
        if extra:
            self.actions.append(extra)
        self.channels = {}
        self.joints = []
        self.tris = defaultdict(list)
        self.textures = {}
        self.mirror = set()
        self.mirror_t = set()
        self.eyes = None
        self.fire = None
        # A parent DL can preload some of the RSP cache, to be stitched to
        # the child joint's transformed vertices by a later DL.
        active = []
        cache = [None]*32
        current = material = -1
        # Stadium 2 display lists sometimes load a sibling's vertices
        # before the corresponding node occurs in hierarchy order.
        by_slot={}
        environment=-1
        reflections=set()
        if species>=152:
            ids=[data[p+1] for p,c in hierarchy(data,layout) if c==0x1d]
            assert len(ids)==len(set(ids))
            by_slot={slot:i for i,slot in enumerate(ids)}
            count=unpack_from('>H',data,layout+2)[0]
            table=ptr(data,layout+8)
            images={u32(data,table+12*i+8):i for i in range(count)}
        for p,cmd in hierarchy(data,layout):
            if cmd == 5:
                active.append(current)
            elif cmd == 6:
                # A callback group may close then reopen this same joint.
                current = active.pop()
            elif cmd == 0x1d:
                slot,flags,track,*bind = unpack_from('>BBB6h3i', data, p+1)
                current = len(self.joints)
                self.joints.append(Joint(active[-1],slot,flags,track,tuple(bind)))
            elif cmd == 0x23:
                face,_,material,palette = unpack_from('>hIhh',data,p+2)
                if material >= 0:
                    environment=-1
                    if material not in self.textures:
                        self.textures[material] = texture(data,layout,material,palette)
                    if face == 0:
                        self.eyes = material
                    if 0 <= face < 3:
                        # Butterfree uses the same eye page and expression
                        # sequence on both sides of its head.
                        self.channels.setdefault(material,(face,palette))
                    setup = ptr(data,p+4)
                    for offset, op in display_list(data,setup):
                        if op == 0xf5 and (u32(data,offset+4) >> 24) == 0:
                            if u32(data,offset+4) & 0x100:
                                self.mirror.add(material)
                            if u32(data,offset+4) & 0x40000:
                                self.mirror_t.add(material)
            elif cmd==8 and species>=152 and u32(data,p+4)==0x81000140:
                # Johto's reflective skins are selected by a material
                # callback. Follow its image descriptor into the original
                # texture table, including Umbreon's separate ring strips.
                callback=ptr(data,ptr(data,p+8))
                environment=-1
                if u32(data,callback):
                    desc=ptr(data,callback)
                    environment=images[u32(data,desc)]
                    if environment not in self.textures:
                        self.textures[environment]=texture(data,layout,environment,-1)
                    if u32(data,callback+12) and self.textures[environment].size==(32,32):
                        reflections.add(environment)
            elif cmd == 8 and u32(data,p+4)==0x810000d8:
                # The Charizard line and Magmar expose a flame socket and
                # eight separate 32x64 intensity images in the fragment.
                pointer = ptr(data,p+8)
                frames = [ptr(data,pointer+8+4*i) for i in range(8)]
                self.fire = active[-1], frames
            elif cmd in (0x1e, 0x22) and u32(data,p+4):
                bone = active[-1]
                page=material if material>=0 else environment
                if cmd == 0x1e:
                    slot = unpack_from('>H',data,p+2)[0]
                    bone = by_slot[slot] if by_slot else next(
                        j for j in reversed(active) if j >= 0 and self.joints[j].slot == slot)
                assert bone >= 0
                for offset, op in display_list(data,ptr(data,p+4)):
                    if op == 1:
                        count = (u32(data,offset) >> 12) & 255
                        first = (data[offset+3] >> 1) - count
                        assert 0 <= first < first+count <= 32
                        src = ptr(data,offset+4)
                        for i in range(count):
                            x,y,z,flag,s,t,a,b,c,alpha = unpack_from(
                                '>hhhHhhbbbB',data,src+16*i)
                            # A few small bind-space parts have a native
                            # scale >8. Trade one bit of matrix range for
                            # one bit in the vertex positions, losslessly.
                            if species in (166,237):
                                x,y,z=x*2,y*2,z*2
                            cache[first+i] = (bone,x,y,z,s,t,a,b,c)
                    elif op in (5, 6):
                        for k in range(1, (6 if op == 6 else 2), 4):
                            tri = tuple(cache[j//2] for j in data[offset+k:offset+k+3])
                            assert None not in tri
                            # Discard only faces with two identical points
                            # on the same joint, degenerate in every pose.
                            if len({v[:4] for v in tri}) == 3:
                                self.tris[page].append(tri)
                    else:
                        assert op == 0xd9
        assert not active
        assert all(slot in self.textures or slot == -1 for slot in self.tris)
        # Pikachu's surfing prop is scaled to zero in the battle idle.
        if species == 25:
            for n in range(33,38):
                del self.tris[n], self.textures[n]
        self.closed_pages = {}
        self.closed = {}
        if species in BLINK:
            shut = self.eyes + BLINK[species]
            self.closed_pages[self.eyes] = shut
            self.closed[self.eyes] = texture(data,layout,shut,self.channels[self.eyes][1])
        if species == 130:
            self.closed_pages[15] = 17
            self.closed[15] = texture(data,layout,17,-1)
        if species==88:
            # The ooze page is controlled by a separate shader callback,
            # outside the three face selectors available to the renderer.
            del self.channels[9]
        elif species==89:
            # Muk's secondary body uses an animated ooze combiner in
            # Stadium. Its texture is solid black before that pass.
            self.textures[2] = self.textures[1].copy()
        if species in (88,89):
            # The native material callback switches back to the body
            # immediately after both eye patches. Reusing the eyes for the
            # following skin strips leaves a white patch on the forehead.
            end=20 if species==88 else 8
            self.tris[1].extend(self.tris[4][end:])
            del self.tris[4][end:]
        if reflections:
            # The original callback generates UVs from the illuminated
            # normals. Bake a neutral-pose reflection so the ambient detail
            # survives without running an extra shader per combatant.
            neutral=self.poses()[0]
            def reflected(v):
                n=neutral[v[0],:,:3]@np.array(v[6:])
                nx,ny,_=n/max(.001,np.linalg.norm(n))
                return (*v[:4],round(496+432*nx),round(496+432*ny),*v[6:])
            for page in reflections:
                self.tris[page]=[tuple(map(reflected,t)) for t in self.tris[page]]
        if species==193:
            # The translucent wing membrane lies below an RGBA5551
            # alpha threshold. Give it a cool translucent-looking tint.
            for k in (2,3):
                pixels=np.array(self.textures[k])
                pixels[:,:,:3]=np.rint(pixels[:,:,:3]*np.array([.78,.93,1]))
                pixels[:,:,3]=np.where(pixels[:,:,3]>32,255,0)
                self.textures[k]=Image.fromarray(pixels)
        assert all(img.size == self.textures[k].size for k,img in self.closed.items())
        for k,tris in self.tris.items():
            self.tris[k]=cluster_triangles(tris)
        self.used = sorted({v[0] for faces in self.tris.values() for tri in faces for v in tri}
                           | ({self.fire[0]} if self.fire else set()))

    def expressions(self, script):
        """Read the native texture-page tracks from src/18140.c."""
        if script == 255:
            return []
        header = self.faces[script]
        count = unpack_from('>H',self.data,header+8)[0]
        table, frames = (ptr(self.data,header+k) for k in (12,16))
        tracks = []
        for channel in range(count):
            n,start = unpack_from('>HH',self.data,table+4*channel)
            tracks.append(self.data[frames+start:frames+start+n])
        return tracks

    def poses(self, clip=0):
        """Evaluate Stadium local joint tracks with the original XYZ Euler order.

        Constant channels are inline. Variable channels are bit offsets into
        three independent sample streams. Track 255 denotes a bind-only joint.
        """
        if self.species==143 and clip==0:
            # In Stadium Snorlax lies with its feet directly between the
            # camera and face. Loop the seated stretch from the same rig.
            sit=self.poses(2)[26:55]
            return np.concatenate((sit,sit[-2:0:-1]))
        data = self.data
        header = self.motion[clip]
        flags, _, start, loop, channels, count = unpack_from('>Hhhhhh', data, header)
        assert start == 0 and loop == 0 and channels%3 == 0
        table, scales, angles, translations = (ptr(data,header+n) for n in (12,16,20,24))

        def packed(offset, start, n, width):
            bits = np.unpackbits(np.frombuffer(data,dtype=np.uint8,count=((start+n)*width+7)//8,offset=offset))
            vals = bits[start*width:(start+n)*width].reshape(n,width)
            coeff = 1 << np.arange(width-1,-1,-1)
            coeff[0] *= -1
            return vals @ coeff

        def spline(address,index,n,split):
            # Stadium src/17300.c uses Hermite segments for five species,
            # with either a shared tangent or separate in/out tangents.
            if n<2:
                return index-65536 if index>=32768 else index
            stride = 4 if split else 3
            points = np.frombuffer(data,'>i2',n*stride,address+index*2).reshape(n,stride)
            t = np.arange(count).clip(points[0,0],points[-1,0])
            left = np.searchsorted(points[:,0],t,'right').clip(1,n-1)-1
            a,b = points[left],points[left+1]
            span = b[:,0]-a[:,0]
            u = (t-a[:,0])/span
            ease = u*u*(3-2*u)
            return (1-ease)*a[:,1]+ease*b[:,1]+u*(1-u)*span/30*((1-u)*a[:,-1]-u*b[:,2])

        samples = np.zeros((count,channels,3))
        for ch in range(channels):
            vc,ac,tc,curve,v,a,t = unpack_from('>BBBBHHH',data,table+10*ch)
            if flags & 8:
                samples[:,ch,0] = spline(scales,v,vc,curve&4)*10
                samples[:,ch,1] = spline(angles,a,ac,curve&2)*(4096/3600)
                samples[:,ch,2] = spline(translations,t,tc,curve&1)
                continue
            assert min(vc,ac,tc) > 0
            def pad(values):
                return np.pad(values,(0,count-len(values)),mode='edge')
            samples[:,ch,0] = v if vc == 1 else pad(np.frombuffer(data,'>i2',vc,scales+2*v))
            samples[:,ch,1] = a if ac == 1 else pad(packed(angles,a,ac,12))
            width = 16 if flags & 4 else 12
            if tc == 1:
                samples[:,ch,2] = t-(1<<width) if t&(1<<(width-1)) else t
            else:
                samples[:,ch,2] = pad(packed(translations,t,tc,width))

        matrices = np.zeros((len(self.joints)+1,count,4,4))
        matrices[-1] = np.eye(4)
        extra = np.ones((len(self.joints)+1,count,3))
        for i,j in enumerate(self.joints):
            if j.track != 255:
                triplet = samples[:,j.track*3:j.track*3+3]
                xyz = triplet[:,:,2]
                rotation = triplet[:,:,1] * (math.pi/2048)
                scale = triplet[:,:,0] / 1000
            else:
                xyz = np.broadcast_to(j.bind[:3],(count,3))
                rotation = np.broadcast_to(j.bind[3:6],(count,3))*(math.pi/32768)
                scale = np.broadcast_to(j.bind[6:],(count,3))/65536
            # Model layouts distinguish ordinary transforms from joints
            # whose parent scales multiply the offset before local rotation.
            sx,sy,sz = np.sin(rotation).T
            cx,cy,cz = np.cos(rotation).T
            local = np.zeros((count,4,4))
            local[:,0,:3] = np.array([cy*cz,sx*sy*cz-cx*sz,cx*sy*cz+sx*sz]).T
            local[:,1,:3] = np.array([cy*sz,sx*sy*sz+cx*cz,cx*sy*sz-sx*cz]).T
            local[:,2,:3] = np.array([-sy,sx*cy,cx*cy]).T
            local[:,3,3] = 1
            if j.flags == 1:
                extra[i] = extra[j.parent]*scale
                local[:,:3,3] = xyz*extra[j.parent]
            else:
                assert j.flags in (0,2)
                local[:,:3,:3] *= scale[:,None,:]
                local[:,:3,3] = xyz
            matrices[i] = matrices[j.parent] @ local
        matrices[:,:,:3,:3] *= extra[:,:,None,:]
        if self.species in (166,237):
            matrices[:,:,:3,:3]*=.5
        return matrices[:-1,:,:3,:].swapaxes(0,1)


def atlas(path, models, scale=2):
    """Material numbers are the original texture IDs in the resource table."""
    size = max(max(m.textures) for m in models)+1
    tile, height = 68*scale, 68*scale+16
    out = Image.new('RGB',(42+tile*min(8,size),height*sum(max(m.textures)//8+1 for m in models)),
                    (49,53,71))
    paint = ImageDraw.Draw(out)
    row = 0
    for model in models:
        paint.text((5,row*height+12),str(model.species),fill='white')
        for slot,img in model.textures.items():
            x,y = 42+tile*(slot%8),(row+slot//8)*height
            preview = img.resize((img.width*scale,img.height*scale),Image.Resampling.NEAREST)
            out.paste(preview,(x,y+17),preview)
            label = f'{slot}' + (' (eyes)' if slot == model.eyes else '')
            paint.text((x,y),label,fill='white')
        row += max(model.textures)//8 + 1
    out.save(path)


# Vertices use Q13. Pose matrices use Q12 for long throws and squash.
# highest point over the loop. Preserve Pidgey's clearance and wing sweep.
ONE = 8192


def fixed(values):
    q = np.rint(values*4096)
    assert np.all(q >= -32768) and np.all(q < 32768)
    return q.astype('>i2')


def blastoise_idle(model):
    """Use the deployed idle and give the shell clearance at the battle lens."""
    # The two 59-frame clips share breathing and footwork. Clip 0 reduces
    # the barrels to a tenth of their length. Clip 1 opens the covers and
    # deploys both weapons, aimed sideways for Stadium's original camera.
    p=model.poses(1)

    def turn(first,end,pivot,axis,degrees):
        a,b=(axis+1)%3,(axis+2)%3
        angle=math.radians(degrees)
        c,s=math.cos(angle),math.sin(angle)
        r=np.eye(3)
        r[a,a]=r[b,b]=c
        r[a,b],r[b,a]=-s,s
        center=p[:,pivot,None,:,3].copy()
        joints=p[:,first:end]
        joints[:,:,:,3]-=center
        joints[:]=np.einsum('ij,fvjk->fvik',r,joints)
        joints[:,:,:,3]+=center

    # Lift the torso at the hip without disturbing either foot or the
    # tail. Keep the eyes level and the fists just outside the carapace.
    turn(1,10,1,0,-10)
    turn(13,24,1,0,-10)
    turn(13,16,13,0,10)
    p[:,13:16,1,3]+=24
    p[:,13:16,2,3]-=24
    for sign,shoulder,hinge in ((-1,2,16),(1,6,20)):
        turn(shoulder,shoulder+4,shoulder,0,8)
        turn(shoulder,shoulder+4,shoulder,1,sign*20)
        turn(hinge,hinge+4,hinge,0,-14)
        turn(hinge,hinge+4,1,2,sign*10)
    return p


def fire_starter_idle(model):
    """Attach the original Stadium 2 fire meshes to their idle sockets."""
    # Source clip, beginning of the lit interval, standby scale, flame
    # root and exclusive end joint. Quilava has two separate sockets.
    clip,start,scale,groups={
        155:(5,32,.61,((2,21),)),
        156:(6,55,.84,((2,11),(34,40))),
        157:(7,13,.85,((20,28),)),
    }[model.species]
    poses=model.poses()
    half=len(poses)//2
    frames=model.poses(clip)[start:start+half+5]
    assert len(frames)==half+5 and 2*half==len(poses)
    for root,end in groups:
        # Remove the attack's body motion. Retain the relative shape,
        # pulse and taper of the fire without moving the idle skeleton.
        joint=model.joints[root].parent
        source=frames[:,root:end].copy()
        source[:,:,:,3]-=frames[:,root,None,:,3]
        local=np.einsum('fij,fbjk->fbik',np.linalg.inv(frames[:,joint,:,:3]),source)*scale
        if model.species==155:
            # Keep the bases of Cyndaquil's spikes spread over the back.
            local[:,:,:,3]*=.85/scale
        # Overlap five samples so two flickers fit one breathing cycle.
        alpha=np.arange(1,6)[:,None,None,None]/6
        local[:5]+=(local[half:]-local[:5])*(1-alpha)
        loop=np.tile(local[:half],(2,1,1,1))
        transform=poses[:,joint,:,:3]
        if model.species==156 and root==2:
            # The charging stance tilts the tail toward the floor.
            angle=math.radians(18)
            c,s=math.cos(angle),math.sin(angle)
            transform=np.array([[1,0,0],[0,c,-s],[0,s,c]])@transform
        target=np.einsum('fij,fbjk->fbik',transform,loop)
        target[:,:,:,3]+=poses[:,root,None,:,3]
        poses[:,root:end]=target
    return poses


def idle(model):
    standby=model.species in (9,155,156,157) and not getattr(model,'pbr',False)
    if standby:
        poses=blastoise_idle(model) if model.species==9 else fire_starter_idle(model)
    else:
        poses=model.poses()
    if hasattr(model, 'flight_span'):
        # Flight positions refer to the body, independent of wing height.
        peak = model.flight_span/3
        poses[:,:,:,3] /= peak
        return fixed(poses),peak
    points = np.array(sorted({v[:4] for tris in model.tris.values() for tri in tris for v in tri}))
    joints=points[:,0].astype(int)
    heights = np.einsum('fvj,vj->fv', poses[:,joints,1,:3], points[:,1:])
    heights += poses[:,joints,1,3]
    # Several flying and swimming idles orbit a pivot inside the torso.
    # Keep their lowest limb above the ground for the complete cycle.
    # Butterfree's tutorial camera already supplies its hovering offset.
    floor = max(0., heights.min()-.16*np.ptp(heights))
    if (model.species!=12 or getattr(model,'pbr',False)) and heights.min()<0:
        floor=heights.min()
        if model.species in (15,21,22,49,63,72,73,82,87,92,93,109,110,
                             116,117,118,119,142,145,151):
            floor-=np.ptp(heights)*.14
    peak = heights.max()-floor
    if model.species not in (*ATTACKS,69) or getattr(model,'pbr',False):
        extent = np.einsum('fvij,vj->fvi',poses[:,joints,:,:3],points[:,1:])
        extent += poses[:,:,:,3][:,joints]
        width = np.ptp(extent[:,:,0],axis=1).max()
        depth = np.ptp(extent[:,:,2],axis=1).max()
        peak=max(peak,width/1.62,depth/1.84)
    model.floor = floor
    model.points = points
    keys = poses[:,model.used].copy()
    keys[:,:,1,3] -= floor
    keys[:,:,:,3] /= peak
    if standby:
        model.ready_pose=keys[0].copy()
    return fixed(keys), peak


def align(data, size=16):
    data.extend(bytes((-len(data))%size))
    return len(data)


def mesh(model, peak, slots):
    # Rebatch the original triangles for Tiny3D, retaining split normals
    # and assigning the correct matrix even at parent-child stitch edges.
    lookup = {old:k for k,old in enumerate(model.used)}
    result = bytearray()
    total = 0
    for material, tris in sorted(model.tris.items()):
        ids, faces = {}, []
        slot = 65535 if material == -1 else slots.index(material)
        def emit():
            nonlocal total
            if not faces:
                return
            data = encode(faces,ids,slot)
            total += (unpack_from('>H',data)[0]+1)&~1
            result.extend(data)
            align(result,8)
            ids.clear()
            faces.clear()
        def vertex(v):
            joint,x,y,z,s,t,a,b,c = v
            normal = ((int(a)&255)<<24)|((int(b)&255)<<16)|((int(c)&255)<<8)
            pos = tuple(round(p*ONE/peak) for p in (x,y,z))
            if material >= 0 and hasattr(model,'sizes'):
                w,h = model.sizes[material]
                img = model.textures[material]
                s,t = round(s*w/img.width),round(t*h/img.height)
            return *pos,lookup[joint],normal,s,t
        for tri in tris:
            converted = tuple(vertex(v) for v in tri)
            if len(ids)+len(set(converted)-ids.keys()) > 54 or len(faces) == 96:
                emit()
            faces.append(tuple(ids.setdefault(v,len(ids)) for v in converted))
        emit()
    result.extend(bytes(8))
    parts = mesh_batches(result)
    assert sum(map(len,parts.values())) == sum(map(len,model.tris.values()))
    assert total <= 2044
    return total, result


def pack_texture(image):
    # Preserve the original five-bit colors after the RGB expansion.
    r,g,b,a = np.asarray(image.convert('RGBA'),dtype=np.uint16).transpose(2,0,1)
    return (((r>>3)<<11)|((g>>3)<<6)|((b>>3)<<1)|(a>>7)).astype('>u2').tobytes()


def fit_pages(model,slots,budget):
    """Keep the eyes, markings and mouth sharp within one doubles slot."""
    sizes,weights = {},{}
    for k in slots:
        img = model.textures[k]
        w = min(64,(img.width+3)&~3)
        h = min(64,(img.height+1)&~1)
        if k in model.mirror:
            w = 1<<(w-1).bit_length()
        if k in getattr(model,'mirror_t',()):
            h = 1<<(h-1).bit_length()
        solid = img.getcolors(1) and k not in model.channels and k not in model.closed
        if solid:
            w=h=4
        while w*h>2048:
            if w>=h:
                w=(w//2+3)&~3
            else:
                h=(h//2+1)&~1
        sizes[k]=w,h
        weights[k]=(1+(k in model.closed))*2
    def used():
        return sum(w*h*weights[k] for k,(w,h) in sizes.items())
    while used()>budget:
        # Spend resolution on expressions and large areas. Many of the
        # auxiliary limb textures contain only a narrow gradient.
        def savings(k):
            w,h=sizes[k]
            if max(w,h)<=4:
                return 0
            detail=(5 if k in model.channels else 1)+min(1.,len(model.tris[k])/120)
            return w*h*weights[k]/detail
        k=max(slots,key=savings)
        assert savings(k)>0,model.species
        w,h=sizes[k]
        if w>=h:
            w=(w//2+3)&~3
        else:
            h=(h//2+1)&~1
        sizes[k]=w,h
    model.sizes=sizes


def page_colors(model,k,img):
    def convert(page):
        if page.size!=model.sizes[k]:
            page=page.resize(model.sizes[k],Image.Resampling.LANCZOS)
        return pack_texture(page)
    return [convert(fn(k,img.copy()) if fn else img) for fn in model.colors]


def textures(model, slots, start):
    info = bytearray()
    pages = [bytearray() for _ in model.colors]
    for k in slots:
        img = model.textures[k]
        w,h = model.sizes[k]
        def store(image):
            offset = start+len(pages[0])
            assert offset%16 == 0
            for bank,raw in zip(pages,page_colors(model,k,image)):
                bank.extend(raw)
            return offset
        base = store(img)
        blink = store(model.closed[k]) if k in model.closed else 0
        channel = model.channels[k][0]+1 if k in model.channels else 0
        mirror=(k in model.mirror)+2*(k in getattr(model,'mirror_t',()))
        if k in getattr(model,'cull',()):mirror|=4 # GX back faces (lining vs outer cloth)
        info.extend(pack('>HHIIHBB',w,h,base,blink,0,channel,mirror))
    assert len(set(map(len,pages)))==1
    return info,pages


def body_motion(model, row, action, peak):
    """Fit the original skeletal poses to one outdoor camera shot.

    Some Stadium attacks travel five body lengths then cut to another
    camera. Keep every joint transform, limit only the whole character's
    travel and add time for a return to the standing position.
    """
    length = COUNTS[action]
    if action==4:
        action=0
    clip = row[0]
    poses = model.poses(clip)
    p = model.points
    joints=p[:,0].astype(int)
    xyz = np.einsum('fvij,vj->fvi',poses[:,joints,:,:3],p[:,1:])
    xyz += poses[:,:,:,3][:,joints]
    xyz[:,:,1] -= model.floor
    xyz /= peak
    keys = poses[:,model.used].copy()
    keys[:,:,1,3] -= model.floor
    keys[:,:,:,3] /= peak
    # Compress translation separately from rotation and scale, keeping the
    # original anticipation, side steps and the vertical arc of a jump.
    shift = np.zeros((len(keys),3))
    path = xyz.mean(axis=1)
    path -= path[0].copy()
    for axis in (0,2):
        for sign in (-1,1):
            limit = (.31 if axis == 0 else
                     ((.28,.34,.48,.29) if sign<0 else (.46,.77,.18,.28))[action])
            span = np.maximum(0,sign*path[:,axis])
            shift[:,axis] += sign*span*(min(1.,limit/max(.001,span.max()))-1)
    low = xyz[:,:,1].min(axis=1)
    high = xyz[:,:,1].max(axis=1)
    floor = -.42 if model.species == 12 else -.007
    ceiling = (1.25,1.40,1.28,1.20)[action]
    shift[:,1] = np.maximum(floor-low, np.minimum(0,ceiling-high))
    xyz += shift[:,None,:]
    keys[:,:,:,3] += shift[:,None,:]

    # Trim repeated rolls at matching poses. Without these cuts a spinning
    # shell can alias into a backwards rotation at the shorter duration.
    trim = None if getattr(model,'pbr',False) else {(1,7):(2,34), (7,5):(20,61), (29,5):(2,34), (133,4):(14,37),
            (147,5):(10,72)}.get((model.species,clip))
    ids = np.arange(len(keys))
    if trim:
        ids = np.r_[ids[:trim[0]+1],ids[trim[1]:]]
    tail = 0
    uncurl = None if getattr(model,'pbr',False) else {(7,5):18,(133,4):11}.get((model.species,clip))
    if uncurl:
        # Squirtle and Eevee end the shot tightly curled. Reverse the
        # source tuck so the shell/ears unfold before the idle begins.
        back = np.arange(uncurl,-1,-1)
        ids = np.r_[ids,back]
        target = np.linspace(xyz[-1].mean(axis=0),xyz[0].mean(axis=0),len(back))
        offset = target-xyz[back].mean(axis=1)
        offset[:,1] = np.maximum(offset[:,1],floor-xyz[back,:,1].min(axis=1))
    elif action!=3:
        tail = 5 if np.linalg.norm(path[-1])>.40 else 1
    xyz,keys = xyz[ids],keys[ids]
    if uncurl:
        xyz[-len(back):] += offset[:,None,:]
        keys[-len(back):,:,:,3] += offset[:,None,:]

    # Sample more often during the fastest parts of each action. Adjacent
    # source poses share their stitch edges even on a fractional sample.
    speed = np.linalg.norm(np.diff(xyz,axis=0),axis=2).mean(axis=1)
    clock = np.r_[0.,np.cumsum(.22+.78*speed/max(.0001,speed.mean()))]
    samples = np.interp(np.linspace(0,clock[-1],length-tail),clock,np.arange(len(clock)))
    sources = ids[np.rint(samples).astype(int)]
    j = np.floor(samples).astype(int)
    part = (samples-j)[:,None,None,None]
    frame = keys[j]*(1-part)+keys[np.minimum(j+1,len(keys)-1)]*part
    if tail:
        ease = np.linspace(1/(tail+1),1,tail)[:,None,None,None]
        ease = ease*ease*(3-2*ease)
        settle = frame[-1]+ease*(keys[0]-frame[-1])
        frame = np.concatenate((frame,settle))
        sources = np.r_[sources,np.zeros(tail,dtype=int)]
    if action!=3 and hasattr(model,'ready_pose'):
        # Return to the new standby over three ticks. Leave all strike,
        # muzzle, and knockout poses in their original source clips.
        blend=np.array([.16,.50,.84])[:,None,None,None]
        frame[-3:]+=blend*(model.ready_pose-frame[-3:])
    assert len(frame)==length
    return fixed(frame),sources


def stride_motion(model,peak):
    """A complete source gait in place, then settle into the first idle key.

    Only a short, continuous series of source footsteps is used. Recoveries
    move in world space under the battle controller, so remove the original
    camera travel while keeping the vertical arc and leg timing.
    """
    if hasattr(model,'stride_clip'):
        clip,first,end=model.stride_clip
    else:
        clip,first,end=STRIDES[model.species]
    p=model.points
    joints=p[:,0].astype(int)
    idle=model.poses(0)[0]
    gait=model.poses(clip)[first:end+1]
    assert len(gait)==end-first+1
    poses=np.concatenate([gait,idle[None]])
    xyz=np.einsum('fvij,vj->fvi',poses[:,joints,:,:3],p[:,1:])
    xyz+=poses[:,:,:,3][:,joints]
    keys=poses[:,model.used].copy()
    centers=xyz.mean(axis=1)
    shift=centers[-1]-centers
    # Ground the lowest foot in the loop. A small positive lift is useful
    # during a gallop, even if neither pair of feet touches the floor.
    toes=xyz[:,:,1].min(axis=1)
    shift[:,1]=np.clip(toes-toes[:-1].min(),0,.135*peak)-toes
    shift[-1,1]=-model.floor
    keys[:,:,:,3]=(keys[:,:,:,3]+shift[:,None,:])/peak
    count=COUNTS[5]
    cycles=2 if end-first<=6 else 1
    time=np.linspace(0,cycles,count)[:-1]%1*(end-first)
    j=time.astype(int)
    t=(time-j)[:,None,None,None]
    frames=keys[j]*(1-t)+keys[j+1]*t
    if hasattr(model,'ready_pose'):
        # Ease Cyndaquil's fire down during the first two steps of its
        # native unlit dash and back up again as it plants its feet.
        keys[-1]=model.ready_pose
        frames[0]=frames[0]*.42+keys[-1]*.58
        frames[1]=frames[1]*.82+keys[-1]*.18
    frames[-2]=frames[-2]*.82+keys[-1]*.18
    frames[-1]=frames[-1]*.42+keys[-1]*.58
    return fixed(np.concatenate([frames,keys[-1:]])),[bytes(8)]*count


def actions(model, peak):
    """Stream one pose plus up to three page selectors per displayed frame.

    Extra expressions live on the cartridge. They overwrite just the active
    face page in RAM. A selector of 0 restores the base page, 1 picks the
    resident blink page. Other values indicate 16-byte offsets in the atlas.
    """
    clips=[]
    if not model.actions:
        return clips,bytearray()
    atlas = bytearray(32)
    cache = {}

    def selector(k, page, palette):
        if page == k:
            return 0
        if model.closed_pages.get(k) == page:
            return 1
        if (k,page) not in cache:
            image = texture(model.data,model.layout,page,palette)
            assert image.size==model.textures[k].size
            colors = page_colors(model,k,image)
            offset = align(atlas)//16
            assert 2<=offset<0x8000
            atlas.extend(colors[0])
            if any(raw!=colors[0] for raw in colors[1:]):
                for raw in colors[1:]:
                    atlas.extend(raw)
                offset |= 0x8000
            cache[k,page] = offset
        return cache[k,page]

    for action,row in enumerate(model.actions):
        keys,sources = body_motion(model,row,action,peak)
        selectors=[]
        tracks = model.expressions(row[1]) if row[1]!=255 else []
        for pose,source in zip(keys,sources):
            pages = [0]*4
            for k,(ch,pal) in model.channels.items():
                if ch<len(tracks):
                    track = tracks[ch]
                    pages[ch] = selector(k,track[min(source,len(track)-1)],pal)
            selectors.append(pack('>4H',*pages))
        clips.append((keys,selectors))
    if getattr(model,'stride',False):
        if len(clips)==4:
            clips.append(clips[0])
        clips.append(stride_motion(model,peak))
    return clips,atlas


def keyframes(model,peak,keys,faces):
    # Bound deviation at every skinned point instead of using the same
    # sample rate for both a sleeping and a rapidly turning creature.
    n=len(keys)
    if n<=2 or hasattr(model,'flight_span'):
        return list(range(n))
    points=model.points
    index={j:i for i,j in enumerate(model.used)}
    bone=[index[j] for j in points[:,0]]
    xyz=np.einsum('fvij,vj->fvi',keys[:,bone,:,:3],points[:,1:]/peak)
    xyz+=keys[:,:,:,3][:,bone]
    # Coordinates here are Q12. At 90px tall allow at most ~1px,
    # ~0.4px average error across the body. Keep face changes exact.
    xyz=xyz.astype(np.float32)/4096
    keep=[0]+[i for i in range(1,n-1) if faces[i]!=faces[i-1]]+[n-1]
    stack=list(zip(keep,keep[1:]))
    while stack:
        a,b=stack.pop()
        if b==a+1:
            continue
        alpha=np.rint(np.arange(1,b-a,dtype=np.float32)*(128/(b-a)))[:,None,None]/128
        delta=xyz[a+1:b]-(xyz[a]+(xyz[b]-xyz[a])*alpha)
        sq=np.einsum('tvd,tvd->tv',delta,delta)
        errors=np.maximum(sq.max(axis=1)/.011**2,sq.mean(axis=1)/.0045**2)
        j=errors.argmax()
        if errors[j]>1:
            mid=a+int(j)+1
            keep.append(mid)
            stack.extend(((a,mid),(mid,b)))
    return sorted(keep)


BASIS=np.array([65,88,117,155,205,282,390,521])


def compress(model,peak,poses):
    # Three 32-bit words per joint: 7-bit signed basis components, 10-bit
    # translations, and one bit per word of a shared 3-bit scale selector.
    v=np.asarray(poses,dtype=np.int32)
    rotation=v[:,:,:,:3]
    index=np.searchsorted(BASIS*63+32,np.abs(rotation).max(axis=(2,3)))
    factor=BASIS[index,None,None]
    basis=np.rint(rotation/factor).clip(-64,63).astype(np.int32)
    translation=v[:,:,:,3].astype(float)
    # Translate about each part's own centroid when quantizing, minimizing
    # the spatial error on the actual skin instead of the unused origin.
    if hasattr(model,'points'):
        points=model.points
        anchors=np.array([points[points[:,0]==bone,1:].mean(axis=0) if (points[:,0]==bone).any()
                          else np.zeros(3) for bone in model.used])/peak
        translation+=np.einsum('fbjk,bk->fbj',rotation-basis*factor,anchors)
    minima=np.floor(translation.min(axis=(0,1))/16).clip(-2048,2047).astype(int)
    translation-=minima*16
    power=np.ceil(np.log2(np.maximum(1.,translation.max(axis=(0,1))/1023))).astype(int)
    t=np.rint(translation/(1<<power)).astype(int)
    assert t.min()>=0 and t.max()<=1023 and power.max()<=7
    bounds=((minima&4095)<<4)|power
    words=(((basis[:,:,:,0]&127)<<25)|((basis[:,:,:,1]&127)<<18)|
           ((basis[:,:,:,2]&127)<<11)|(t<<1)|((index[:,:,None]>>np.arange(3))&1))
    return words.astype('>u4'),bounds



def animation(model,peak,idle_keys):
    clips,atlas=actions(model,peak)
    clips.insert(0,(idle_keys,[bytes(8)]*len(idle_keys)))
    timeline=bytearray(16)
    payload=bytearray()
    stored=0
    poses=[]
    schedules={}
    for keys,faces in clips:
        # An actor without a third distinct attack can still have a gait.
        # Reuse the attack schedule in the fifth slot without new keys.
        if id(keys) in schedules:
            timeline.extend(schedules[id(keys)])
            continue
        keep=keyframes(model,peak,keys,faces)
        phases=np.rint(np.interp(np.arange(len(keys)),keep,
                       (stored+np.arange(len(keep)))*128))
        schedules[id(keys)]=phases.astype('>u2').tobytes()
        timeline.extend(schedules[id(keys)])
        stored+=len(keep)
        for i in keep:
            poses.append((keys[i],faces[i]))
    packed,bounds=compress(model,peak,[k for k,f in poses])
    for k,(_,face) in zip(packed,poses):
        payload.extend(k.tobytes())
        payload.extend(face)
        align(payload)
    assert stored<512
    align(timeline)
    return timeline,payload,atlas,stored,bounds


def compact_page(raw):
    # Lossless 4/8-bit indices into the exact original RGBA5551 colors.
    # The small palette is padded before the indices, not after, so the
    # loader can find it without another PI transfer or separate header.
    colors,ids=np.unique(np.frombuffer(raw,'>u2'),return_inverse=True)
    if len(colors)>256:
        return raw,0
    codes=ids.astype('u1')
    four=len(colors)<=16
    if four:
        codes=(codes[::2]<<4)|codes[1::2]
    size=(2*len(colors)+len(codes)+15)&~15
    if size>=len(raw) or size>2176:
        return raw,0
    packed=colors.astype('>u2').tobytes()+bytes(size-2*len(colors)-len(codes))+codes.tobytes()
    return packed,len(packed)|(0x8000 if four else 0)


def unique_pages(table,pages,base):
    # Per-color cartridge directory. The loaded image is ordinary RGBA16,
    # so skinning and all subsequent expression changes stay unchanged.
    stride=(len(table)//2+15)&~15
    index=bytearray(stride*len(pages))
    offsets={}
    source=bytearray()
    def add(start,size,compact):
        if not start:
            return 0,0
        raw=bytes(page[start-base:start-base+size])
        assert len(raw)==size
        key=raw,compact
        if key not in offsets:
            data,mode=compact_page(raw) if compact else (raw,0)
            offsets[key]=((base+len(index)+len(source))//16,mode)
            source.extend(data)
        return offsets[key]
    for i,page in enumerate(pages):
        for j in range(len(table)//16):
            w,h,normal,closed,_,channel,_=unpack_from('>HHIIHBB',table,16*j)
            pack_into('>4H',index,stride*i+8*j,*add(normal,w*h*2,not channel),*add(closed,w*h*2,True))
    return index+source


def encode_model(model, recolor):
    species=model.species
    model.colors=[None]
    if model.pbr:
        if recolor:
            model.colors.append(lambda k,img:recolor(species,species,True,k,img))
            for form in getattr(model,'variants',()):
                for alt in (False,True):
                    model.colors.append(lambda k,img,f=form,a=alt:recolor(species,f,a,k,img))
    elif recolor and species in SPECIES:
        if species==43:
            from creatures.stadium_valencia import split_fronds
            split_fronds(model)
        def painter(i,alternate):
            return lambda k,img: recolor(species,i,alternate,k,img)
        model.colors.append(painter(species,True))
        for form in FORMS.get(species,()):
            model.colors.extend((painter(form,False),painter(form,True)))
    keys,peak=idle(model)
    slots=sorted(model.textures)
    _,estimate=mesh(model,peak,slots)
    action_count=sum(COUNTS[:len(model.actions)])
    if getattr(model,'stride',False):
        action_count=sum(COUNTS)
    assert action_count in (0,123,150,163)
    geometry_at=16*(len(slots)+2)+((2*(len(keys)+action_count)+15)&~15)
    budget=SLOT_BYTES-geometry_at-((len(estimate)+15)&~15)-(8192 if model.fire else 0)
    fit_pages(model,slots,budget)
    vertices,geometry=mesh(model,peak,slots)
    common=bytearray(geometry_at)+geometry
    fire_at=0
    fire_joint=255
    if model.fire:
        fire_joint=model.used.index(model.fire[0])
        fire_at=align(common)
        for start in model.fire[1]:
            pixels=np.frombuffer(model.data,'u1',2048,start)
            common.extend(((pixels[::2]&240)|(pixels[1::2]>>4)).tobytes())
    texture_at=align(common)
    table,pages=textures(model,slots,texture_at)
    common[16:16+len(table)]=table
    pack_into('>HH4BII',common,0,len(keys),vertices,len(model.used),len(slots),
              fire_joint,action_count,geometry_at,fire_at)
    copies=len(pages)
    normal=pages[0]
    assert len(common)+len(normal)<=SLOT_BYTES
    textures_rom=unique_pages(table,pages,texture_at)
    timeline,pose,expressions,stored,bounds=animation(model,peak,keys)
    at=len(common)+len(textures_rom)
    pack_into('>IIH3H',timeline,0,at,at+len(pose),stored,*bounds)
    assert len(timeline)+16+len(table)==geometry_at
    common[16+len(table):geometry_at]=timeline
    payload=common+textures_rom+pose+expressions
    assert len(payload)%16==0 and len(model.used)<=90
    name=model.name if hasattr(model,'name') else SPECIES[model.species]
    print(f'{name:11} {sum(map(len,model.tris.values())):4d} tris, '
          f'{vertices:4d} vertices, {len(keys)} frames, {len(model.used)} bones, '
          f'{texture_at+len(normal):,} bytes resident, {copies} color sets, '
          f'{stored}/{len(keys)+action_count} poses, {len(payload):,} bytes before cartridge packing')
    return payload,copies,texture_at,len(normal)


def cartridge_bank(packed, *, shadowed=()):
    """Finalize a Stadium, Mega or Battle Revolution model collection."""
    from formats.monster_codec import pack_bank
    from formats.monster_compact import compact_bank
    from monster_motion import pack_bank as encode_motion
    from texture_pages import rebuild as encode_pages
    compact=compact_bank(pack_bank(packed,compact_page),shadowed=shadowed)
    # Keep the same per-page read budget as the standalone indexed banks.
    standalone=encode_pages(compact,Counter())
    return encode_motion(encode_pages(standalone,Counter(),compact=True))


def bank(models,recolor=None,pbr=False,*,shadowed=()):
    # Keep a direct, two-byte lookup per IslandWalker ID on the cartridge.
    # The renderer loads only one aligned row at a time, even for doubles.
    from formats.monster_compact import MAX_RIGS, read_alias, write_alias
    assert len(models)<=MAX_RIGS
    lookup=16*(1+len(models))
    packed=bytearray(lookup+2*560)
    pack_into('>4sHHII',packed,0,b'IWM1',len(models),560,lookup,3)
    for j,model in enumerate(models):
        model.pbr=pbr
        payload,copies,common,pages=encode_model(model,recolor)
        species=model.species
        iw=species if pbr else island_species(species)
        def register(i,color):
            assert 0<i<560 and color<copies and not read_alias(packed,lookup+2*i)[0]
            write_alias(packed,lookup+2*i,j+1,color)
        register(iw,0)
        if not pbr and species in PARTNERS:
            register(PARTNERS[species],0)
        if recolor:
            forms=getattr(model,'variants',()) if pbr else FORMS.get(species,())
            for index,i in enumerate(forms):
                register(i,2+2*index)
        pack_into('>HHIII',packed,16+16*j,iw,copies,len(packed),common,pages)
        packed.extend(payload)
    return cartridge_bank(packed,shadowed=shadowed)


if __name__ == '__main__':
    from creatures.wingull import ARCHIVE, Wingull
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('cartridge',type=Path,help='Supplied Stadium ZIP or the preserved Full-Poly directory')
    parser.add_argument('--stadium2',type=Path,help='Supplied Stadium 2 (USA) ZIP, by default beside Stadium 1')
    parser.add_argument('--wingull',type=Path,help='Supplied Wingull ZIP, by default beside the cartridge')
    parser.add_argument('--atlas',type=Path)
    parser.add_argument('--standalone',action='store_true',help='Retain fallback palettes for use without the Mega bank')
    parser.add_argument('--mega-bank',type=Path,default=ROOT/'filesystem/mega.bin')
    parser.add_argument('--output',type=Path,default=ROOT/'filesystem/monsters.bin')
    parser.add_argument('--check',action='store_true')
    args = parser.parse_args()
    preserved=args.cartridge.is_dir()
    wingull=args.wingull or (args.cartridge/'Wingull/278-original.zip' if preserved else
                            args.cartridge.with_name(ARCHIVE))
    if not wingull.is_file():
        parser.error(f'Specify the supplied Battle Revolution archive using --wingull "{ARCHIVE}"')
    if preserved:
        if args.stadium2:
            parser.error('Full-Poly already supplies the Stadium 2 fragments')
        rom=gs=ModelFiles(args.cartridge)
    else:
        johto = args.stadium2 or args.cartridge.with_name(GS_ARCHIVE)
        if not johto.is_file():
            parser.error(f'Specify the supplied Stadium 2 archive using --stadium2 "{GS_ARCHIVE}"')
        rom = read_rom(args.cartridge)
        gs = read_stadium2(johto)
    roster = [Model(rom if species<152 else gs,species) for species in SPECIES]
    if args.atlas:
        atlas(args.atlas,roster)
    roster.append(Wingull(wingull))
    shiny = None
    if (ROOT/'tools/creatures/stadium_shiny.py').exists():
        from creatures.stadium_shiny import variant as shiny
    # The shipped loader resolves standalone Megas before this bank.
    # Only elide aliases actually present in the matching Mega collection.
    from formats.monster_compact import bank_species
    shadowed=() if args.standalone else bank_species(args.mega_bank.read_bytes())
    packed = bank(roster,shiny,shadowed=shadowed)
    if args.check:
        assert args.output.read_bytes() == packed
    else:
        args.output.write_bytes(packed)
    print(f'{len(SPECIES)} Stadium models and Wingull, {len(packed):,} bytes on cartridge')
