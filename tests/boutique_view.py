"""Replay the standalone shop on ParaLLEl. No campaign save is loaded.

Run make -f tests/boutique.mk boutique-check, then python3 tests/boutique_view.py.
IW_ROM overrides the cartridge path. IW_REPLAY_DIR optionally saves native frames.
"""
import ctypes
import os
from pathlib import Path

import n64
from cart_restart import install_flash, size
from record import save_picture


def run():
    out = Path(os.environ['IW_REPLAY_DIR']) if os.getenv('IW_REPLAY_DIR') else None
    if out:
        out.mkdir(parents=True, exist_ok=True)
    n64.start(os.getenv('IW_ROM', 'Boutique.z64'))

    def hold(count, *keys):
        for _ in range(count):
            frame = n64.advance(set(keys))
        return frame

    def shot(name, count=8):
        frame = hold(count)
        assert frame and frame[1:3] == (640, 240), name
        if out:
            save_picture(out/(name + '.png'), frame)
        return frame

    def tap(button):
        hold(5, button)
        hold(6)

    def crop(frame, x, y, w, h):
        data, _, _, pitch = frame
        return b''.join(data[i*pitch+8*x:i*pitch+8*(x+w)] for i in range(y, y+h))

    def wallet(frame):
        # Read only the visible money panel, never the emulator's RAM.
        return crop(frame, 226, 9, 76, 15)

    try:
        flash = install_flash()
        initial = ctypes.string_at(flash, size)
        first = shot('01-shop', 130)
        cash = wallet(first)
        tap(3)
        full = shot('02-look')
        tap(11)
        turned = shot('03-turn')
        assert crop(full, 134, 65, 55, 109) != crop(turned, 134, 65, 55, 109)
        tap(1)
        tap(0)
        offer = shot('04-buy')
        assert wallet(offer) == cash
        tap(1)
        assert crop(hold(8), 14, 46, 150, 150) == crop(first, 14, 46, 150, 150)
        tap(0)
        tap(0)
        bought = shot('05-wear')
        paid = wallet(bought)
        assert paid != cash
        tap(0)
        tap(12)
        wardrobe = shot('06-closet')
        assert wallet(wardrobe) == paid
        tap(0)
        assert wallet(hold(8)) == paid
        tap(12)
        rows = set()
        for i, name in enumerate(('santa', 'indigo', 'rocket', 'rocketwhite',
                                  'lagoon', 'blossom', 'citrus', 'midnight', 'classic'), 7):
            tap(5)
            frame = shot(f'{i:02d}-{name}')
            assert wallet(frame) == paid
            rows.add(crop(frame, 14, 68, 150, 138))
        assert len(rows) == 9
        tap(1)
        assert wallet(shot('16-exit')) == paid
        tap(12)
        assert wallet(hold(8)) == cash
        tap(0)
        tap(5)
        shot('17-santa-front')
        tap(3)
        shot('18-santa-large')
        tap(0)
        tap(0)
        tap(1)
        tap(5)
        tap(5)
        before = wallet(hold(8))
        tap(0)
        short = shot('19-funds')
        assert before != cash and wallet(short) == before
        tap(1)
        tap(12)
        assert wallet(shot('20-wardrobe')) == before
        tap(4)
        tap(0)
        assert wallet(shot('21-classic')) == before
        tap(1)
        assert wallet(shot('22-outside')) == before
        # Check each Rocket wrap all the way around the knot, including
        # the views where the ends overlap Orange's moving ponytail.
        tap(0)
        for _ in range(3):
            tap(5)
        tap(3)
        for outfit in ('black', 'white'):
            if outfit == 'white':
                tap(5)
            angles = set()
            for angle in range(12):
                frame = shot(f'rocket-{outfit}-{angle*30:03d}', 14)
                assert wallet(frame) == before
                angles.add(crop(frame, 130, 49, 60, 44))
                tap(11)
            assert len(angles) == 12
        tap(1)  # back to the rack
        tap(1)  # leave in Classic
        # Wear each uniform in the normal standing pose. Then switch
        # straight back to the original cap, expression and cloth pages.
        def tint(frame, x, y):
            # A small region tolerates a bob or blink between renders.
            pixel = crop(frame, x, y, 6, 6)
            return tuple(sum(pixel[i::8])//36 for i in (2, 1, 0))

        for offset, label in ((3, 'black'), (4, 'white')):
            tap(12)
            tap(0)
            for _ in range(offset):
                tap(5)
            assert wallet(hold(8)) == cash
            tap(0)
            tap(0)
            tap(0)
            tap(1)
            worn = shot('wear-' + label)
            assert wallet(worn) != cash
            coat, boot = tint(worn, 147, 109), tint(worn, 148, 184)
            if label == 'black':
                assert max(coat) < 125 and min(boot) > 160
            else:
                assert min(coat) > 140 and max(boot) < 110
            tap(0)
            tap(4)
            tap(0)
            tap(1)
            classic = shot('classic-after-' + label)
            assert wallet(classic) == wallet(worn)
            for x, y in ((151, 53), (147, 109)):  # Orange's cap and blouse
                red, green, blue = tint(classic, x, y)
                assert red > 175 and red > green + 45 and green > blue + 25
            red, green, blue = tint(classic, 149, 154)
            assert red > green > blue + 35  # tan shorts
        assert ctypes.string_at(flash, size) == initial
        print('Verified ten shop rows, rotation, purchases, low funds and both Rocket-to-Classic changes. FlashRAM unchanged.')
    finally:
        n64.finish()


if __name__ == '__main__':
    run()
