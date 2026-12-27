"""Run a tiny cartridge in a private, in-memory 64 or 128 MiB image.

Each address has a unique witness so mirroring the lower 64 MiB fails.
The only DFS copy is near the end, with a normal TOC-based lookup.
"""
from pathlib import Path
from struct import pack_into, unpack_from
import argparse

MIB = 1 << 20
ROM = Path("CartWindow.z64")


def specimen(size, program_path=ROM):
    assert size in (64, 128)
    program = program_path.read_bytes()
    assert len(program) < 2*MIB and program[32:52].rstrip(b" \0") == b"IW Address QA"
    image = bytearray(size*MIB)
    image[:len(program)] = program
    toc = program.index(b"TOC0", 4096, 16384)
    stride, count = unpack_from(">HH", program, toc+12)
    assert stride == 64
    dfs = (size-1)*MIB
    for i in range(count):
        entry = toc+16+i*stride
        at, n, label = unpack_from(">II56s", program, entry)
        if label.rstrip(b"\0") == b"window.dfs":
            assert 0 < n < MIB-16 and at+n <= len(program)
            image[dfs:dfs+n] = program[at:at+n]
            image[at:at+n] = bytes(n)
            pack_into(">I", image, entry, dfs)
            break
    else:
        raise ValueError("Missing diagnostic filesystem")
    stamp = image.index(b"IslandWalker64QA", dfs)
    pack_into(">I", image, 2*MIB, size)
    offsets = [3*MIB, 64*MIB-16]
    if size == 128:
        offsets.extend([64*MIB, 72*MIB, 96*MIB, 128*MIB-16])
    for i, p in enumerate(offsets):
        pack_into(">4I", image, p, p, p ^ 0xffffffff, 0x891abeef, i)
    return image, stamp, offsets


def run(size):
    import n64
    image, stamp, offsets = specimen(size)
    n64.start(ROM, image=image)
    last = None
    try:
        for _ in range(240):
            frame = n64.advance(set())
            if not frame:
                continue
            data, _, height, pitch = frame
            if height < 56 or pitch < 8*276:
                continue
            def word(row):
                return sum((data[(12+row*10)*pitch+8*(27+i*8)+2] > 127) << i for i in range(32))
            if word(0) != 0xa62c:
                continue
            last = [word(j) for j in range(1, 5)]
            seen, mask, address, error = last
            if error == 1:
                continue
            missing = [hex(p) for i,p in enumerate(offsets) if not mask & (1 << i)]
            if seen != size or missing or address != 0x10000000+stamp or error:
                raise RuntimeError(f"{size} MiB signature {seen}, missed {missing}, "
                                   f"DragonFS {address:#x} expected {0x10000000+stamp:#x}, error {error}")
            print(f"{size} MiB passed {len(offsets)} reads through {offsets[-1]+15:#010x}, "
                  f"DragonFS file at {stamp:#010x}")
            return
        raise RuntimeError(f"{size} MiB cartridge did not finish, last result {last}")
    finally:
        n64.finish()


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("size", type=int, choices=(64, 128))
    cli.add_argument("--export", type=Path, help="save a test image for an external emulator")
    cli.add_argument("--rmg", action="store_true", help="use the RMG diagnostic for export")
    args = cli.parse_args()
    if args.export:
        if args.export.suffix.lower() != ".z64":
            cli.error("choose an unused .z64 file")
        image, _, _ = specimen(args.size, Path("CartWindowRMG.z64") if args.rmg else ROM)
        with args.export.open("xb") as output:
            output.write(image)
        print(f"Test image written to {args.export}")
    elif args.rmg:
        cli.error("--rmg needs --export")
    else:
        run(args.size)
