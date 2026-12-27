"""Assemble local playtest, model and music bundles from verified outputs."""
from pathlib import Path, PurePosixPath
from library import ARCHIVE, library
from posixpath import normpath
import argparse
import re
from zipfile import ZipFile,ZIP_DEFLATED
from check_rom import check

ROOT=Path(__file__).resolve().parents[1]

def local_target(entry, target):
    if '://' in target or target.startswith('#'):
        return None
    return normpath(str(PurePosixPath(entry).parent/target.split('#')[0]))

def standalone_notes(entry, text, entries):
    """Keep the text of links to the rest of the library in a standalone ZIP."""
    def link(match):
        target=local_target(entry, match[2])
        return match[0] if target is None or target in entries else match[1]
    return re.sub(r'\[([^\]\n]+)\]\(([^)]+)\)', link, text).encode('utf8')

def bundle(output,files,flatten=False,*,notes=()):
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
    # The gallery and checkout guides live outside a portable music bundle.
    # Adapt only its two general readmes. Every track link must still resolve.
    documents={name:standalone_notes(name,entries[name].read_text(encoding='utf8'),entries)
               for name in notes}
    for entry,path in entries.items():
        if path.suffix!='.md':continue
        text=documents[entry].decode('utf8') if entry in documents else path.read_text(encoding='utf8')
        for target in re.findall(r'\]\(([^)]+)\)',text):
            linked=local_target(entry,target)
            assert linked is None or linked in entries,(entry,target)
    dest=ROOT/output
    dest.parent.mkdir(exist_ok=True)
    staged=dest.with_suffix('.tmp')
    with ZipFile(staged,'w',compression=ZIP_DEFLATED,compresslevel=6) as archive:
        for entry,path in entries.items():
            if entry in documents:
                archive.writestr(entry,documents[entry])
            else:
                archive.write(path,entry)
    with ZipFile(staged) as archive:
        assert archive.testzip() is None and set(archive.namelist())==set(entries)
        for name,path in entries.items():
            expected=documents[name] if name in documents else path.read_bytes()
            assert archive.read(name)==expected,name
    staged.replace(dest)
    print(output,len(entries),'files verified,',f'{dest.stat().st_size:,}','bytes')

def build_rmg_bundle():
    """Package the compatibility build independently of the console ROM."""
    rom = ROOT / "IslandWalker64-RMG.z64"
    check(rom)
    bundle("release/IslandWalker64-RMG.zip",
           [rom, "release/RMG.txt", "release/Playtest.txt",
            "Tiny3D-LICENSE.txt", "Junkrunner64-LICENSE.md"], True)

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    scope = parser.add_mutually_exclusive_group()
    scope.add_argument("--playtest", action="store_true",
                       help="only package the standard cartridge and playtest notes")
    scope.add_argument("--rmg", action="store_true",
                        help="only package the RMG build and setup notes")
    scope.add_argument("--models", action="store_true", help="only package the optional model exports")
    scope.add_argument("--music", action="store_true", help="only package the classic music library")
    args = parser.parse_args()
    if args.rmg:
        build_rmg_bundle()
        return
    if args.models:
        return model_bundle()
    if args.music:
        return music_bundle()
    check(ROOT/'IslandWalker64.z64')
    bundle('release/IslandWalker64-Playtest.zip',
           ['IslandWalker64.z64','release/Playtest.txt','Tiny3D-LICENSE.txt','Junkrunner64-LICENSE.md'],True)
    if args.playtest:
        return
    if library('models').is_dir():model_bundle()
    if library('music').is_dir():music_bundle()

def model_bundle():
    # Only editable GLBs and comparison shots. Keep original source archives
    # and the earlier Elaine test cartridge out of the model bundle.
    models=[*library('models').glob('*.glb'),*library('reference/Elaine/models').glob('*.glb')]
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
    from music_index import CLASSIC_CUES, music_index
    music_index(check=True)
    music=['music/README.md','music/Tracks.md','music/IslandWalker64.sf2','tests/README.md','tests/play.txt']
    for title,asm in CLASSIC_CUES:
        music += [f'music/{title}.mid',f'music/{title}.wav',
                  f'music/Source/{title}.mid',f'music/Source/{asm}.asm']
        if (library('preview')/f'Music/Original/{title}-N64.wav').exists():
            music.append(f'preview/Music/Original/{title}-N64.wav')
    for f in ('Audition.mid','Audition.wav','Index.csv','Listening-guide.csv',
              'Stadium-83.sf2','Stadium-samples.zip'):
        music.append('music/Stadium/'+f)
    bundle(library('music')/'IslandWalker-Music.zip',music,
           notes=('music/README.md','tests/README.md'))

if __name__=='__main__':main()
