"""Exercise every opcode and corrupt packet boundaries without disk fixtures."""
from pathlib import Path
from random import Random
from struct import pack
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools'))
from formats.texture_delta import decode, encode


def records():
    stream = bytearray()
    def test(code, size, expected=None):
        if expected is None:
            try:
                decode(code, size)
            except ValueError:
                pass
            else:
                raise AssertionError(('accepted invalid packet', size, code[:12]))
        else:
            assert decode(code, size) == expected
        stream.extend(pack('>3H', size, len(code), int(expected is not None)))
        stream.extend(code)
        if expected is not None:
            stream.extend(expected)
    for op in range(256):
        # Eight pixels seed the left, above and backreference cases.
        code = bytearray([8, 199])+bytearray(range(16))+bytes([op])
        if op < 128:
            n = 1
        elif op < 192:
            n = 2
        elif op < 208:
            n = op-191
            code.extend(b'\xff\x01'*n)
        elif op < 240:
            n = op-206
            code.append(3)
            if op == 239:
                code.append(255)
                n += 255
        elif op < 248:
            n = op-238
        elif op < 255:
            n = op-246
        else:
            code.extend(pack('>H', (31<<11)+6))
            n = 33
        pixels = max(32, (8+n+7)//8*8)
        code.extend(bytes(pixels-8-n))
        test(code, pixels*2, decode(code, pixels*2))
        test(code[:-1], pixels*2)
        test(code+b'\0', pixels*2)
    rng = Random(64)
    for w,h in [(1,32), (6,8), (8,8), (16,13), (32,16), (64,32), (32,64)]:
        for colors in (1, 5, 31, 512, 65536):
            raw = b''.join(pack('>H',rng.randrange(colors)) for _ in range(w*h))
            code = encode(raw, w)
            if len(code) > 2176:
                continue  # Incompressible pictures keep the original codec.
            test(code, len(raw), raw)
            for i in (0, 1, 2, 3, len(code)//2, len(code)-1):
                test(code[:i], len(raw))
    for w in (0, 3, 65):
        test(bytes([w])+bytes(32), 64)
    for size in (0,16,62,66,4112):
        test(bytes([8])+bytes(32), size)
    for tail in (b'\x60', b'\xc0\x01', b'\xef\x00', b'\xff\xff', b'\xf0', b'\xfe', b'\xff\xff\xff'):
        test(b'\x08'+tail,64)
    for tail in (b'\x80', b'\xd0\0', b'\xef\0\xff', b'\xf0', b'\xfe'):
        test(bytes([8])+bytes(31)+tail,64)
    test(bytes(2177), 4096)
    return stream


if __name__ == '__main__':
    subprocess.run([ROOT/'build/test_texture_delta'], input=records(), check=True)
