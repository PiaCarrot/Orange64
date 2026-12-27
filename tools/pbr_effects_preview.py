"""Inspect the packed PFX1 bank without the game archives.

Write a single offline HTML contact sheet. Browser Find searches names, move
numbers and texture IDs. Flipbooks play in original frame order at a common
illustrative speed. Only the first tint is shown.
"""
from argparse import ArgumentParser
from base64 import b64encode
from html import escape
from io import BytesIO
import json
from pathlib import Path
from struct import unpack_from

from PIL import Image
from library import library, preview_root

ROOT = Path(__file__).resolve().parents[1] / 'build/pbrfx'


def sheet(bank, at, w, h, frames, rgba):
    """Preserve each individual layer as a mask or an RGBA5551 strip."""
    count = frames*w*h
    pixels = bytearray()
    if rgba:
        for i in range(at, at+2*count, 2):
            word = unpack_from('>H', bank, i)[0]
            for shift in (11,6,1):
                x = (word>>shift)&31
                pixels.append((x<<3)|(x>>2))
            pixels.append(255 if word&1 else 0)
        pic = Image.frombytes('RGBA',(w,h*frames),bytes(pixels))
    else:
        for value in bank[at:at+count//2]:
            pixels.extend([(value>>4)*17,(value&15)*17])
        pic = Image.new('LA',(w,h*frames),(255,255))
        pic.putalpha(Image.frombytes('L',pic.size,bytes(pixels)))
    raw = BytesIO()
    pic.save(raw,format='PNG')
    return 'url(data:image/png;base64,'+b64encode(raw.getvalue()).decode('ascii')+')'


CSS = """
*{box-sizing:border-box}
body{margin:0 auto;max-width:1060px;padding:32px 20px 80px;color:#ecf0f2;
 background:#101c26;font:15px/1.5 system-ui,sans-serif;font-variant-numeric:tabular-nums}
h1,h2,p{margin:0}h1{font-size:1.8em}h2{font-size:1.12em;line-height:1.2;margin:4px 0 8px}
header{padding:18px 0 30px}header p{max-width:680px;color:#bfd5df}
section{padding:17px 0;border-top:1px solid #34505c;display:flex;flex-wrap:wrap;gap:8px}
section:target{background:#193648}a{color:#71e6c1;text-decoration:none}
aside{min-width:252px;flex:1;padding:0 6px}
footer,small{display:block;color:#a9bcc9;font-size:12px}
figure{text-align:center;margin:0;background:#162732;padding:5px 8px;width:108px;border-radius:6px}
figcaption{color:#b6cbd7;font-size:11px}
b{color:#f4e8b9;font:14px monospace}
div{margin:auto;width:84px;height:80px;display:grid;place-items:center}
i{background-image:var(--sheet);background-position:0 0;background-size:100% var(--height);background-repeat:no-repeat;
 animation:flip var(--time) steps(var(--frames)) infinite;image-rendering:auto}
i.mask{background:var(--tint);mask-image:var(--sheet);mask-position:0 0;mask-repeat:no-repeat;mask-size:100% var(--height)}
@keyframes flip{to{background-position:0 var(--last);mask-position:0 var(--last)}}
@media(prefers-reduced-motion:reduce){i{animation:none}}
"""


def catalog(source, only=()):
    bank = (source / 'pbrfx.bin').read_bytes()
    report = json.loads((source / 'effects.json').read_text())
    magic, count, stride, base, size = unpack_from('>4sHHII',bank)
    if magic!=b'PFX1' or stride!=16 or size!=len(bank) or size!=report['summary']['packed_bytes']:
        raise ValueError('Invalid or mismatched PFX1 bank and report')
    codes = {}
    cards = []
    for meta in sorted(report['moves'],key=lambda m:m['island']):
        iw = meta['island']
        if not iw or only and iw not in only:
            continue
        assert iw<count
        pos, num, family, n, cam, dmg, role, flags, launch, cut, delay, hold = unpack_from(
            '>IH10B',bank,16+16*iw)
        assert num==meta['move'] and n==len(meta['selected'])
        cameras = report['summary']['camera_names']
        hints = ' · '.join(cameras[j] for j in (cam,dmg) if j)
        title = escape(meta['name'].replace('_',' ').title())
        body = f'<section id="m{iw}"><aside><a href="#m{iw}">IW {iw} · PBR {num}</a><h2>{title}</h2>'
        body += f'<small>{escape(meta["family"].title())} · {escape(hints) or "Script camera"}</small>'
        if family==1 and flags&1:
            body += f'<small>Align {launch} · Cut {cut} · Hit +{delay} ticks</small>'
        if not n:
            body += '<small>Use the existing IslandWalker presentation.</small>'
        body += '</aside>'
        for i in range(n):
            page,w,h,frames,fmt,rgb,final,key,t0,t1 = unpack_from('>HBBBB3s3sHBB',bank,pos+i*16)
            assert key==meta['selected'][i][2] and base<=16*page<size
            if key not in codes:
                url = sheet(bank,16*page,w,h,frames,fmt&1)
                codes[key] = f'.k{key}'+'{--sheet:'+url+'}'
            side = ('Layer','Launch','Hit')[(fmt>>2)&3]
            w0,h0 = round(76*w/max(w,h)),round(76*h/max(w,h))
            anim = f'--time:{frames/15:.3f}s;--frames:{frames};--last:{-frames*h0}px'
            if frames==1:
                anim = 'animation:none'
            klass = '' if fmt&1 else 'mask'
            label = 'RGBA' if fmt&1 else '#'+rgb.hex()
            tooltip = f'PBR file entry {meta["selected"][i][0]} · Slot {meta["selected"][i][1]}'
            tooltip += f' · Final tint #{final.hex()} · {w}×{h} · {frames} frames'
            body += f'<figure title="{tooltip}"><div><i class="k{key} {klass}" '
            body += f'style="width:{w0}px;height:{h0}px;--height:{h0*frames}px;--tint:#{rgb.hex()};{anim}"></i></div>'
            body += f'<figcaption><b>#{key}</b> {side}<br>{label} · {frames}f</figcaption></figure>'
        cards.append(body+'</section>')
    if not only and len(codes)!=report['summary']['packed_groups']:
        raise ValueError('Missing packed layers')
    if not cards:
        raise ValueError('No Battle Revolution match for those IslandWalker move IDs')
    return ('<!doctype html><html lang="en"><meta charset="utf-8">'
            '<meta name="viewport" content="width=device-width,initial-scale=1">'
            '<title>IslandWalker64 · Battle layers</title><style>'+CSS+'\n'.join(codes.values())+
            '</style><header><h1>IslandWalker64 · Battle layers</h1>'
            f'<p>{len(cards)} move entries · {len(codes)} shared image groups · {size:,} bytes on cartridge</p>'
            '<p>Find a move by name or IW number. Hover for source and tint details. '
            'Timings use 30 Hz ticks. Flipbooks here run at a common 15 Hz for inspection.</p>'
            '</header>'+'\n'.join(cards)+'</html>')


def main():
    cli=ArgumentParser(description=__doc__)
    report = ROOT/'report'
    cli.add_argument('--source',type=Path,default=report if report.is_dir() else library('build/pbrfx/report'))
    cli.add_argument('--out',type=Path,default=preview_root()/'pbrfx/Battle-layers.html')
    cli.add_argument('--moves',type=int,nargs='+')
    args=cli.parse_args()
    page=catalog(args.source,args.moves)
    args.out.parent.mkdir(exist_ok=True,parents=True)
    args.out.write_bytes(page.encode('utf8'))
    print(args.out)


if __name__=='__main__':
    main()
