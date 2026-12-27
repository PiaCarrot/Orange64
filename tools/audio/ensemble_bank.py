"""Build the ensemble SF2 from the supplied Colosseum and Stadium 2 sources.

Only the used key ranges are decoded. The original project bank still
supplies the earlier arrangements. No recordings of songs go into the bank.
"""
from functools import lru_cache
import math
from pathlib import Path
import shutil
from struct import iter_unpack, unpack_from
import subprocess
from zipfile import ZipFile

import numpy as np

from cart_audio import compact_bank, played, tables
from .soundfont import Sample, Zone, write_bank
from stadium_audio import decode_vadpcm, u32


def records(data, key, fmt):
    return list(iter_unpack('<'+fmt, data[key]))


def regions(data):
    bag = records(data, 'ibag', 'HH')
    gen = records(data, 'igen', 'Hh')
    return [dict(gen[a[0]:b[0]]) for a, b in zip(bag, bag[1:])]


def unpack_bank(path):
    """Read only the small SF2 dialect authored by tools/audio/soundfont.py."""
    data = tables(path.read_bytes())
    inst = records(data, 'inst', '20sH')
    presets = records(data, 'phdr', '20sHHHIII')
    samples = records(data, 'shdr', '20s5IBbHH')
    pcm = np.frombuffer(data['smpl'], dtype='<i2')
    zones = regions(data)
    assert len(inst) == len(presets)
    bank = {}
    for i, (name, patch, number, bag, *_) in enumerate(presets[:-1]):
        assert bag == i and inst[i][0] == name
        parts = []
        for g in zones[inst[i][1]:inst[i+1][1]]:
            label, a, b, ls, le, rate, root, corr, link, kind = samples[g[53]]
            assert kind == 1 and not link and not corr
            loop = (ls-a, le-a) if g.get(54) else ()
            wave = Sample(label.rstrip(b'\0').decode(), pcm[a:b], root, 0, loop, rate)
            parts.append(Zone(wave, g[43] & 255, g[43] >> 8, attack=2**(g[34]/1200),
                              release=2**(g[38]/1200), attenuation=g[48],
                              decay=2**(g[36]/1200) if 36 in g else 0, sustain=g.get(37, 0),
                              loop=bool(loop), fixed=g.get(56, 100) == 0))
        bank[number, patch] = (name.rstrip(b'\0').decode(), parts)
    return bank


class Colosseum:
    """Load individual multisamples. The archive contains one SF2 per preset."""
    FILES = {
        'Drum Kit': 0, 'Latin Kit': 15, 'Piano (no lag)': 4, 'Acoustic Guitar': 33,
        'Vibraphone': 33, 'Fingerstyle Bass': 38, 'Harp': 46, 'Pizzicato Strings': 60,
        'Flute': 72, 'Timpani': 47, 'Strings': 48, 'Electric Guitar': 29, 'Muted Guitar': 31,
        'Electric Guitar Chords': 11,
    }

    def __init__(self, source):
        self.source = source
        if not source.exists():
            raise FileNotFoundError(source)
        if not source.is_dir():
            self.reader = shutil.which('7z') or shutil.which('7zz')
            if not self.reader and Path('C:/Program Files/7-Zip/7z.exe').exists():
                self.reader = 'C:/Program Files/7-Zip/7z.exe'
            if not self.reader:
                raise RuntimeError('Pass the extracted Colosseum SF2 directory or install 7-Zip')

    @lru_cache(maxsize=3)
    def _bank(self, name):
        member = f'{self.FILES[name]} - {name}.sf2'
        if self.source.is_dir():
            path = self.source / member
            if not path.exists():
                path = self.source / 'Colosseum Soundfont v1.0' / member
            raw = path.read_bytes()
        else:
            # Stream a single known member to memory. No extraction into the
            # working directory or dependency on the temporary study cache.
            raw = subprocess.run([self.reader, 'e', '-so', '-y', str(self.source),
                                  'Colosseum Soundfont v1.0/'+member],
                                 stdout=subprocess.PIPE, check=True).stdout
        data = tables(raw)
        return (np.frombuffer(data['smpl'], dtype='<i2'),
                records(data, 'shdr', '20s5IBbHH'), regions(data))

    def sample(self, name, zone, *, trim=True):
        pcm, headers, rows = self._bank(name)
        g = rows[zone]
        _, a, b, _, _, rate, *rest = headers[g[53]]
        assert 0 <= a < b <= len(pcm) and rate == 44100
        x = pcm[a:b].astype(float)/32768
        if trim:
            # Some of the supplied recordings have a variable silent lead.
            start = np.flatnonzero(abs(x) > .014*abs(x).max())[0]
            x = x[max(0, start-48):]
            x[:36] *= np.linspace(0, 1, 36)
        return x, g[58], rate, ()


class Stadium2:
    """Read the USA 1.0 instrument and drum directories, not sequence data."""
    def __init__(self, path):
        if path.suffix.lower() == '.zip':
            with ZipFile(path) as source:
                name, = (p for p in source.infolist() if p.filename.lower().endswith('.z64')
                         and p.file_size == 0x4000000)
                data = source.read(name)
        else:
            data = path.read_bytes()
        if len(data) != 0x4000000 or data[59:64] != b'NP3E\x00':
            raise ValueError('Expected the supplied Stadium 2 (USA) 1.0 .z64 or ZIP')
        self.data = data

    @lru_cache(maxsize=32)
    def sample(self, bank, instrument, part):
        # Negative part selects the drum table. Normal instruments have
        # lower/middle/upper zones with independent tuning and loop points.
        data = self.data
        offset, size, _, _, slot, _, count, drums, _ = unpack_from('>II4BBBH', data, 0x86970+16*bank)
        t = 0x4ad450+offset
        assert size and slot == 13
        if part < 0:
            assert 0 <= instrument < drums
            row = t + u32(data, t+u32(data, t)+4*instrument)
            ptr, tune = unpack_from('>If', data, row+4)
        else:
            assert 0 <= instrument < count and part <= 2
            row = t + u32(data, t+8+4*instrument)
            ptr, tune = unpack_from('>If', data, row+8+8*part)
        assert 0 < ptr < size and tune > 0
        length, pos, lp, book = unpack_from('>4I', data, t+ptr)
        start = 0x50f7e0 + u32(data, 0x86f40+16*slot) + pos
        length &= 0xffffff
        a, b, loop, _ = unpack_from('>4I', data, t+lp)
        order, predictors = unpack_from('>II', data, t+book)
        assert order == 2 and 0 < predictors <= 16
        coeff = [(unpack_from('>8h', data, t+book+8+32*j),
                  unpack_from('>8h', data, t+book+24+32*j)) for j in range(predictors)]
        decoded = decode_vadpcm(data[start:start+length-length%9], coeff)
        if loop:
            state = unpack_from('>16h', data, t+lp+16)
            assert state == tuple(decoded[(a & ~15):(a & ~15)+16]) and a < b <= len(decoded)
        return np.asarray(decoded, dtype=float)/32768, 60-12*math.log2(tune), 32000, (a, b) if loop else ()


def resample(x, rate, hz, loop=()):
    """Anti-alias, then use a cubic interpolator at fractional sample times.

    Keep a whole number of 16-sample VADPCM blocks in each loop. Slightly
    adjust the output rate to preserve the pitch and wrap the filter input.
    """
    if rate == hz:
        return x, rate, loop
    step = rate/hz
    if loop:
        a, b = loop
        n = round((b-a)/step/16)*16
        assert n > 16
        step = (b-a)/n
        hz = round(rate/step)
        pad = round(a/step)
        z = np.arange(n+pad)*step+(a-step*pad)
        loop = (pad, pad+n)
    else:
        z = np.arange(0, len(x)-1, step)
    w = math.ceil(27*max(step, 1))
    t = np.arange(-w, w+1)
    flt = np.sinc(t*.928/step)*np.kaiser(len(t), 8.)
    flt /= sum(flt)
    if loop:
        buffer = np.concatenate((np.zeros(w), x[:b], np.resize(x[a:b], w+4)))
    else:
        buffer = np.pad(x, (w, w+3))
    v = np.pad(np.convolve(buffer, flt, mode='valid'), (4, 4))
    i = np.floor(z).astype(int)
    f = z-i
    i += 4
    c0, c1, c2, c3 = (v[i+d] for d in (-1, 0, 1, 2))
    y = c1+.5*f*((c2-c0)+f*((2*c0-5*c1+4*c2-c3)+f*(3*(c1-c2)+c3-c0)))
    return y, hz, loop


def gain(x, hz, target):
    x = x-x.mean()
    rms = np.mean(x[:round(.165*hz)]**2)**.5
    x *= min(.865/max(abs(x).max(), 1.e-8), target/max(rms, 1.e-8))
    return np.rint(x*32767).astype('<i2')


def tune(notes, label, sample, lo, hi, level, hz, attack, release,
         decay=0, sustain=0, semitones=0):
    x, root, rate, loop = sample
    root += semitones
    key = round(root)
    # The N64 bank stores an integer root and no separate fine-tune field.
    rate = round(rate*2**((key-root)/12))
    hz = min(hz, rate, math.floor(59400/2**((max(notes)-key)/12)))
    if not loop:
        duration = max((notes[k]+release+.090)*2**((k-key)/12) for k in notes)
        x = x[:int(rate*duration)+256]
    x, hz, loop = resample(x, rate, hz, loop)
    if not loop:
        k = min(len(x), round(.022*hz))
        x[-k:] *= np.linspace(1, 0, k)
    sample = Sample(label, gain(x, hz, level), key, 0, loop, hz)
    return Zone(sample, lo, hi, attack=attack, release=release,
                decay=decay, sustain=sustain, loop=bool(loop))


def melodic(bank, co, s2, played_notes):
    def add(p, name, rows, level, hz, attack, release, decay=0, sustain=0):
        if (0, p) not in played_notes:
            return
        zones = []
        lo = 0
        for hi, addr, shift in rows:
            notes = {k: d for k, d in played_notes[0, p].items() if lo <= k <= hi}
            if notes:
                if len(addr) == 3:
                    sample = s2.sample(*addr)
                else:
                    sample = co.sample(*addr)
                label = f'{name} {round(sample[1])}'
                zones.append(tune(notes, label, sample, lo, hi, level, hz, attack,
                                  release, decay, sustain, shift))
            lo = hi+1
        assert lo == 128 and zones
        bank[0, p] = name, zones

    def colo(name, limits, indices, tune=None):
        assert len(limits) == len(indices)
        return [(hi, (name, j), (tune or {}).get(j, 0)) for j, hi in zip(indices, limits)]

    # Each Colosseum sample has a distinct attack. Keep multisamples in
    # the guitar's low and middle registers. The flute plays above it.
    add(0, 'CO Felt piano', colo('Piano (no lag)', [58, 66, 75, 127], [6, 4, 2, 0]),
        .182, 22300, .001, .24, 1.86, 230)
    add(11, 'CO Vibraphone', colo('Vibraphone', [127], [0]), .187, 29000, .0007, .24, 1.38, 260)
    add(25, 'CO Guitar', colo('Acoustic Guitar', [47, 52, 57, 62, 127], [4, 3, 2, 1, 0]),
        .201, 22050, .0007, .275, 2.54, 250)
    add(27, 'CO Electric', colo('Electric Guitar', [70, 127], [3, 1]),
        .155, 21600, .002, .093, 1.88, 115)
    # Low open fifth plus the root an octave above. Keep the pick transient
    # and damp the release so sixteenth rests still open up between strokes.
    add(29, 'CO Power chord', colo('Electric Guitar Chords', [127], [0], {0: 12}),
        .187, 21900, .0007, .037, 1.75, 127)
    add(28, 'CO Muted', colo('Muted Guitar', [127], [0]),
        .198, 23100, .0008, .11)
    add(32, 'CO Finger bass', colo('Fingerstyle Bass', [127], [1]), .213, 20500, .001, .14, 2.23, 200)
    add(46, 'CO Pizzicato', colo('Pizzicato Strings', [55, 61, 69, 75, 127], [6, 5, 4, 2, 1],
                                  {6: -.14}), .213, 23600, .001, .175)
    add(8, 'CO Harp', colo('Harp', [70, 127], [5, 3]), .186, 21800, .002, .29, 1.50, 192)
    add(47, 'CO Timpani', colo('Timpani', [127], [0], {0: .05}),
        .192, 21360, .001, .235, 1.95, 230)
    add(49, 'CO Legato', colo('Strings', [59, 127], [8, 6]), .175, 18750, .109, .22)
    add(74, 'CO Flute', colo('Flute', [64, 69, 76, 84, 127], [4, 3, 2, 1, 0]),
        .164, 22050, .009, .119)

    # Real Stadium 2 bank / instrument / low-middle-high addresses.
    # Small tuning trims keep sustained octaves together. The lower
    # brass and horn regions share identical waves and tuning.
    add(13, 'S2 Marimba', [(55, (17, 10, 0), -12), (65, (17, 10, 1), -12),
                           (127, (17, 10, 2), -12)], .202, 25900, .0007, .195, 1.65, 310)
    add(35, 'S2 Bass', [(48, (13, 0, 0), -11.90), (54, (13, 0, 1), -12),
                        (127, (13, 0, 2), -12)], .219, 23500, .001, .133, 1.91, 164)
    add(44, 'S2 Pizzicato', [(127, (30, 3, 1), 12)], .210, 29200, .001, .162, .95, 280)
    strings = [(66, (13, 1, 0), 0), (75, (13, 1, 1), .07), (127, (13, 1, 2), 0)]
    add(50, 'S2 Strings', strings, .210, 24600, .004, .135)
    add(60, 'S2 Low horns', [(49, (14, 2, 1), .02), (56, (14, 1, 0), .11),
                             (127, (14, 1, 1), -.06)], .194, 23000, .004, .117)
    add(62, 'S2 Brass', [(56, (14, 1, 0), .11), (68, (14, 1, 1), -.06),
                         (75, (19, 4, 1), .05), (127, (19, 4, 2), .07)],
        .194, 23000, .003, .112)


def percussion(bank, co, s2, played_notes):
    # The cartridges use channel 10 as bank 128. Give the tropical and
    # arena kits separate programs, leaving the original kit intact.
    def drum(key, wave, rate, level, seconds, hz=22200):
        x = wave[:round(rate*seconds)].copy()
        k = min(len(x)//4, round(rate*.017))
        x[-k:] *= np.linspace(1, 0, k)
        x, hz, _ = resample(x, rate, min(hz, rate))
        sm = Sample(f'Drum {key}', gain(x, hz, level), key, 0, (), hz)
        return Zone(sm, key, key, attack=.0001, release=min(seconds, .42), loop=False, fixed=True)

    island = {
        36: ('Drum Kit', 8, .173, .43), 37: ('Drum Kit', 17, .115, .16),
        38: ('Drum Kit', 3, .130, .36), 42: ('Drum Kit', 2, .093, .15),
        45: ('Drum Kit', 11, .143, .53), 46: ('Drum Kit', 1, .091, .34),
        49: ('Drum Kit', 7, .108, 1.02), 63: ('Latin Kit', 7, .142, .14),
        64: ('Latin Kit', 5, .153, .16), 82: ('Latin Kit', 8, .122, .15),
        76: ('Latin Kit', 4, .132, .15), 78: ('Latin Kit', 2, .125, .18),
    }
    arena = {
        # source drum, playback rate, gain, end of tail
        36: (15, 17500, .178, .41), 38: (19, 28800, .154, .32),
        42: (21, 28800, .105, .15), 45: (20, 17800, .165, .44),
        46: (25, 28800, .095, .36), 49: (28, 28800, .108, 1.16),
        51: (58, 28800, .097, .78),
    }
    originals = {z.lo: z for z in bank[128, 0][1]}
    for p, title in ((8, 'CO Island kit'), (16, 'S2 Arena kit')):
        kit = []
        for key in sorted(played_notes.get((128, p), {})):
            if p == 16 and key in arena:
                j, rate, level, dur = arena[key]
                x, _, _, _ = s2.sample(13, j, -1)
                z = drum(key, x, rate, level, dur)
            elif key in island:
                src, j, level, dur = island[key]
                x, _, rate, _ = co.sample(src, j, trim=False)
                z = drum(key, x, rate, level, dur)
            else:
                z = originals[key]
            kit.append(z)
        if kit:
            bank[128, p] = title, kit


INSTRUMENTS = Path(__file__).resolve().parents[2] / 'art/instruments'


def ocarina():
    """Adapt the isolated editor preset to the cartridge sampler."""
    data = tables((INSTRUMENTS/'Ocarina.sf2').read_bytes())
    preset, _ = records(data, 'phdr', '20sHHHIII')
    zone, = regions(data)
    wave, _ = records(data, 'shdr', '20s5IBbHH')
    name, a, b, ls, le, rate, root, cents, link, kind = wave
    assert preset[1:3] == (79, 0) and zone[53] == 0 and zone[54] == 1
    assert kind == 1 and not link and a < ls < le <= b
    # SF64 stores integer root keys. Keep the source pitch correction by
    # folding it into the rate. Four copies of the 44-frame sustain give
    # VADPCM an exact multiple of a 16-frame block without stretching it.
    hz = round(rate * 2**(cents/1200))
    pcm = np.frombuffer(data['smpl'], dtype='<i2').astype(float)
    repeats = 16 // math.gcd(16, le-ls)
    x = np.concatenate((pcm[a:ls], np.tile(pcm[ls:le], repeats)))
    sample = Sample(name.rstrip(b'\0').decode(), gain(x, hz, .172),
                    root, 0, (ls-a, len(x)), hz)
    return 'Ocarina', [Zone(sample, zone[43] & 255, zone[43] >> 8,
                            attack=.007, release=.16)]


def mikan_patch(program, notes):
    """Read the supplied instrument splits. Source programs are not GM."""
    source, level, hz, attack, release = {
        77: (32, .171, 18600, .006, .146),    # Shakuhachi 2
        106: (33, .184, 19200, .001, .134),   # Shamisen
        107: (15, .184, 18100, .001, .196),   # Koto
    }[program]
    data = tables((INSTRUMENTS/'Mikan.sf2').read_bytes())
    presets = records(data, 'phdr', '20sHHHIII')
    inst = records(data, 'inst', '20sH')
    waves = records(data, 'shdr', '20s5IBbHH')
    pcm = np.frombuffer(data['smpl'], dtype='<i2')
    name, _, _, i, *_ = next(p for p in presets if p[1:3] == (source, 0))
    assert records(data, 'pgen', 'HH')[i] == (41, i)
    parts = []
    for g in regions(data)[inst[i][1]:inst[i+1][1]]:
        keys = g.get(43, 0x7f00)
        lo, hi = keys & 255, keys >> 8
        used = {k: d for k, d in notes.items() if lo <= k <= hi}
        if not used:
            continue
        label, a, b, ls, le, rate, root, cents, link, kind = waves[g[53]]
        assert not link and kind == 1 and g[54] == 1
        key = g.get(58, root) - g.get(51, 0) - (g.get(52, 0)+cents)/100
        loop = (ls-a+g.get(2, 0), le-a+g.get(3, 0))
        decay = 2**(g[36]/1200) if 36 in g else 0
        sample = pcm[a:b].astype(float), key, rate, loop
        parts.append(tune(used, label.split(b'\0', 1)[0].decode(), sample, lo, hi,
                          level, hz, attack, release, decay, g.get(37, 0)))
    return name.split(b'\0', 1)[0].decode(), sorted(parts, key=lambda z: z.lo)


def finish_bank(bank, scores, out):
    """Use the same project instruments with imported and rebuilt ensembles."""
    lengths = played(scores)
    for patch in (77, 79, 106, 107):
        key = (0, patch)
        if key in lengths:
            bank[key] = ocarina() if patch == 79 else mikan_patch(patch, lengths[key])
    full = out/'Ensemble.sf2'
    trimmed = out/'IslandWalker64.sf2'
    write_bank(full, 'IslandWalker 64 - Ensemble', bank)
    compact_bank(full, trimmed, scores)
    return trimmed


def build_bank(source, colo, stadium2, scores, out):
    bank = unpack_bank(source)
    # The original synthetic string, bass and steelpan patches are stored
    # at 32 kHz, but the mixer outputs at ~22 kHz. Low-pass before reducing
    # the rate and keep the complete release and key split for every note.
    for patch, hz in ((24, 24000), (33, 19500), (114, 23400)):
        for zone in bank[0, patch][1]:
            sm = zone.sample
            assert not sm.loop
            x, sm.rate, _ = resample(sm.pcm.astype(float), sm.rate, hz)
            sm.pcm = np.rint(x).clip(-32767, 32767).astype('<i2')
    lengths = played(scores)
    co, s2 = Colosseum(colo), Stadium2(stadium2)
    melodic(bank, co, s2, lengths)
    percussion(bank, co, s2, lengths)
    # Release time still occupies a hardware voice, even when the tail is
    # already effectively inaudible. Keep the slower pad and chime decays,
    # but avoid stacking a second of drum tails in a rapid snare fill.
    releases = {0: .207, 8: .252, 10: .310, 11: .206, 12: .184, 13: .171, 24: .185, 25: .220,
                33: .118, 35: .119, 44: .153, 45: .159, 46: .170, 47: .20,
                49: .22, 114: .213}
    for (number, patch), (_, parts) in bank.items():
        for z in parts:
            limit = (.42 if z.lo == 49 else .155) if number else releases.get(patch, .135)
            z.release = min(z.release, limit)
    return finish_bank(bank, scores, out)
