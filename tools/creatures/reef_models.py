"""Original low-poly battle rigs for five IslandWalker entries.

The build reads only the user's paired IslandWalker inks and party sheets.
The geometry, markings, expression pages and short clips are baked here.
"""
import struct

import stadium_models as sm

PRIMARY = (369, 370, 381, 382, 383)


def create(i):
    if i in (369, 370):
        from .reef_pollinators import create as pollinator
        return pollinator(i)
    if i == 381:
        from .reef_turtle import create as assemble
    elif i == 382:
        from .reef_anchor import create as assemble
    elif i == 383:
        from .reef_urchin import create as assemble
    else:
        raise ValueError(f'No reef model for IslandWalker index {i}')
    return assemble()


def encode(i):
    model = create(i)
    assert model.species == i and len(model.used) == len(model.ids)
    payload, copies, mesh, page = sm.encode_model(model, model.alternate)
    assert copies == 2 and len(payload) % 16 == 0 and mesh + page <= sm.SLOT_BYTES
    return struct.pack('>HHIII', i, copies, len(payload), mesh, page) + payload
