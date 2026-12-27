"""Shared source mapping for the island fields and rooms beyond Pinkan."""
import re

ROOMS = {
    'FUKUHARA_CENTER': 'FukuharaPokemonCenter',
    'ROUTE_56_GATE': 'Route56KinnowGate',
    'ROUTE_57_GATE': 'KinnowIslandRoute57Gate',
    'SHELL_HOUSE': 'ShellHouse',
    'ROUTE_58_GATE': 'Route58NavelGate',
    'NAVEL_LOWER': 'NavelLowerStation',
    'NAVEL_UPPER': 'NavelUpperStation',
    'NAVEL_HOUSE': 'NavelSouthHouse',
    'NAVEL_CENTER': 'NavelIslandPokecenter1F',
    'NAVEL_MART': 'NavelIslandPokemart',
    'ROUTE_59_GATE': 'Route59MoroGate',
}

# Kinnow uses a native 3D city plan in kinnow.py. Keep both gate
# indices and omit its undeveloped interior stubs from the script importer.
def destination(target, index):
    # Route 56 East now begins its warp list at the Fukuhara exit.
    # The gate uses this same translation when returning from indoors.
    if target == 'ROUTE_56_EAST':
        assert index > 1
        return index-1
    return index


def fields():
    from archipelago import REGIONS
    return {r.key:r.name for r in REGIONS if r.bank>=10 and r.key!='KINNOW'}


def map_script(root, name):
    """The two stations share code but have independent map event lists."""
    station=name in ('NavelLowerStation','NavelUpperStation')
    source='NavelCableStations' if station else name
    raw=(root/'maps'/(source+'.asm')).read_text(encoding='utf-8-sig')
    if not station:
        return raw
    lower,upper=raw.split('NavelUpperStation_MapScripts:',1)
    return lower if name=='NavelLowerStation' else 'NavelUpperStation_MapScripts:'+upper


def labels(raw):
    """Scope repeated local labels (e.g. .Text and .Prompt) to their script."""
    parts=re.split(r'(?m)^([.\w]+)::?[ \t]*(?:;.*)?$',raw)
    scope=''
    for key,data in zip(parts[1::2],parts[2::2]):
        if not key.startswith('.'):
            scope=key
        else:
            key=scope+'_'+key[1:]
        yield key,data


def commands(root, name, op):
    for line in map_script(root,name).splitlines():
        line=line.partition(';')[0].strip()
        if line.split()[:1]==[op]:
            yield [x.strip() for x in line[len(op):].split(',')]
