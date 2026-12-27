"""Read the supplied Battle Revolution move scripts and prepare optional N64 cues.

Authoring only. Reads local resource archives, never executes imported scripts.
See docs/pbr-effects.md for the timing rules and intentionally unsupported paths.
"""
from __future__ import annotations

import argparse
import json
import math
import re
from collections import Counter
from pathlib import Path
from struct import pack, unpack_from
from zipfile import ZipFile

from pbr_archives import lzss
from pbr_source import Disc, u32
from library import library

ROOT = Path(__file__).resolve().parents[1]
SOURCE = library('build/pbr/models.rvz')
OUT = ROOT / 'build/pbrfx/report'
COUNT = 467
SLOTS = 570
EXTRA = {266: 'FOLLOW_ME', 270: 'HELPING_HAND', 382: 'ME_FIRST'}


def island_move(number):
    """Match the first four generations in IslandWalker's *move* enum."""
    if number == 270:
        return 569
    if not 1 <= number <= COUNT or number in EXTRA:
        return 0
    return number - sum(n < number for n in EXTRA)


def names(decomp):
    source = (ROOT / 'src/battle_data_ids.inc').read_text().split('BD_NO_MOVE = 0,')[1].split('};')[0]
    iw = {int(i): k for k, i in re.findall(r'BD_(\w+) = (\d+)', source)}
    table = {i: EXTRA[i] if i in EXTRA else iw[island_move(i)] for i in range(1, COUNT+1)}
    mapping = [island_move(i) for i in table if island_move(i)]
    assert sorted(mapping) == [*range(1, 465), 569] and iw[569] == 'HELPING_HAND'
    # The supplied WIP's moves.hpp defines a subset of names. Validate
    # every positive move constant, excluding unrelated battle opcodes.
    with ZipFile(decomp) as z:
        path, = (k for k in z.namelist() if k.endswith('/include/ds/constants/moves.hpp'))
        header = z.read(path).decode('utf8')
    matched = 0
    for key, value in re.findall(r'#define MOVE_(\w+) (\d+)', header):
        num = int(value)
        if num and not key.startswith('SUBSCRIPT_PTR_'):
            if table[num].replace('_','') != key.replace('_',''):
                raise ValueError(f"Move #{num} {key} no longer agrees with the IslandWalker enum")
            matched += 1
    return table, matched


class Source:
    def __init__(self, source):
        self.path = Path(source)
        self.disc = None if self.path.is_dir() else Disc(source)

    def read(self, name):
        if self.disc is not None:
            return self.disc.asset(name)
        return (self.path/name).read_bytes()


def members(data):
    """FSYS entry IDs are the 32-bit values referenced by the move script."""
    if data[:4] != b'FSYS' or u32(data, 32) != len(data):
        raise ValueError('Invalid FSYS asset')
    table = u32(data, u32(data, 24))
    for i in range(u32(data, 12)):
        pos = u32(data, table+4*i)
        code, start, size, flags, _, stored = unpack_from('>6I', data, pos)
        raw = data[start:start+(stored if flags >> 31 else size)]
        body = lzss(raw) if flags >> 31 else raw
        if len(body) != size:
            raise ValueError(f'Truncated FSYS entry {code:08x}')
        yield code, (code >> 8) & 255, body


def cstring(data, at):
    return data[at:data.index(0, at)].decode('cp932')


class Script:
    """Only static control references and literal arguments, no VM emulation."""
    def __init__(self, body):
        if body[:4] != b'TCOD' or u32(body, 4) != len(body):
            raise ValueError('Expected a move TCOD')
        chunks = {}
        at = 16
        while at < len(body):
            tag, length = unpack_from('>4sI', body, at)
            if not 16 <= length <= len(body)-at or length % 16 or tag in chunks:
                raise ValueError(f'Invalid TCOD chunk {tag}')
            chunks[tag] = body[at:at+length]
            at += length
        table, header, code = (chunks[k] for k in (b'FTBL', b'HEAD', b'CODE'))
        n = u32(table, 16)
        end = u32(code, 20)
        if n != u32(header, 16) or n != u32(code, 16) or end*4+32 > len(code):
            raise ValueError('Inconsistent TCOD function counts')
        self.names = {}
        for i in range(n):
            start, name = unpack_from('>II', table, 32+8*i)
            label = cstring(table, name)
            if start != u32(header, 32+4*i) or start >= end or self.names.get(start, label) != label:
                raise ValueError('Inconsistent TCOD function start')
            self.names[start] = label
        # Some scripts list an early declaration of getmodelhight and
        # later repeat it at the same offset. The table isn't sorted.
        self.names = dict(sorted(self.names.items()))
        self.code = code[32:32+4*end]
        self.ends = dict(zip(self.names, [*list(self.names)[1:], end]))
        self.strings = chunks[b'STRG']
        self.funcs = set(self.names.values())
        assert 'battlemain' in self.funcs

    def words(self, start):
        """Yield the word PC, opcode, operand type and value inside one function."""
        pc = start
        while pc < self.ends[start]:
            op, a, v = unpack_from('>BBH', self.code, pc*4)
            step = 1
            if op == 2 and a not in (3, 4):
                step += 1
                v, = unpack_from('>f' if a == 2 else '>I', self.code, pc*4+4)
                if a == 2:
                    if not math.isfinite(v):
                        raise ValueError('Invalid TCOD timing')
                    v = round(v, 6)
                if a == 8:
                    v = self.names[v]
            elif op == 7:
                v = self.names[v]
            elif op == 19 and a == 1 and v >= 32768:
                v -= 65536
            if op not in range(1, 20):
                raise ValueError(f'Unexpected opcode {op} at {pc:x}')
            yield pc, op, a, v
            pc += step
        if pc != self.ends[start]:
            raise ValueError('Function ends inside a literal')

    def lines(self, start):
        line, words = 0, []
        for pc, op, a, v in self.words(start):
            if op == 16:
                if words:
                    yield line, words
                line, words = v, []
            elif op != 6:
                words.append((op, a, v))
        if words:
            yield line, words


def literal(word):
    return word[2] if word[:2] in ((19,1),(2,1),(2,2),(2,8)) else None


def arguments(prefix):
    """Call parameters are pushed right to left. Stop at computed arguments."""
    args = []
    for word in reversed(prefix):
        v = literal(word)
        if v is None:
            break
        args.append(v)
    return args


def select_family(f):
    if 'phaseatk' in f:
        return 'phased'
    if 'actwazastart' in f:
        return 'contact'
    if 'strsetting' in f:
        return 'cast'
    if 'initpressparam' in f:
        return 'press'
    if 'setskyupeffect' in f:
        return 'aerial'
    if 'phasecamera' in f:
        return 'toss'
    raise ValueError('Unknown move script family')


def camera_key(s):
    return s.removeprefix('camtemplate')


def marker(prefix, times):
    """Only the unambiguous waits in a straight-line particle thread."""
    if not prefix:
        return None
    word = prefix[-1]
    if word[:2] == (2, 2):
        return word[2]
    if word[:2] == (3, 0):
        return times.get(word[2])
    if len(prefix) >= 3 and word[:2] in ((1, 0x23), (1, 0x24)):
        v = marker(prefix[:-2], times)
        delta = literal(prefix[-2])
        if v is not None and isinstance(delta, (int, float)):
            return v + (delta if word[1] == 0x23 else -delta)
    return None


def particle_events(script, start, times):
    """Find array handles followed by 2d.16 play and 2d.17 stop calls.

    Timed offsets refer only to explicit waits in this effect thread.
    A branch crossing a wait makes subsequent offsets uncertain.
    """
    clock = 0.0
    local = {}
    pending = None
    waits = {pc for pc,op,a,v in script.words(start) if (op,a)==(9,0) and v in (17,18)}
    branches = iter(pc for pc,op,_,_ in script.words(start) if op in (10,11,12))
    for line, words in script.lines(start):
        for j, (op, a, v) in enumerate(words):
            if op in (10,11,12):
                pc = next(branches)
                if any(min(pc,v) <= w < max(pc,v) for w in waits):
                    clock = None
            if op == 4 and a == 1:
                if j and words[j-1][:2] == (3,2) and pending is not None:
                    local[v] = pending
                else:
                    local.pop(v, None)
                pending = None
            if op != 9:
                continue
            if a == 0 and v in (17,18):
                t = marker(words[:j], times)
                if clock is not None:
                    clock = None if t is None or v == 18 else round(clock+t, 5)
            elif (a,v) == (7,16) and j >= 2 and words[j-1] in ((17,3,514), (17,3,518)):
                pending = literal(words[j-2])
            elif a == 45 and v in (22,23) and j and words[j-1][:2] == (17,1):
                slot = local.get(words[j-1][2])
                if slot is not None:
                    yield [line, 'play' if v == 22 else 'stop', slot, clock]
            else:
                pending = None

def timeline(script, codes):
    family = select_family(script.funcs)
    keys = {'setting', 'battlemain', 'strsetting', 'setpokeparam'}
    direct = {}
    slots = {}
    cameras = {3: [], 4: []}
    commands = []
    role_calls = []
    overrides = []
    extended = {}
    dynamic = False
    callback = []
    phase_damage = False
    for pc, name in script.names.items():
        if name not in keys:
            continue
        if name == 'setting':
            # Only unambiguous equality tests on the attacker's model
            # number. Complex expressions remain in motion_calls.
            model = branch = None
            prev = []
            for at,op,a,v in script.words(pc):
                if (op,a)==(4,1) and prev[-2:]==[(7,0,'getatkmodelno'),(3,2,0)]:
                    model = (3,1,v)
                if op == 11:
                    branch = None
                    if len(prev)>=3 and prev[-3]==model and prev[-1][:2]==(1,48):
                        species = literal(prev[-2])
                        if isinstance(species,int) and 1 <= species <= 493:
                            branch = (species, v)
                if op==7 and v=='setatkmotionparam' and branch and at<branch[1]:
                    role = literal(prev[-1])
                    if isinstance(role,int):
                        overrides.append([branch[0],role])
                if op != 16:
                    prev.append((op,a,v))
        for line, words in script.lines(pc):
            for j, (op,a,v) in enumerate(words):
                if (op,a) == (4,0) and j:
                    if name == 'setting' and v in (15,16,20,21):
                        dynamic = True
                    x = literal(words[j-1])
                    if x is not None:
                        if name == 'battlemain' or v not in direct:
                            direct[v] = x
                        if v in cameras and isinstance(x,str):
                            cameras[v].append(camera_key(x))
                if op == 2 and a == 8 and name == 'battlemain':
                    callback.append(v)
                if op != 7:
                    continue
                args = arguments(words[:j])
                if v == 'phasedmg' and name == 'battlemain':
                    phase_damage = True
                if v in ('setmotion','setatkmotionparam') and args:
                    role_calls.append([name, line, *args])
                if v in ('loadparticle','loadfsysptcl') and len(args) >= 2 and args[1] in codes:
                    slots[args[0]] = args[1]
                if v == 'loadresourcefromextend' and len(args) >= 2:
                    extended.setdefault(args[0], []).append(args[1])
                if args and (v.startswith('set') or v.startswith('init')):
                    commands.append([name, line, v, *args])

    local = {}
    for pc, name in script.names.items():
        if name.startswith(('threadeft','streffect')) and name in callback:
            events = list(particle_events(script, pc, direct))
            if events:
                local[name] = events
    result = dict(family=family, attack_cameras=cameras[3], damage_cameras=cameras[4],
                  callbacks=callback, slots=sorted(slots.items()), threads=local,
                  motion_calls=role_calls, species_overrides=overrides, config=commands,
                  extended=sorted(extended.items()), flags=32 if dynamic else 0)
    if family == 'phased':
        # Defaults from battlemain. A condition in setting (e.g. Curse)
        # can change the timing, or decide whether a target phase runs.
        result['seconds'] = [direct[k] for k in (15,16,20,21)]
        result['has_damage_phase'] = phase_damage
        result['flags'] |= int(phase_damage)
        if any(len(v)>1 for v in cameras.values()):
            result['flags'] |= 2
        # g13 starts at 1. Per-species overrides in setting choose another
        # semantic role before initaftersetting / thmotionatk run.
        if direct.get(18,0) != 0:
            result['flags'] |= 4
        result['role'] = 255 if result['flags'] & 4 else 1
    else:
        init = next((a[4] for a in commands if a[2] == 'setinitparam' and len(a) >= 5), None)
        if init is not None:
            result['prepare_seconds'] = init
        if family == 'cast':
            result['wait_seconds'] = direct.get(35)
            result['attack_cameras'] = [v for v in callback if v.endswith('camera')]
        if family in ('contact','press','toss'):
            result['attack_cameras'] = ['phasecamera']
        if family == 'aerial':
            result['attack_cameras'] = ['phaseaction']
        roles = {row[2] for row in role_calls}
        result['role'] = next(iter(roles)) if len(roles) == 1 else 255
    if len(role_calls)>1 or family == 'phased' and role_calls:
        result['flags'] |= 8
    return result


def orientation(meta, code):
    """Route the script's particle IDs to coarse source/target layers."""
    roles = []
    for _, _, op, arg, *_ in meta['config']:
        if arg == code:
            if op in ('seteffect', 'setdamageeffect','setadddamageeffect'):
                roles.append('hit')
            elif op in ('setattackeffect', 'setruneffect','setskyupeffect'):
                roles.append('launch')
    for slot, asset in meta['slots']:
        if asset != code:
            continue
        for thread, sequence in meta['threads'].items():
            for _, op, i, _ in sequence:
                if slot == i and op == 'play':
                    roles.append('hit' if 'dmg' in thread else 'launch')
    return roles[0] if len(set(roles)) == 1 else 'other'


def read_move(source, n, name, sink):
    from formats.pbr_effects_textures import particles
    disk = source.read(f'wzx_waza_{n:03}.fsys')
    data = list(members(disk))
    script, = [Script(b) for code, kind, b in data if kind == 18]
    meta = timeline(script, {c for c,k,_ in data if k==10})
    meta.update(move=n, island=island_move(n), name=name, bytes=len(disk),
                functions=len(script.names), resources=[])
    for i, (code, kind, body) in enumerate(data):
        detail = dict(index=i, code=code, type=kind, size=len(body))
        if kind == 10:
            side = orientation(meta, code)
            detail.update(role=side, **particles(body, n, i, side, sink))
        meta['resources'].append(detail)
    return meta


def read_support(source, sink):
    from formats.pbr_effects_textures import particles
    for name in ('wzx_extend.fsys','fight_common.fsys'):
        for i, (code, kind, body) in enumerate(members(source.read(name))):
            if kind == 10:
                detail = particles(body, None, i, 'shared', sink)
                yield dict(file=name, index=i, code=code, **detail)


def connect_shared(moves, shared, sink):
    """Resolve the seven scripts that select particles in wzx_extend by ID.

    Preserve all possible source IDs in the report. The cartridge only
    needs one representative set per move. Use the first ordinary branch
    except for Weather Ball (no weather) and Grass Knot (size class 3).
    """
    records = {r['code']:r for r in shared if r['file']=='wzx_extend.fsys'}
    for m in moves:
        if not m['extended']:
            continue
        m['flags'] |= 16
        for slot, choices in m['extended']:
            assert all(code in records for code in choices)
            i = -1 if m['move']==311 else 2 if m['move']==447 and slot==1 else 0
            code = choices[i]
            m['slots'].append((slot,code))
        for slot, code in m['slots']:
            role = orientation(m,code)
            i = len(m['resources'])
            data = records[code]
            m['resources'].append(dict(data, shared_index=data['index'], index=i, role=role, type=10))
            for page in data['pages']:
                if 'image' in page:
                    sink.link(page['image'],m['move'],i,role,page['slot'],page['links'])


def save(path, body, check):
    if check:
        if path.read_bytes() != body:
            raise ValueError(f'Generated output differs from {path}')
    else:
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(body)


def create(source, decomp, out, check):
    from formats.pbr_effects_textures import Library, pack_bank, verify_bank
    tables, confirmed = names(decomp)
    sink = Library()
    moves = []
    for number, name in tables.items():
        moves.append(read_move(source, number, name, sink))
        if number % 100 == 0:
            print(f'Analyzed {number} move archives.', flush=True)
    shared = list(read_support(source, sink))
    connect_shared(moves,shared,sink)
    bank, info = pack_bank(moves, sink, SLOTS)
    verify_bank(bank, moves)
    counts = Counter(row['family'] for row in moves)
    stats = dict(families=dict(counts), lookup_checks=confirmed,
                 assets=dict(Counter(r['type'] for m in moves for r in m['resources'] if 'file' not in r)),
                 archive_bytes=sum(m['bytes'] for m in moves),
                 record_count=sum(m['island']>0 for m in moves),
                 shared_bundles=len(shared), textures=sink.statistics(), **info)
    report = dict(summary=stats, moves=moves, shared=shared)
    save(out/'effects.json', (json.dumps(report,separators=(',',':'),sort_keys=True)+'\n').encode(), check)
    save(out/'pbrfx.bin', bank, check)
    print(json.dumps(stats, indent=2))
    print('Verified' if check else 'Generated', out)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('source', type=Path, nargs='?', default=SOURCE,
                     help='Local supplied RPBE01 RVZ or directory of individual FSYS assets.')
    cli.add_argument('--decomp', type=Path, default=ROOT / 'pbr-decomp-main.zip')
    cli.add_argument('--out', type=Path, default=OUT)
    cli.add_argument('--stage', type=Path, help='Only stage the 469 effect resource archives for a separate offline conversion.')
    cli.add_argument('--check', action='store_true')
    args = cli.parse_args()
    source = Source(args.source)
    if args.stage:
        paths = [f'wzx_waza_{n:03}.fsys' for n in range(1,COUNT+1)]
        for name in paths+['wzx_extend.fsys','fight_common.fsys']:
            save(args.stage/name, source.read(name), args.check)
        print('Verified' if args.check else 'Staged',len(paths)+2,'resource archives.')
    else:
        create(source, args.decomp, args.out, args.check)


if __name__ == '__main__':
    main()
