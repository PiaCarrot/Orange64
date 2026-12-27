"""Measure the final N64 idle silhouettes for the battle camera.

The rig banks were normalized to fit a preview turntable. Undo the part
of that normalization caused by hovering, outstretched wings and tails.
Actual sizes still come from IslandWalker's per-form Pokédex heights.
"""
import argparse
from functools import lru_cache
from math import cos, sin
from pathlib import Path
import re
from struct import unpack_from

import numpy as np

from attack_points import BANKS, ROOT, read_model, project
from formats.monster_compact import read_alias
from monster_motion import expand_bank


@lru_cache(maxsize=None)
def bank(name):
    data = expand_bank((ROOT / 'filesystem' / (name + '.bin')).read_bytes())
    magic, count, species, lookup, version = unpack_from('>4sHHII', data)
    assert magic == b'IWM1' and version == 4 and lookup == (count + 1) * 16
    return data, tuple(read_alias(data, lookup + 2*i)[0] for i in range(species))


def model(species):
    # Match load_model() in src/monsters.c. Wingull's perched rig is
    # never used in battle. Model slots 560..575 are female variations.
    for name in ('forms', 'mega', 'monsters', 'pbr'):
        if name == 'mega' and not 502 <= species < 560:
            continue
        if name == 'monsters' and (species == 254 or species >= 560):
            continue
        _, indices = bank(name)
        if species < len(indices) and indices[species]:
            return name, indices[species]
    return None


def margins(x, z, yaw, horizontal, relative):
    # Furthest extent on each side of the root seen from a typical
    # command camera. Perspective matters for long tails on the near side.
    along = cos(yaw) * z - sin(yaw) * x
    across = cos(yaw) * x + sin(yaw) * z
    offset = (across + horizontal * along) / (1 - relative * along)
    return max(.08, -offset.min()), max(.08, offset.max())


def poses(key):
    name, slot = key
    ident, vertices, pose, idle, actions = read_model(bank(name)[0], slot)
    assert actions > 0
    return np.array([project(vertices, pose(k)) for k in range(idle)])


@lru_cache(maxsize=None)
def measure(key):
    if key is None:
        raise ValueError('Every IslandWalker species must have an authored model')
    frames = poses(key)
    x, y, z = frames.reshape(-1, 3).T
    lift = max(0., -y.min() - .002)
    span = np.ptp(frames[:, :, 1], axis=1).mean()
    # A bird's wings can fold almost flat. Bound the correction to
    # avoid making a single flap larger than the rest of the lineup.
    correction = min(1.88, max(.82, 1 / max(.01, span + .01)))
    near = margins(x, z, 2.45, -.22, .31)
    far = margins(x, z, -.48, .25, .23)
    body = np.clip(np.median(y), .19, .76)
    radius = np.percentile(np.hypot(x, z), 85)
    shadow = np.clip(.10 + .65 * radius, .27, .64)
    reach = np.clip(np.percentile(z, 93), .18, .86)
    return (correction, y.max() + lift, lift, body, *near, *far, shadow, reach)


def generate():
    names = re.findall(r'^\s*\{"[^"]+", BD_(\w+), ', (ROOT/'src/battle_data_tables.inc').read_text(
        encoding='utf-8').partition('static const BdMove')[0], re.M)
    assert len(names) == 552, len(names)
    genders = (ROOT/'src/pbr_gender.inc').read_text().split('{')[1].split('}')[0]
    keys = {}
    for i, name in enumerate(names, 1):
        keys[i] = [model(i)]
    for offset, field in enumerate(genders.split(',')):
        keys[int(field)].append(model(560 + offset))
    out = ['// Generated from the packed rigs by tools/battle_sizes.py.',
           'static const Silhouette silhouettes[BD_NUM_POKEMON+1]={', '    {0},']
    for i, name in enumerate(names, 1):
        values = measure(keys[i][0])
        for extra in keys[i][1:]:
            # Share the authored scale across sexes but reserve space for both.
            alt = measure(extra)
            values = [a if k in (0, 3) else max(a, b)
                      for k, (a, b) in enumerate(zip(values, alt))]
        fixed = [round(x*96) for x in values]
        assert all(0 <= x <= 255 for x in fixed), (name, fixed)
        out.append('    {' + ','.join(map(str, fixed)) + '}, // ' + name)
    out.append('};')
    print('Measured', measure.cache_info().currsize - 1, 'battle rigs for', len(names), 'forms')
    return '\n'.join(out) + '\n'


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--check', action='store_true')
    args = parser.parse_args()
    path = ROOT/'src/battle_sizes.inc'
    result = generate()
    if args.check:
        assert path.read_text() == result, 'Regenerate with python tools/battle_sizes.py'
    else:
        path.write_text(result, encoding='utf-8', newline='\n')
