"""Extract or replace one IWM1 v8 rig group through a one-slot v4 bank.

Use IslandWalker IDs. Selecting an alias also selects the primary rig and
every other color or partner sharing that rig. See docs/rig-bank.md.
"""
import argparse
from pathlib import Path
from struct import error as StructError, pack_into

if __package__:
    from .formats.monster_compact import _Bank, _Directory, _check, write_alias
    from .monster_motion import expand_bank, pack_bank
    from .formats.rig_batches import check_prefix
else:
    from formats.monster_compact import _Bank, _Directory, _check, write_alias
    from monster_motion import expand_bank, pack_bank
    from formats.rig_batches import check_prefix


def group(source, species):
    bank = _Directory(source, 8)
    _check(species in bank.ids, f"no rig for ID {species} in this bank")
    return bank, bank.ids[species][0]


def extract(source, species):
    """Decode only the selected rig. Keep the original lookup namespace."""
    bank, row = group(source, species)
    primary, colors, start, end, geometry, textures = bank.entries[row]
    single = bytearray(32 + 2 * bank.slots)
    pack_into('>4sHHII', single, 0, b'IWM1', 1, bank.slots, 32, 8)
    pack_into('>HHIII', single, 16, primary, colors, len(single), geometry, textures)
    for ident, color in bank.aliases[row].items():
        write_alias(single, 32 + ident * 2, 1, color)
    single.extend(source[start:end])
    rig = expand_bank(bytes(single))
    _Bank(rig).model(1)  # Also check pages, selectors and schedule bounds.
    return rig


def replace(source, species, rig):
    """Insert a single v4 bank. Re-encode only its mesh and motion."""
    bank, row = group(source, species)
    donor = _Bank(rig)
    _check(len(donor.entries) == 1, "expected exactly one replacement rig")
    primary, colors, start, end, _, _ = bank.entries[row]
    ident, ncolors, _, _, geometry, textures = donor.entries[1]
    _check(primary == ident and colors == ncolors and bank.slots == donor.slots
           and bank.aliases[row] == donor.aliases[1], "replacement changes rig group or palettes")
    model = donor.model(1)
    check_prefix(model.blob, 0, geometry)
    if extract(source, species) == rig:
        return source

    # Texture pointers are local to the expanded model. Keep every page,
    # including overlapping palette pairs and face directories, verbatim.
    block = pack_bank(rig)[donor.first:]
    delta = len(block) - (end - start)
    result = bytearray(source[:start])
    pack_into('>II', result, row * 16 + 8, geometry, textures)
    for i in range(row + 1, len(bank.entries) + 1):
        pack_into('>I', result, i * 16 + 4, bank.entries[i][2] + delta)
    result.extend(block)
    result.extend(source[end:])
    result = bytes(result)
    _check(extract(result, species) == rig, "replacement did not round trip")
    return result


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    commands = cli.add_subparsers(dest='command', required=True)
    for action in ('extract', 'replace'):
        sub = commands.add_parser(action)
        sub.add_argument('bank', type=Path, help='source v8 bank')
        sub.add_argument('species', type=int, help='IslandWalker ID or alias')
        if action == 'replace':
            sub.add_argument('rig', type=Path, help='one-slot v4 replacement')
        sub.add_argument('--output', type=Path, required=True, help='new file or --check reference')
        sub.add_argument('--check', action='store_true', help='compare without writing any files')
    args = cli.parse_args()
    try:
        source = args.bank.read_bytes()
        bank, row = group(source, args.species)
        ids = ', '.join(map(str, sorted(bank.aliases[row])))
        print(f'Primary ID {bank.entries[row][0]}, affected IDs {ids}')
        if args.command == 'extract':
            result = extract(source, args.species)
        else:
            result = replace(source, args.species, args.rig.read_bytes())
        if args.check:
            _check(args.output.read_bytes() == result, f"differs from {args.output}")
        else:
            args.output.parent.mkdir(parents=True, exist_ok=True)
            with args.output.open('xb') as output:
                output.write(result)
        print(f"{'Checked' if args.check else 'Wrote'} {args.output} ({len(result):,} bytes)")
    except (ValueError, OSError, StructError) as error:
        cli.error(str(error))


if __name__ == '__main__':
    main()
