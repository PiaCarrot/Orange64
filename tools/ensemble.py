"""Build editor and cartridge MIDIs plus the compact SF2 for audioconv64.

Everything goes in the isolated output directory. See docs/music-ensemble.md
for stage, conversion, and Music Room capture commands.
"""
from argparse import ArgumentParser
import hashlib
from pathlib import Path
from library import library
from shutil import copyfile

from ensemble_scores import ARRANGEMENTS, ROOT, TRACKS, prepare
from score_names import GBC_TRACKS
from ensemble_bank import build_bank
from ensemble_index import write
from cart_audio import compact_bank

SOURCE_SHA256 = '4738d3206e4a71f97856c65ed85fcac6f3bb4b2713e4d487a630dc2227310e13'


def main():
    home = Path.home() / 'Downloads'
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('--source', type=Path, default=library('music'))
    cli.add_argument('--ensemble-source', type=Path,
                     help='Prearranged full bank. Defaults to music/Source/Ensemble.sf2')
    cli.add_argument('--colo', type=Path, help='Revoice using the supplied Colosseum SF2s')
    cli.add_argument('--stadium2', type=Path, help='Revoice using the supplied Stadium 2 ZIP or Z64')
    cli.add_argument('--out', type=Path, default=ROOT/'build'/'islesound'/'ensemble')
    cli.add_argument('--scores-only', action='store_true')
    args = cli.parse_args()
    if args.ensemble_source and (args.colo or args.stadium2):
        cli.error('Choose a saved bank or supply original instruments')
    assert args.out.resolve() not in (args.source.resolve(), (ROOT/'filesystem').resolve())
    scores = prepare(args.out, args.source)
    if not args.scores_only:
        # The two ride arrangements use only the patches and sample lengths
        # already needed by the GBC catalogue. Keep that bank reproducible.
        bank_scores = [path for path in scores if path.stem in GBC_TRACKS]
        if args.colo or args.stadium2:
            colo = args.colo or home/'Colosseum_Soundfont_v1.0.rar'
            s2 = args.stadium2 or home/'Pokemon Stadium 2 (USA).zip'
            bank = build_bank(args.source/'IslandWalker64.sf2', colo, s2, bank_scores, args.out)
        else:
            src = args.ensemble_source or args.source/'Source'/'Ensemble.sf2'
            if not args.ensemble_source and hashlib.sha256(src.read_bytes()).hexdigest() != SOURCE_SHA256:
                cli.error('Unexpected archived Ensemble.sf2. Use --ensemble-source to audition a new bank')
            full = args.out/'Ensemble.sf2'
            if full.resolve() != src.resolve():
                copyfile(src, full)
            bank = args.out/'IslandWalker64.sf2'
            compact_bank(full, bank, bank_scores)
        write(args.out)
        print(bank.name, bank.stat().st_size, 'bytes', hashlib.sha256(bank.read_bytes()).hexdigest())
    print(len(ARRANGEMENTS), 'arrangements,', len(TRACKS), 'cartridge scores,',
          sum(s.stat().st_size for s in scores), 'bytes')


if __name__ == '__main__':
    main()
