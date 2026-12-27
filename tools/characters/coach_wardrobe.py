"""IslandWalker trainer outfits, indexed like data/trainers/pic_pointers.asm.

The four ink portraits are the silhouette and accent reference. A kit is
head style, outer layer, lower half and four RGB swatches for hair, cloth,
trousers and trim. The field cast has its own already packed models.
"""
from typing import NamedTuple
from .coach_radio import RADIO_OUTFITS


class Kit(NamedTuple):
    head: str
    coat: str
    legs: str
    hair: int
    cloth: int
    pants: int
    trim: int
    scale: int
    skin: int
    details: str


def outfit(shape, colors, scale=100, skin=0, details=''):
    return Kit(*shape.split(), *(int(c, 16) for c in colors.split()), scale, skin,
               frozenset(details.split()))


# Reuse the same people in the story and on the opposite side of the field.
# Field role -> trainer class, shared mesh archive, height percentage.
# The story keeps its own name, dialogue, path and gestures.
STORY_TRAINERS = {8: ('CROSS1', 'Cross', 105), 9: ('LORELEI1', 'Lorelei', 113)}
FIELD = {10: 6, 22: 1, 25: 3, 37: 2, 67: 9, 68: 9, 69: 9, 71: 8, 105: 5}
# Packed full outfits use their original bind-space faces and expressions.
# A named outfit is shared across the field, the room and the challenge.
FEATURED={
    **RADIO_OUTFITS,
    'LOCAL_NAMBA':('Namba',110),
    'LOCAL_QUACKENPOKER':('Quackenpoker',86),
    'LOCAL_RALPH':('Ralph',100), 'LOCAL_EMILY':('Emily',100),
    'GRUNTM':('GruntM',106), 'GRUNTF':('GruntF',104),
    'LOOKER':('Looker',111), 'YELLOW':('Yellow',112),
    'LOCAL_NURSE':('Nurse',103),
    'LOCAL_DAISY':('Daisy',100),
    'LOCAL_MECHANIC':('Mechanic',108),
    'TWINS':('Twins',81),
    'SUPER_NERD':('SuperNerd',100),
    'LOCAL_ELDER':('Elder',97),
    'LOCAL_GRAN':('Gran',94),
    'POKEFANM':('FanDad',107),
    'POKEFANF':('FanMom',103),
    'LOCAL_GYM_GUIDE':('Guide',107),
    'OFFICER':('Officer',108),
    'SAILOR':('Sailor',111),
    'TRACEY1':('Tracey',104), 'KIMONO_GIRL':('Kimono',104),
    'LOCAL_SENTA':('Senta',81), 'LOCAL_MATEO':('Mateo',105),
    'BEAUTY':('Beauty',110),
    'CISSY':('Cissy',112), 'DANNY':('Danny',117), 'BUG_CATCHER':('BugBoy',89),
    'BUG_CATCHER_F':('BugGirl',91), 'SWIMMERM':('Swimmer',108),
    'SWIMMERF':('SwimmerF',104), 'COOLTRAINERM':('AceM',107),
    'COOLTRAINERF':('AceF',104), 'GENTLEMAN':('Gentleman',111),
    'PICNICKER':('Picnicker',94), 'CAMPER':('Camper',95),
    'HIKER':('Hiker',113), 'BURGLAR':('Burglar',105),
    'BLACKBELT_T':('BlackBelt',113), 'JUGGLER':('Juggler',109),
    'BIRD_KEEPER':('BirdKeeper',103), 'BRUNO':('Bruno',118),
    'KOGA':('Koga',111), 'CHAMPION':('Lance',114), 'BROCK':('Brock',106),
    'MISTY':('Misty',99), 'LT_SURGE':('Surge',117), 'ERIKA':('Erika',104),
    'SABRINA':('Sabrina',108), 'GREEN':('Green',101), 'AGATHA':('Agatha',95),
    'LOCAL_JENNY':('Jenny',109), 'LOCAL_CLERK':('Clerk',105),
    'LOCAL_DESK':('Counter',103),
}

KITS = {
    1: outfit('pony tank skirt', 'bf3f2c 292836 cf343b fcf8eb', 112, 1, 'ribbon'),
    2: outfit('spikes tux pants', 'ae4027 f3f5fe 9e2e44 d34235', 107, 1, 'tie'),
    3: outfit('spikes vest pants', '761808 e1dab6 6c7776 393551', 117, 1, 'boots'),
    4: outfit('long vest skirt', '943137 d65643 712d45 ffdc8b', 111, 1, 'belt'),
    5: outfit('spikes vest pants', '262234 c53731 384063 303142', 114, 1, 'gloves'),
    6: outfit('tails blouse skirt', '814935 f9fbff f2ebe7 70c0c8', 96, 0, 'bow'),
    7: outfit('bald bare gi', '45322b e2834a f9f1dc 2e2421', 116, 2, 'beard heavy'),
    8: outfit('pony tunic shorts', '3c65ac 4161a0 244272 93c9ec', 110, 0, 'cape boots'),
    9: outfit('bob jacket pants', 'b12b51 31243a 343747 e74b4c', 103, 0, 'masculine'),
    11: outfit('wave tux pants', '8c373a 853663 623965 d54e5f', 106, 0, 'mask bow'),
    12: outfit('cap vest shorts', '302527 db5520 e5e0bf fff9e6', 99, 1, 'bag'),
    13: outfit('spikes bare gi', '283037 c88e64 f8f1e7 34293b', 118, 2, 'bands heavy'),
    14: outfit('long tank skirt', 'b2b4ce 2c2a45 434675 db4d3b', 110, 0, 'boots'),
    15: outfit('spikes tunic pants', '313245 3b2957 3b3059 9559b3', 108, 1, 'scarf'),
    16: outfit('spikes tux pants', 'b93723 2f3041 363949 9e232c', 113, 1, 'cape gloves'),
    17: outfit('spikes vest pants', '38262a 65a949 644832 f88840', 106, 2),
    18: outfit('side tank shorts', 'd0521c fae449 4479af d93927', 98, 1, 'straps'),
    19: outfit('spikes tank pants', 'e7c95a 538456 536341 3a433a', 117, 2, 'shades heavy'),
    20: outfit('wave coat pants', 'd7ded4 eceff5 396352 487e7e', 108, 1, 'glasses'),
    21: outfit('bob tunic skirt', '252837 f8edd6 688749 db4146', 103, 0, 'band sash'),
    23: outfit('spikes polo shorts', '2a2840 56588e 635338 f4eee2', 90, 2, 'bag'),
    24: outfit('spikes jacket pants', '304a7c 386bb8 183068 fffffe', 100),
    26: outfit('pony tunic pants', '49345a 4a2b63 504273 c64c83', 97, 0, 'scarf'),
    27: outfit('wave jacket pants', 'e3dfdc b45e28 654032 292839', 104, 1, 'gloves'),
    28: outfit('capf jacket shorts', '402b2e be5734 553028 f7ede5', 101, 1, 'gloves boots'),
    29: outfit('long tank skirt', '3e493b 4ca48b 4dc6ad f5faeb', 111, 0, 'sunhat'),
    30: outfit('wave coat pants', '523565 5d3591 443059 ad64ca', 110),
    31: outfit('cap rocket pants', '312930 2e2934 373343 c41f36', 106, 1, 'gloves boots'),
    32: outfit('wave tux pants', 'c2b3a9 4b4771 303544 eef4ff', 105, 0, 'brim tie beard'),
    33: outfit('bob jacket pants', '9b6180 d74d93 e9588b ffe9ee', 103, 0, 'beanie glasses'),
    34: outfit('bob tux skirt', '343d27 475842 304534 f7f5de', 106, 0, 'glasses'),
    35: outfit('long tunic pants', '382239 c74158 35303f ef8aa0', 107, 0, 'boots'),
    36: outfit('short polo shorts', '433620 efefe0 508c3a a4cd42', 88, 1, 'straw bag'),
    38: outfit('short bare shorts', '254472 2574b1 3062b9 f0d440', 108, 2, 'shades'),
    39: outfit('bob tank shorts', '415aa9 447ad2 404ba3 e8ebff', 102, 1, 'swim'),
    40: outfit('short polo pants', '283240 f0eee1 f8f6e9 23478a', 111, 1, 'sailor scarf heavy'),
    41: outfit('short polo shorts', '272434 f3f6e6 3c4355 565b75', 101, 1, 'glasses'),
    42: outfit('long jacket pants', 'af2445 332339 343747 e1414b', 105, 0, 'masculine'),
    43: outfit('long vest pants', 'efe2db b93f30 323040 d76548', 111, 1, 'belt masculine'),
    44: outfit('short vest pants', '4b2e2d 7658a9 695066 eedcd1', 111, 2, 'straw beard heavy bag'),
    45: outfit('spikes vest pants', '282339 504569 454053 f2b548', 110, 2, 'shades heavy'),
    46: outfit('bald coat pants', 'f7eee8 f5fafb 31514c 433839', 108, 1, 'shades beard'),
    47: outfit('short tunic pants', '4d3470 714c98 50357c ebe7dc', 101, 1, 'beanie mask'),
    48: outfit('spikes tunic gi', '922452 9b2956 c34350 f8d866', 109, 2, 'heavy'),
    49: outfit('spikes tux pants', '4b3d9e 4857ce 3e367b f6efe0', 104, 0, 'cape'),
    50: outfit('spikes tunic gi', '29232a f7f0df fbf7f1 3e3548', 112, 1, 'band belt'),
    51: outfit('wave rocket pants', '613574 4a3056 44354f c83140', 106, 1, 'gloves'),
    52: outfit('short tunic pants', '232d47 45567d 3e547a e8efdd', 96),
    53: outfit('capf polo shorts', '4d312c 89c940 448744 fcda40', 93, 1, 'bag'),
    54: outfit('cap polo shorts', '6a3723 76bf46 478545 ffe240', 94, 1, 'bag'),
    55: outfit('bob rocket skirt', 'ab2043 332b42 3f3749 d23949', 108, 0, 'boots gloves'),
    56: outfit('bald tunic pants', '42364a 2f3773 4b4a86 e5d4b9', 106, 1, 'belt'),
    57: outfit('bob tunic skirt', 'e2e0e6 484671 745b85 ead8ae', 95, 2, 'sash'),
    58: outfit('short jacket pants', '453256 63487f 3e3269 c3a5f7', 106, 1, 'beanie mask'),
    59: outfit('bald polo pants', '3d2222 39313a a44730 f2c841', 109, 1, 'heavy'),
    60: outfit('bob tunic skirt', '31282f c54c43 e77939 efd5ad', 106, 0, 'sash ribbon'),
    61: outfit('tails blouse skirt', '502949 df2992 e63869 f5cb28', 81, 0, 'bow'),
    62: outfit('bob blouse skirt', '613242 984779 6c315c f5a8c8', 100, 1, 'bow heavy sash'),
    63: outfit('cap vest pants', '241f2d ca302e d6c39e f8f3df', 101, 0, 'red bag bands'),
    64: outfit('spikes jacket pants', '235478 24436b 24304b 131926', 104, 1, 'pendant cuffs'),
    65: outfit('short polo pants', '3f2d38 4d3a95 332f69 f4d24a', 107, 1, 'police'),
    66: outfit('capf rocket shorts', '92324a 332936 352d3a cf3541', 104, 0, 'gloves boots'),
    70: outfit('wave polo shorts', '224337 80ae4b 89603e e8403c', 101, 1, 'band bag'),
    72: outfit('tails blouse skirt', '542636 f3a3ac 983753 e26078', 91, 0, 'straw'),
    73: outfit('short tank shorts', '3f252f f4e7df 704382 7339a0', 109, 2, 'band'),
    74: outfit('wave rocket pants', '276461 202234 242432 d8292a', 107, 0, 'boots whitegloves'),
    75: outfit('pony rocket shorts', 'd28638 252435 29243a e03d36', 108, 1, 'boots whitegloves'),
    77: outfit('wave coat pants', '433124 a67c45 433746 3d3539', 111, 1, 'tie'),
    78: outfit('long rocket skirt', 'c02c4f f6f4fd f1edf5 d92c35', 110, 0, 'boots gloves swoop'),
    79: outfit('bob rocket pants', '735394 f8f5ff e8ecf2 dc2930', 108, 0, 'boots gloves'),
    81: outfit('bald tux pants', '773517 c75720 b15127 3f2a26', 103, 1, 'heavy beard'),
    82: outfit('pony jacket pants', 'f6cd52 de7933 31303b f5ede3', 89, 1, 'straw bag'),
    83: outfit('spikes tank pants', '742324 e04429 ad3431 ffe9d2', 107, 1, 'beanie'),
    84: outfit('cap vest shorts', '19395a 158eb9 243752 84dfea', 101, 0, 'bag'),
    85: outfit('capf vest shorts', '18354d 1fa9cd 223b5e 80e3e5', 100, 0, 'bag'),
    86: outfit('cap jacket pants', '4c3222 327347 3f673f ce6835', 102, 1, 'belt'),
    87: outfit('bald vest pants', '653121 733439 493147 c06755', 113, 1, 'heavy shades'),
    88: outfit('spikes jacket pants', '57352e b12d29 d9c6b0 efd7bf', 113, 1, 'band gloves cape'),
    89: outfit('tails tank shorts', 'a0333b ec4932 a93034 fbf1d9', 92, 1, 'ribbon'),
    90: outfit('wave coat pants', '5d9142 f2fad9 f3ede0 5c9140', 114, 1, 'pendant'),
    91: outfit('short tunic pants', '211f29 30303a 24232b f4ebe1', 102, 1, 'ears'),
    93: outfit('short tunic pants', 'cc5181 e65996 c13869 e7dc7a', 101, 1, 'ears'),
    94: outfit('long tank skirt', '693421 243532 182e29 f4f9e7', 102, 0, 'sunhat boots bag'),
    95: outfit('wave tux pants', '834b5c 573167 51315c ebefdf', 108, 1, 'tie cape'),
    96: outfit('tails jacket shorts', '384498 ecd9e8 3957b7 ef4644', 97, 0, 'band'),
    97: outfit('short vest shorts', '8c3620 f7e9d8 b25127 e2592a', 104, 1, 'brim bag'),
    98: outfit('long blouse skirt', '3670ac 63bced 3571b1 e8f8ff', 102, 0, 'sunhat bag'),
    99: outfit('short tunic pants', '352e63 39318b 302f75 b0d8ff', 109, 1, 'swim mask'),
    100: outfit('bob tunic pants', '414397 6353b8 3d3990 e4ddee', 105, 1, 'swim mask'),
    102: outfit('long tux pants', '29245f f4f6ff 252354 387dc0', 113, 1, 'cuffs gloves geeta'),
    103: outfit('short coat shorts', '303a34 f8fffa 315f40 4d9040', 114, 2, 'kukui cap shades'),
    104: outfit('long tank skirt', '3251ab 3e71cd 4258c6 96deff', 111, 0, 'brim boots'),
    106: outfit('bob jacket skirt', 'eadfec 743574 e2d7b6 5a2e68', 94, 1, 'belt'),
}
# The paired portraits split into two owners when staged. Use the lead
# for a single-class lookup. Variant portraits share the same outfit.
for twin, lead in ((76, 74), (80, 78), (92, 91), (101, 4)):
    KITS[twin] = KITS[lead]
assert set(KITS).isdisjoint(FIELD)
assert set(KITS) | set(FIELD) == set(range(1, 107))

# Local-only costumes come after the canonical trainer directory. They
# never become trainer classes, save IDs or potential opponents.
LOCAL_KITS = {
    'NURSE':     outfit('capf blouse skirt', 'e86280 f5a4a8 e88c99 fffdf0', 103, 0, 'nurse apron'),
    'CLERK':     outfit('cap polo pants', '3b2e32 2884ba 303b63 e5f5e2', 104, 1, 'mart badge'),
    'JENNY':     outfit('capf blouse skirt', '138787 4d76c5 395292 26395a', 109, 0, 'constable police boots belt'),
    'SENTA':     outfit('spikes tee pants', '202932 f3ca5a 556432 343f29', 80, 1, 'belt boots cargo'),
    'GYM_GUIDE': outfit('wave polo pants', '443537 d55535 e1bb86 ffe5b2', 105, 1, 'glasses badge'),
    'DESK':      outfit('bob jacket skirt', '6b3737 dd6142 733e54 ffefc9', 101, 0, 'badge bow'),
    'GRAN':      outfit('bob blouse skirt', 'b3a69d 9c608d 6e4569 f5d59c', 92, 1, 'bun glasses sash'),
    'ELDER':     outfit('bald polo pants', 'd9d1c9 74a078 695b53 f9ce70', 95, 1, 'beard heavy'),
    'MECHANIC':  outfit('cap jacket pants', '703e2d 3e6873 2d485f f9a946', 107, 2, 'badge cuffs boots whitegloves'),
    'DAISY':     outfit('long blouse skirt', 'a75729 f2e8ca 558865 fbc239', 99, 0, 'bow sash'),
    'MATEO':     outfit('spikes tee pants', '1e303e 42bdaa 2b485d 945531', 105, 1, 'belt boots'),
    'NAMBA':     outfit('bald coat pants', 'cd6847 fffdf8 93799e f4640b', 110, 1, 'belt'),
    'RALPH':     outfit('short vest shorts', '693125 204db7 201d29 302a47'),
    'EMILY':     outfit('tails vest skirt', 'ffe490 e72747 e72747 d71f35'),
    'QUACKENPOKER':outfit('spikes polo shorts', '484957 e0c287 e0c287 5d6035',86,1,'belt beard glasses heavy'),
}
