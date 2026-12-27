"""Stadium materials for the nine Valencian plants and mushrooms.

The form IDs are IslandWalker IDs. All pattern coordinates refer to the
original Stadium texture pages, before reduction to the cartridge budget.
The original and shiny palettes share the same mesh and UV coordinates.
"""


def split_fronds(model):
    """Oddish uses just one leaf texture. Give two fronds a second slot."""
    if 10 in model.textures:
        return
    groups = {9: [], 10: []}
    for triangle in model.tris[9]:
        # The first and fourth chains attach high and to opposite sides.
        # Split by joint rather than vertex coordinates to keep stitched
        # edges and leaf tips together throughout every animation.
        slots = {10 if 20 <= v[0] <= 26 or 44 <= v[0] <= 50 else 9 for v in triangle}
        assert len(slots) == 1
        groups[slots.pop()].append(triangle)
    assert len(groups[10]) == 104
    model.tris.update(groups)
    model.textures[10] = model.textures[9]


def mix(a, b, t):
    t = max(0, min(1, t))
    return tuple(round(x + (y - x) * t) for x, y in zip(a, b))


def shade(base, strength):
    if strength > 1:
        return mix(base, (255, 255, 255), (strength - 1) * 1.3)
    return mix((0, 0, 0), base, strength)


# Broad red rings and smaller satellite spots, with a darker outer edge.
# On Vileplume the top and curled edges of a petal use different UVs.
PETALS = {
    11: ((21, 12, 8, 7), (9, 23, 6, 5), (8, 8, 3, 3), (24, 25, 3, 4)),
    13: ((10, 12, 7, 9), (23, 22, 6, 6), (23, 7, 4, 3), (10, 25, 2, 2)),
    14: ((11, 14, 9, 8), (25, 20, 5, 6)),
    15: ((16, 17, 11, 10), (5, 5, 3, 3)),
}
GLOOM = ((21, 11, 8, 7), (8, 19, 5, 6), (21, 25, 4, 4))
PARAS = ((19, 7, 5, 5), (25, 18, 5, 5), (15, 25, 5, 5), (7, 15, 5, 5))
# Half a cap. The last column mirrors down the centerline of Parasect.
PARASECT = ((15, 12, 8, 8), (6, 26, 5, 6), (24, 31, 7, 8),
            (11, 43, 7, 6), (21, 56, 6, 5), (32, 11, 6, 6), (32, 46, 5, 5))


def rings(x, y, spots, shiny, cap=False):
    if shiny:
        body, edge = (177, 35, 105), (94, 12, 52)
        ink, center = (255, 174, 54), (143, 22, 65)
    elif cap:
        body, edge = (249, 69, 116), (124, 12, 31)
        ink, center = (255, 159, 43), (229, 24, 65)
    else:
        body, edge = (255, 136, 22), (153, 20, 8)
        ink, center = (217, 39, 12), (255, 125, 18)
    for cx, cy, rx, ry in spots:
        d = (((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2) ** .5
        # Blend one texel across a curve before RGBA5551 quantization.
        span = min(rx, ry)
        if d < 1 + .5 / span:
            color = mix(center, ink, .5 + (d - .46) * span) if rx > 4 else ink
            color = mix(color, edge, .5 + (d - .84) * span)
            return mix(color, body, .5 + (d - 1) * span)
    return body


def flower(form, slot, rgb, x, y, shiny):
    r, g, b = rgb
    if form in (43, 472) and slot in (9, 10):
        # A single ramp across the whole page prevents white seams where
        # two independently lit source swatches meet on the middle rib.
        if not shiny:
            if slot == 9:
                return None
            stops = (100, 24, 6), (248, 110, 12), (255, 201, 75)
        elif form == 472 and slot == 10:
            stops = (100, 87, 8), (233, 190, 23), (255, 233, 110)
        else:
            stops = (54, 92, 9), (149, 200, 37), (205, 242, 108)
        if g < 164:
            return mix(stops[0], stops[1], (g - 45) / 119)
        return mix(stops[1], stops[2], (g - 164) / 80)
    if form == 473 and slot == 6:
        return rings(x, y, GLOOM, shiny)
    if form == 474:
        if slot in PETALS:
            return rings(x, y, PETALS[slot], shiny)
        if slot == 12:
            # A narrow red roll where each upper petal turns under.
            if shiny:
                return shade(mix((177, 35, 105), (112, 16, 59), (y - 9) / 7), r / 139)
            return shade(mix((255, 137, 22), (207, 34, 10), (y - 9) / 7), r / 139)
        if slot == 10:
            return (252, 185, 76)
    if form == 475 and slot == 9:
        return shade(rings(x, y, ((16, 15, 12, 12),), shiny), 1 + (g - 70) / 400)
    return None


# Bellsprout, Weepinbell and Victreebel share three paints. Their leaves,
# eyes and lips live in different slots and have different source highlights.
PITCHERS = {
    476: ((1, 2), (9,), (7, 8), (255, 164)),
    477: ((0, 2, 3), (1,), (8,), (255, 189)),
    478: ((0, 1, 7), (2, 5), (4,), (246, 139)),
}


def pitcher(form, slot, rgb, shiny):
    body, leaves, lips, base = PITCHERS[form]
    r, g, b = rgb
    if slot in body and min(r, g) > b + 22:
        # The lighter green patches are embedded into the yellow skins.
        gold = (249, 149, 40) if shiny else (244, 143, 25)
        return shade(mix(gold, (255, 203, 58), (g - r) / 100), g / 255)
    if slot in leaves and g >= r:
        scale = 238 if form == 476 else 255
        leaf = (163, 48, 98) if shiny else (181, 221, 53)
        return shade(leaf, (g + .4 * (r - 190)) / scale)
    if slot in lips:
        lip = (204, 62, 112) if shiny else (255, 174, 134)
        return shade(lip, r / base[0] + max(0, g - base[1]) / 350)
    if form == 476 and slot == 0 and not shiny:
        return (round(r * .75), round(g * .53), round(b * .33))
    return None


def mushroom(form, slot, rgb, x, y, shiny):
    r, g, b = rgb
    if form == 479:
        if slot == 3:
            return rings(x, y, PARAS, shiny, True)
        if slot == 2:
            return mix((255, 193, 133), (217, 29, 69), 1 - g / 172)
        if slot not in (0, 1, 4, 10) or r <= g:
            return None
    else:
        if slot == 4:
            return rings(x, y, PARASECT, shiny, True)
        if slot == 3:
            return shade((149, 16, 82) if shiny else (219, 36, 82), r / 222)
        if slot not in (0, 1, 2, 5, 6) or r <= g:
            return None
    return shade((247, 142, 37) if shiny else (237, 22, 44), (r + g * .42) / 272)


def paint_form(form, slot, image, alternate=None):
    data = image.load()
    shiny = alternate is not None
    destination = alternate.copy() if shiny else image
    output = destination.load()
    for y in range(image.height):
        for x in range(image.width):
            *rgb, alpha = data[x, y]
            if form <= 475:
                paint = flower(form, slot, rgb, x + .5, y + .5, shiny)
            elif form <= 478:
                paint = pitcher(form, slot, rgb, shiny)
            else:
                paint = mushroom(form, slot, rgb, x + .5, y + .5, shiny)
            if paint is not None:
                output[x, y] = (*paint, alpha)
    return destination
