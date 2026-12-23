"""Pack three-bit body cues for the 251 original Stadium species and moves.

Use both local cartridges. Kanto moves 1-165 use the original Stadium
selectors. Stadium 2 supplies 166-251 and all Johto selectors. All effects
and body motion data are stored separately and reused across actions.
"""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from struct import pack_into
from stadium_models import action_rows, extra_action, gs_segment, read_rom, read_stadium2, move_table

ROOT = Path(__file__).resolve().parents[1]


def encode(first,second):
    counts = Counter()
    tally = Counter()
    out=bytearray(16+251*96)
    pack_into('>4sHHII',out,0,b'IWAC',251,251,len(out),96)
    for species in range(1,252):
        rom=first if species<=151 else second
        records,n=move_table(rom,species)
        source=[rec[0] for rec in records[:n]]
        if n==165:
            ext=gs_segment(second,0x1718000,species)
            source.extend(ext[165*20:251*20:20])
        assert len(source)==251
        primary,alternate,hit,faint=action_rows(rom,species)
        extra=extra_action(rom,species)
        assert primary[0] and alternate[0]
        keys={alternate[0]:2,primary[0]:1,0:3}
        if extra:keys[extra[0]]=4
        # Never invoke hit or collapse in place of an attack. The renderer
        # supplies an appropriate generic gesture if a clip was discarded.
        assert not ({hit[0],faint[0]}&set(keys)),species
        for i,clip in enumerate(source):
            code=keys.get(clip,0)
            group,index=divmod(i,42)
            at=16+(species-1)*96+16*group
            word=int.from_bytes(out[at:at+16],'little')
            out[at:at+16]=(word|(code<<(index*3))).to_bytes(16,'little')
            counts[code]+=1
            if species<=151 and i<165:tally[code]+=1
        for i,clip in enumerate(source):
            group,index=divmod(i,42)
            byte,bit=divmod(index*3,8)
            pos=16+(species-1)*96+16*group+byte
            code=((out[pos] | (out[pos+1]<<8 if bit>=6 else 0))>>bit)&7
            assert code==keys.get(clip,0)
    print(f"{sum(counts.values())} records, {counts}, {len(out):,} bytes, "
          f"including the first game's {tally}")
    return out


if __name__ == "__main__":
    parser=ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("second",type=Path)
    parser.add_argument("--check", action="store_true")
    args=parser.parse_args()
    table=encode(read_rom(args.rom),read_stadium2(args.second))
    path=ROOT/"filesystem/actions.bin"
    if args.check:
        assert path.read_bytes()==table, path
    else:
        path.write_bytes(table)
