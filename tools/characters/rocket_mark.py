"""The supplied Rocket insignia, in the reference's 1270 by 1216 bounds."""
from math import sqrt
from struct import pack

STEM = 376 / 1270


def edges(v):
    """After the straight stem, return the start and end of the red span."""
    y = v * 1216
    hole = 376
    if 330 <= y < 529:
        hole = 750 + sqrt(99.5**2 - (y-429.5)**2)
    elif y >= 873:
        hole = 684 + (y-873) * 182/343
    # The top and bottom of the bowl meet the stem horizontally.
    right = 890 + 368*sqrt(max(0, 1-((y-436.5)/436.5)**2))
    if y > 750:
        right = max(right, 1270 - (1216-y)*210/406)
    return hole / 1270, right / 1270


def scanlines():
    # Two 8.8 endpoints per scanline. The logo still fits in one card.
    data = bytearray()
    for y in range(160):
        left, right = edges((y+.5)/160)
        assert STEM <= left < right <= 1
        data.extend(pack('>HH', round(left*168*256), round(right*168*256)))
    return data.ljust(800, b'\0')
