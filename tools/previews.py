"""Regenerate a single offline viewer. Only the selected recording is opened."""
from argparse import ArgumentParser
import json
from pathlib import Path
from library import library
from audio.score_names import TRACKS
import re

ROOT=Path(__file__).resolve().parents[1]
PREV=library('preview')
# Paths first, so copying individual clips to another folder still works.
HIGHLIGHTS=[
    ('From Mikan to Pinkan','Pinkan/Island-Tour.mp4'),
    ('Diving with partner Lapras','Field/Dive.mp4'),
    ('Soaring to Canopy Grove','Field/Soaring.mp4'),
    ('Flying Pikachu under falling stars','Field/Fly-Balloons.mp4'),
    ('Surfing with partner Lapras','Field/Surf-Lapras.mp4'),
    ('Gholdengo and the coin board','Field/Surf-Gholdengo.mp4'),
    ('Doduo runs through the sky','Field/Fly-Doduo.mp4'),
    ('Hang gliding with Wingull','Field/Fly-Wingull.mp4'),
    ('Pidgey and the hand strap','Field/Fly-Pidgey.mp4'),
    ('Balloons with partner Eevee','Field/Fly-Eevee.mp4'),
    ('Hangar Cove and its Sky Orange','Field/Hangar-Cove.mp4'),
    ('Underwater with Squirtle','Field/Dive-Squirtle.mp4'),
    ('Soaring – Fly','Music/Soaring-N64.wav'),
    ('Dive – Underwater','Music/Dive-N64.wav'),
    ('Route 49 North to Tangelo on foot','Field/Tangelo-Reach.mp4'),
    ('Route 49 North to Route 51 on Lapras','Field/Route51-Lapras.mp4'),
    ('Expansion Pak draw distance','Field/Distance.png'),
    ('Cross in Tangelo Jungle','Story/Tangelo-Jungle.mp4'),
    ('VS Cross','Story/Cross-VS.mp4'),
    ('Trainer sight lines','Field/Trainer-Sight.mp4'),
    ('Bridge to Mikan Gym','Field/Mikan-Bridge.mp4'),
    ('Inside the bathhouse','Field/Bathhouse.png'),
    ('The bamboo path','Field/Bamboo.mp4'),
    ('VS Cissy','Story/Cissy-VS.mp4'),
    ('The Coral-Eye Badge','Story/Coral-Eye.mp4'),
    ('Falling stars in battle','Battles/Falling-Stars.mp4'),
    ('Valencia through Mikan','Field/Through-Mikan.mp4'),
    ('Digging up a blue conch','Field/Blue-Conch.mp4'),
    ('Blue conch','Field/Blue-Conch.png'),
    ('From the title screen to the buried conch','Field/Conch-Walk.mp4'),
    ('Falling Stars','Field/Time/Falling-Stars.mp4'),
    ('Battle camera','Battles/Battle-Camera.mp4'),
    ('Move selection','Battles/Move-Selection.png'),
    ('Double battle','Battles/Double-Battle.png'),
    ('Custom models','Battles/Custom-Models.mp4'),
    ('Wind moves','Battles/Wind.mp4'),
    ('Hurricane','Battles/Hurricane.mp4'),
    ('Claws and fangs','Battles/Claws-and-Fangs.mp4'),
    ('Guard effects in doubles','Battles/Guards.png'),
    ('Mega texture changes','Battles/Mega/Textures.png'),
    ('Shiny Mega texture changes','Battles/Mega/Textures-Shiny.png'),
    ('Mega Charizard X','Battles/Mega-Charizard-X.mp4'),
    ('Mega Charizard Y','Battles/Mega-Charizard-Y.mp4'),
    ('Mega Evolution in doubles','Battles/Mega-Charizard-X-Doubles.mp4'),
    ('Parental Bond','Battles/Parental-Bond.mp4'),
    ('Alolan Exeggutor','Battles/Alolan-Exeggutor.png'),
    ('Rotom appliances','Battles/Rotom.png'),
    ('Critical capture','Battles/Capture/Critical-Capture.mp4'),
    ('Safari battle','Battles/Safari.mp4'),
    ('Cross on the beach','Story/Cross.mp4'),
    ('Prima on Route 49','Story/Prima.mp4'),
    ('Opening','Story/Opening.mp4'),
    ('Valencia on foot','Field/Movement.mp4'),
    ('Seven times of day','Field/Time/Island-Time.mp4'),
    ('Save and continue','Saves/Story-Save.mp4'),
]


def inventory():
    titles={path:title for title,path in HIGHLIGHTS}
    order={path:n for n,(_,path) in enumerate(HIGHLIGHTS)}
    titles.update({'Field/Dive-Moonlight.mp4':'After dark with Finneon',
                   'Field/Beach-Landing.mp4':'Stepping ashore from Lapras',
                   'Music/Orange-Gym-Compare.wav':'Orange Gym – arrangement comparison',
                   'Music/Route-49-Night-Compare.wav':'Route 49 at night – arrangement comparison',
                   'Music/Arranged/Orange-Gym-Ensemble.wav':'Orange Gym',
                   'Music/Arranged/Route-49-Night-Ensemble.wav':'Route 49 at night'})
    items=[]
    for file in PREV.rglob('*'):
        if file.suffix.lower() not in ('.png','.wav','.mp4'):continue
        rel=file.relative_to(PREV).as_posix()
        group=rel.split('/')[0]
        if group=='Pinkan' and rel in titles:group='Field'
        if group not in ('Battles','Story','Field','Music','Saves'):continue
        if group=='Music' and rel not in titles:continue
        if rel in ('Battles/Move-Reel.mp4','Battles/Mega-Doubles.mp4','Battles/Island-Moves.mp4'):continue
        if re.search(r'/(Forms|Mega)/\d+-(regular|shiny|pair)\.png$',rel):continue
        name=titles.get(rel,re.sub(r'[-_]+',' ',file.stem))
        items.append([name,rel,group])
    items.sort(key=lambda row:(order.get(row[1],999),not row[1].endswith('.mp4'),row[0]))
    picks=[path for _,path in HIGHLIGHTS if (PREV/path).is_file()]
    assert set(picks)<=set(row[1] for row in items)
    covers={'Pinkan/Island-Tour.mp4':'Pinkan/Dock.png'}
    return dict(items=items,picks=picks,posters={clip:still for clip,still in covers.items()
                                               if clip in picks and (PREV/still).is_file()})


def build():
    data=json.dumps(inventory(),ensure_ascii=False,separators=(',',':')).replace('</','<\\/')
    page=(ROOT/'tools/previews.html').read_text(encoding='utf8').replace('/*MEDIA*/',data)
    page=page.replace('/*TRACK_COUNT*/',str(len(TRACKS)))
    gallery='<a href="Pinkan/index.html">Pinkan gallery ↗</a>'
    page=page.replace('/*PINKAN*/',gallery if (PREV/'Pinkan/index.html').is_file() else '')
    for ref in re.findall(r'(?:href|src)="([^"]+)"',page):
        if ref and not ref.startswith('#'):assert (PREV/ref).is_file(),ref
    return page.encode('utf8')


if __name__=='__main__':
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('--check',action='store_true')
    path=PREV/'index.html'
    page=build()
    if parser.parse_args().check:assert path.read_bytes()==page,'Run tools/previews.py'
    else:path.write_bytes(page)
    print(f'{len(inventory()["items"])} media files, {len(page):,} bytes in the offline guide.')
