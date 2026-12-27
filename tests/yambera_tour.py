"""Exercise standalone Yambera with controller input on the playable cartridge.

Use the same build environment as tests/cinema.py. The matching ELF lets
this test observe the player and quest, with no writes to emulated RAM.
"""
import argparse
import ctypes as ct
import os
import re
from pathlib import Path
import subprocess
import struct

from cinema import Film
from record import n64, save_picture


# Read named boundaries alongside the same ELF. A longer resident
# conversation earlier in the table can shift every subsequent page ID.
source = (Path(__file__).resolve().parents[1]/'src/yambera_events.inc').read_text('utf-8')
PAGE = {name: int(i) for name, i in re.findall(r'\bYT_(\w+)=(\d+),', source)}
FLAGS = {name: 1 << int(i) for name, i in re.findall(r'\bYF_(\w+)=(\d+),', source)}


def pages(start, end):
    return list(range(PAGE[start], PAGE[end]))


class Visit(Film):
    floats = ('x', 'z', 'age', 'contact', 'fly', 'event.fade', 'event.elapsed')
    numbers = ('page', 'room', 'look', 'talking', 'shakes', 'trip', 'cleared',
               'event.active', 'event.scene', 'event.mover', 'event.quiet', 'event.flags')
    members = {k.replace('.', '_'): 'yambera.' + k for k in floats + numbers}
    members.update({'mode': 'mode', 'attract': 'yambera.bag.tmhm[44]'})

    def __call__(self, name):
        fmt = 'f' if name.replace('event_', 'event.') in self.floats else (
            'I' if name in ('event_flags', 'mode') else 'B')
        addr = self.base + self.offsets[name]
        raw = ct.string_at(self.memory + (addr ^ (4-struct.calcsize(fmt))), struct.calcsize(fmt))
        return struct.unpack('<'+fmt, raw)[0]

    def __init__(self, config):
        super().__init__(config.elf)
        self.path = config.folder
        self.frames = 0
        self.vi = 0
        self.pages = []
        self.pad = []
        self.video = None
        self.first = -1
        self.fast = not config.movie
        if config.movie:
            self.video = subprocess.Popen([
                'ffmpeg', '-y', '-loglevel', 'error', '-f', 'rawvideo', '-pixel_format', 'bgr0',
                '-video_size', '640x240', '-framerate', '30', '-i', 'pipe:0',
                '-vf', 'scale=320:240:flags=area,setsar=1,scale=960:720:flags=neighbor',
                '-threads', '3', '-c:v', 'libx264', '-preset', 'veryfast', '-pix_fmt', 'yuv420p',
                '-crf', '14', '-an', str(self.path/'silent.mp4')], stdin=subprocess.PIPE)

    def tick(self, n=1, *buttons):
        keys = set(buttons)
        if self.pad and self.pad[-1][1] == buttons:
            self.pad[-1][0] += n
        else:
            self.pad.append([n, buttons])
        for _ in range(n):
            initial = n64.audio_out.tell() if self.video else 0
            self.frame = n64.advance(keys)
            self.vi += 1
            if not self.frame or self.vi < 170:
                continue
            if not self.vi % 24:
                self.snap('vi-%05d' % self.vi)
            if self.video and self.vi % 2 == 0:
                if self.first < 0:
                    self.first = initial
                assert self.frame[1:] == (640, 240, 2560)
                self.video.stdin.write(self.frame[0])
                self.frames += 1

    def snap(self, name):
        save_picture(self.path/(name+'.png'), self.frame)

    def ready(self, vi=130):
        self.tick(vi)
        self.tick(9, 20)
        self.tick(72 if self.fast else 232)
        if self('fly') < 1:
            self.tick(9, 0)
        self.tick(22)
        assert self('fly') == 1 and self('x') == 53, self.status()

    def press(self, key=0):
        self.tick(9, key)
        self.tick(9)

    def advance(self, name):
        start = self.vi
        previous = -1
        while self.vi-start < 3200:
            if self('talking'):
                page = self('page')
                if previous == page:
                    raise AssertionError(('unresponsive page', self.status()))
                previous = page
                self.pages.append(page)
                print(self.vi, name, 'page', page, flush=True)
                long_lines = (PAGE['EMILY_HELP']+1, PAGE['ARGUMENT']+1, PAGE['RALPH_GIFT']+1)
                self.tick(19 if self.fast else (140 if page in long_lines else 105))
                self.snap('%s-p%02d' % (name, page))
                self.press()
            elif self('event_active') or self('trip') or self('event_fade') or self('contact'):
                self.tick(3)
            else:
                self.tick(15)
                return
        raise AssertionError(('stuck', self.status()))

    def step(self, axis, cell):
        target = cell*2+1
        start = self.vi
        last, changed = self(axis), self.vi
        while True:
            delta = target - self(axis)
            if abs(delta) < .29:
                return
            if last != self(axis) or self('trip'):
                last, changed = self(axis), self.vi
            if self.vi-changed > 66 or self.vi-start > 1300 or self('event_active') or self('talking'):
                raise AssertionError((axis, cell, self.status()))
            direction = (7 if delta > 0 else 6) if axis == 'x' else (5 if delta > 0 else 4)
            self.tick(1, 1, direction)

    def go(self, *cells):
        for x, z in cells:
            self.step('x', x)
            self.step('z', z)
        self.tick(12)
        print(self.vi, 'at', cells[-1], 'prompt', self('look'), flush=True)

    def interact(self, name):
        self.snap(name+'-start')
        assert self('look') and not self('talking'), (name, self.status())
        self.press()
        self.advance(name)
        self.snap(name+'-finish')

    def entrance(self, east=False):
        self.ready(170)
        if east:
            self.go((27, 6))
        self.tick(96, 1, 5)
        assert self('event_active'), self.status()
        self.advance('arrival')
        assert self.pages == pages('EMILY_HELP', 'CORNERED') and self('x') == 53 and self('z') == 25, self.status()
        self.snap('arrival-end')

    def dyna(self):
        self.go((26, 29), (32, 30), (34, 30))
        self.tick(7, 4)
        self.tick(15)
        self.snap('tree')
        for i in range(5):
            assert self('look') == 16, self.status()
            self.interact('tree-%d' % (i+1))
            assert self('shakes') == i+1
        assert not self('event_quiet') and self.pages[-5:] == [PAGE['SOFT_GLOW']]*4 + [PAGE['FRUIT']], self.status()
        assert self('event_flags') & FLAGS['RELEASED_BIRDS'], self.status()
        self.tick(67)
        self.snap('departed')

    def tony(self):
        self.go((22, 12))
        self.interact('cut')
        assert self('cleared') & 1
        self.go((22, 8), (18, 2), (5, 8), (4, 9))
        self.interact('tony-ledge')
        self.go((4, 12), (12, 12))
        self.interact('tony-square')
        self.go((12, 13), (20, 19), (21, 21), (36, 20))
        self.interact('tony-church')
        self.go((26, 29), (25, 29))
        self.interact('tony-garden')

    def maria(self):
        self.go((26, 20), (51, 42), (49, 46), (45, 48), (39, 51), (22, 55), (17, 54))
        self.interact('maria-door')
        self.go((22, 51), (39, 48), (45, 46), (49, 42), (51, 32), (48, 34))
        self.interact('maria-orchard')
        self.go((48, 32), (51, 20), (42, 25), (43, 25))
        self.interact('maria-bank')
        self.go((43, 20), (26, 28), (18, 29))
        self.interact('maria-garden')

    def chase(self, maria_first=False):
        if maria_first:
            self.maria()
            # Step north before crossing behind Maria in the garden.
            self.go((18, 28), (26, 12))
        else:
            self.tony()
        assert self.pages[-1] == PAGE['WAITING'] and not self('attract')
        before = len(self.pages)
        if maria_first:
            self.tony()
        else:
            self.maria()
        assert self.pages[before:] == pages('REUNION', 'EMILY_PEACE') + pages('ATTRACT', 'ROD')
        assert self('attract') == 1 and self('x') == 47 and self('z') == 57, self.status()
        self.go((26, 12), (11, 12))
        for i, label in enumerate(('emily', 'ralph')):
            self.press()
            self.tick(61)
            assert self('room') == 1
            self.go((3, 5), (4, 5))
            self.interact(label+'-home')
            self.go((3, 7))
            self.press()
            self.tick(66)
            assert self('room') == 0, self.status()
            if not i:
                self.go((15, 12))
        homes = pages('EMILY_HOME', 'TV') + pages('RALPH_HOME', 'EMILY_HOME')
        assert self.pages[-len(homes):] == homes and self('attract') == 1, self.pages

    def done(self):
        with (self.path/'walk.txt').open('w') as out:
            for n, buttons in self.pad:
                out.write(','.join(map(str, (n, *buttons)))+' ')
            out.write('\n')
        if self.video:
            self.video.stdin.close()
            assert self.video.wait() == 0
            hz, rate = n64.timing()
            speed = round(rate*60/hz)
            seconds = self.frames/30
            drift = (n64.audio_out.tell()-self.first)/4/speed - seconds
            assert abs(drift) < .12, drift
            n64.audio_out.flush()
            subprocess.run(['ffmpeg', '-loglevel', 'error', '-y', '-i', str(self.path/'silent.mp4'),
                            '-f', 's16le', '-ar', str(speed), '-ac', '2', '-skip_initial_bytes',
                            str(self.first), '-i', str(self.path/'game.raw'), '-c:v', 'copy',
                            '-c:a', 'aac', '-b:a', '128k', '-ar', '44100', '-af', 'apad',
                            '-t', str(seconds), '-movflags', '+faststart', str(self.path/'Yambera.mp4')], check=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--elf', default='build/IslandWalker64.elf')
    parser.add_argument('--movie', action='store_true')
    parser.add_argument('--route', choices=('entry', 'birds', 'chase', 'maria-first'), default='birds')
    parser.add_argument('--folder', default='build/yambera-visit', type=Path)
    args = parser.parse_args()
    args.folder.mkdir(parents=True, exist_ok=True)
    n64.start(os.getenv('IW_ROM', 'IslandWalker64.z64'), args.folder/'game.raw' if args.movie else None)
    try:
        # The core exposes RDRAM only after the first frame.
        n64.advance(set())
        n64.advance(set())
        visit = Visit(args)
        try:
            maria_first = args.route == 'maria-first'
            visit.entrance(east=maria_first)
            if args.route == 'birds':
                visit.dyna()
            elif args.route == 'chase' or maria_first:
                visit.chase(maria_first)
            print('Passed', args.route, 'at', visit.vi, 'VI', visit.status(), flush=True)
        except Exception:
            if hasattr(visit, 'frame') and visit.frame:
                visit.snap('failure')
            raise
        finally:
            visit.done()
    finally:
        n64.finish()
