"""Furnish the three empty Kinnow source maps and the N64 Mail Store.

The order, exit indices and destination IDs come from the outdoor lots.
One letter is one movement tile. A, B and D are inspectable displays.
"""
from types import SimpleNamespace

from .kinnow import SHOPS

NAMES={'CENTER':'KinnowPokeCenter','MART':'KinnowMart',
       'SKATE':'KinnowSkateShop','MAIL':'KinnowMailStore'}
CELLS={
    'MART':(
        '############',
        'SSCSSSSSSSSS',
        '..C.........',
        '..C.........',
        'CC#.SS.SS.SS',
        '....SS.SS.SS',
        '............',
        '#..VV......#',
    ),
    'SKATE':(
        '##########',
        '#...#AAAAA',
        '#CCC#.....',
        '..........',
        '......BBB.',
        '..........',
        '..........',
        '#...VV...#',
    ),
    'MAIL':(
        '##########',
        'AAAAA#...#',
        '.....#CCC#',
        '..........',
        '.BBB......',
        '.........D',
        '......EE..',
        '#..VV....#',
    ),
}
# Keep script IDs stable. Nurse or clerk first, then local customers.
PEOPLE={
    'CENTER':((3,1,'NURSE','DOWN'),(0,6,'SAILOR','RIGHT'),(8,5,'LASS','DOWN')),
    'MART':((1,3,'CLERK','RIGHT'),(9,2,'FISHER','LEFT'),(6,3,'TWIN','LEFT')),
    'SKATE':((2,1,'BOARDER','DOWN'),(8,3,'COOLTRAINER_F','LEFT'),(1,5,'YOUNGSTER','RIGHT')),
    'MAIL':((7,1,'RECEPTIONIST','DOWN'),(1,2,'GENTLEMAN','RIGHT'),(6,5,'PC_GIRL','DOWN')),
}
DISPLAY='ABDE'


def displays():
    for key,rows in CELLS.items():
        for z,row in enumerate(rows):
            for x,c in enumerate(row):
                if c in DISPLAY:yield key,x,z,DISPLAY.index(c)+1


def layouts(rooms):
    codes=dict(rooms['TANGELO_CENTER'].codes,KINNOW_MAIL_STORE=0xfe03)
    collision={'#':'WALL','.':'FLOOR','C':'COUNTER','V':'WARP_CARPET_DOWN','S':'MART_SHELF'}
    for index,(key,symbol,*_) in enumerate(SHOPS,3):
        if key=='CENTER':
            grid=rooms['TANGELO_CENTER'].cells
        else:
            grid=[[collision.get(c,'WALL') for c in row] for row in CELLS[key]]
        w,h=len(grid[0]),len(grid)
        assert all(len(row)==w for row in grid)
        warps=[(x,h-1,'KINNOW_ISLAND',index) for x,c in enumerate(grid[-1])
               if c=='WARP_CARPET_DOWN']
        assert len(warps)==2
        if key=='CENTER':warps.append((9,0,rooms['POKECENTER_2F'].symbol,1))
        # Check the public aisles with all residents in position. Clerks
        # stand two cells away, with one solid counter between them and us.
        guests={(x,z) for x,z,*_ in PEOPLE[key]}
        assert len(guests)==len(PEOPLE[key])
        walk={(x,z) for z,row in enumerate(grid) for x,c in enumerate(row)
              if c in ('FLOOR','STAIRCASE','WARP_CARPET_DOWN')}
        todo=[warps[0][:2]]
        seen=set(todo)
        while todo:
            x,z=todo.pop()
            for p in ((x+1,z),(x-1,z),(x,z+1),(x,z-1)):
                if p in walk and p not in guests and p not in seen:
                    todo.append(p)
                    seen.add(p)
        assert all(p[:2] in seen for p in warps)
        x,z,_,direction=PEOPLE[key][0]
        dx,dz=(1,0) if direction=='RIGHT' else (0,1)
        assert grid[z+dz][x+dx]=='COUNTER' and (x+2*dx,z+2*dz) in seen
        for x,z in guests:
            if (x,z)==PEOPLE[key][0][:2]:continue
            assert any(p in seen for p in ((x-1,z),(x+1,z),(x,z-1),(x,z+1)))
        yield SimpleNamespace(name=NAMES[key],key='KINNOW_'+key,
                              symbol=symbol or 'KINNOW_MAIL_STORE',codes=codes,
                              cells=grid,w=w,h=h,events={'warp_event':warps})
