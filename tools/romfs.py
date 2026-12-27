"""Build DragonFS from explicit Makefile inputs, including generated banks."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory

if __package__:
    from .qa_temp import ROOT, scratch, scratch_env
else:
    from qa_temp import ROOT, scratch, scratch_env


def build(mkdfs, target, inputs):
    target.parent.mkdir(parents=True, exist_ok=True)
    # The SDK walks a whole directory. Stage only listed inputs, leaving
    # authoring files, unpacked scores and local previews outside the ROM.
    # An explicit export to another volume needs same-volume staging for replace().
    stage = (scratch("dragonfs-") if target.parent.absolute() == ROOT / "build"
             else TemporaryDirectory(prefix="dragonfs-", dir=target.parent))
    with stage as temp:
        root = Path(temp) / 'files'
        root.mkdir()
        for source in inputs:
            dest = root / source.name
            if dest.exists():
                raise ValueError(f'Duplicate cartridge file {dest.name}')
            if not source.is_file():
                raise FileNotFoundError(source)
            if source.name == 'party.ci4':
                from field_packets import stamps
                from interface.icon_verify import verify
                verify(stamps(source.read_bytes(), expand=True))
            try:
                os.link(source, dest)
            except OSError:
                # DrvFS and external volumes may not support hard links.
                shutil.copyfile(source, dest)
        output = Path(temp) / target.name
        subprocess.run([mkdfs, output, root], env=scratch_env(temp),
                       stdout=subprocess.DEVNULL, check=True)
        output.replace(target)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('mkdfs')
    parser.add_argument('target', type=Path)
    parser.add_argument('inputs', type=Path, nargs='+')
    args = parser.parse_args()
    build(args.mkdfs, args.target, args.inputs)
