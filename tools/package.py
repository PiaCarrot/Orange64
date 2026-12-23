"""Assemble local playtest, model and music bundles from verified outputs."""
from pathlib import Path, PurePosixPath
from library import ARCHIVE, library
from posixpath import normpath
import re
from zipfile import ZipFile,ZIP_DEFLATED
from check_rom import check

ROOT=Path(__file__).resolve().parents[1]

def bundle(output,files,flatten=False):
    entries={}
    for item in files:
        path=Path(item)
        if path.is_absolute():
            name=path.relative_to(ROOT if ROOT in path.parents else ARCHIVE)
        else:
            name=path
            path=ROOT/name
            if not path.is_file():path=library(name)
        key=name.name if flatten else name.as_posix()
        if key in entries or not path.is_file():raise ValueError(f'Missing or duplicate input {path}')
        entries[key]=path
    entries=dict(sorted(entries.items()))
    dest=ROOT/output
    dest.parent.mkdir(exist_ok=True)
    staged=dest.with_suffix('.tmp')
    with ZipFile(staged,'w',compression=ZIP_DEFLATED,compresslevel=6) as archive:
        for entry,path in entries.items():
            archive.write(path,entry)
            if path.suffix=='.md':
                for target in re.findall(r'\]\(([^)]+)\)',path.read_text(encoding='utf8')):
                    if '://' in target or target.startswith('#'):continue
                    linked=normpath(str(PurePosixPath(entry).parent/target.split('#')[0]))
                    assert linked in entries,(entry,target)
    with ZipFile(staged) as archive:
        assert archive.testzip() is None and set(archive.namelist())==set(entries)
        for name,path in entries.items():
            assert archive.read(name)==path.read_bytes(),name
    staged.replace(dest)
    print(output,len(entries),'files verified,',f'{dest.stat().st_size:,}','bytes')

def main():
    check(ROOT/'IslandWalker64.z64')
    bundle('release/IslandWalker64-Playtest.zip',
           ['IslandWalker64.z64','release/Playtest.txt','Tiny3D-LICENSE.txt','Junkrunner64-LICENSE.md'],True)
    if library('models').is_dir():model_bundle()
    if library('music').is_dir():music_bundle()

def model_bundle():
    # Only editable GLBs and comparison shots. Keep original source archives
    # and the earlier Elaine test cartridge out of the model bundle.
    models=[*library('models').glob('*.glb'),*ROOT.glob('reference/Elaine/models/*.glb')]
    from people import entries
    for name,*_ in entries():
        for suffix in ('','-Far'):
            assert library('models')/(name.replace(' ','-')+suffix+'.glb') in models
    assert len(models)>=32
    bundle(library('models')/'IslandWalker-Models.zip',
           models+['models/README.md','reference/Elaine/README.md',
                   'reference/Elaine/preview/Shoulders.png','reference/Elaine/preview/Cast.png',
                   'reference/IslandHall/README.md',*library('reference/IslandHall').glob('*.png'),
                   'preview/Field/Landmarks/Ivy-Front.png','preview/Field/Landmarks/Ivy-Patio.png','preview/Field/Landmarks/Ivy-Overhead.png',
                   'preview/Field/Landmarks/Blimp-Hangar.png','preview/Field/Landmarks/Blimp-Terminal.png',
                   'preview/Story/Characters/Orange.png','preview/Story/Characters/Cast.png','preview/Story/Characters/Orange-Idles.png',
                   'preview/Story/Characters/Orange-Hair.png','preview/Story/Characters/Professor-Ivy.png','preview/Story/Characters/Mom-Orange.png',
                   'preview/Story/Characters/Mom-Purple.png','preview/Story/Characters/Dratini.png','preview/Field/Landmarks/Ivy-Pool.png',
                   'preview/Story/Cross.png','preview/Story/Prima-angle.png','preview/Story/Turn-03.png'])

def music_bundle():
    from music_index import music_index
    music_index(check=True)
    music=['music/README.md','music/Tracks.md','music/IslandWalker64.sf2','tests/README.md','tests/play.txt']
    from score_names import CUES
    for title,asm in CUES:
        music += [f'music/{title}.mid',f'music/{title}.wav',
                  f'music/Source/{title}.mid',f'music/Source/{asm}.asm']
        if (library('preview')/f'Music/Original/{title}-N64.wav').exists():
            music.append(f'preview/Music/Original/{title}-N64.wav')
    for f in ('Audition.mid','Audition.wav','Index.csv','Listening-guide.csv',
              'Stadium-83.sf2','Stadium-samples.zip'):
        music.append('music/Stadium/'+f)
    bundle(library('music')/'IslandWalker-Music.zip',music)

if __name__=='__main__':main()
