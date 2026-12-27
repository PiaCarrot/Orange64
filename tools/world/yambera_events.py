"""Compile the Yambera map scripts, paths and English text from IslandWalker.

Movement and command lists are local to this map. Unknown commands fail the
import so a script edit can't silently remove a branch or a line of dialogue.
"""
import json
import re
from pathlib import Path

from island_text import field_case

ROOT = Path(__file__).resolve().parents[2]
ADVANCE = list(map(int, re.findall(r'\d+', (ROOT / 'src/story_font.inc').read_text().split('\n', 1)[1])))
assert len(ADVANCE) == 96
WIDTH = 242
ACTORS = {'PLAYER': 'ORANGE', **{'YAMBERA_' + name: name for name in
          ('MARIA', 'TONY', 'EMILY', 'RALPH', 'ARTICUNO', 'ZAPDOS', 'MOLTRES')}}
DIRECTIONS = ['DOWN', 'UP', 'LEFT', 'RIGHT']
SPECIAL = {'♀': 9, '♂': 10, '…': ADVANCE[ord('.')-32] * 3, 'é': ADVANCE[95]}


def width(text):
    return sum(SPECIAL[ch] if ch in SPECIAL else ADVANCE[ord(ch)-32] for ch in text)


def ident(name):
    name = re.sub(r'^Yambera', '', name)
    return re.sub(r'(?<=[a-z0-9])(?=[A-Z])', '_', name).upper()


def text_id(label):
    return 'YT_' + ident(re.sub(r'Text$', '', label.lstrip('.')))


def block(source, label):
    match = re.search(r'(?m)^' + re.escape(label) + r'::?[ \t]*(?:;[^\n]*)?\n', source)
    assert match, label
    return source[match.end():]


def paragraphs(src, label, buffers=None):
    """Remove only the GB screen wrapping. Keep every paragraph and prefix."""
    out = []
    paragraph = ''
    for line in block(src, label).splitlines():
        cmd = line.split(';')[0].strip()
        if not cmd:
            continue
        if cmd in ('done', 'prompt'):
            assert paragraph
            return out + [paragraph]
        if cmd.startswith('text_ram '):
            paragraph += buffers[cmd.split()[1]]
            continue
        m = re.fullmatch(r'(text|line|para|cont) "(.*)"', cmd)
        assert m, (label, cmd)
        op, text = m.groups()
        if op == 'para':
            out.append(paragraph)
            paragraph = ''
        elif op != 'text' and paragraph and not paragraph.endswith('-'):
            paragraph += ' '
        paragraph += text.replace('#MON', 'Pokémon').replace('<PLAYER>', 'Orange').rstrip('@')
    raise ValueError(label)


def wrap(para):
    lines, line = [], ''
    for word in para.split(' '):
        if line and width(line + ' ' + word) > WIDTH:
            lines.append(line)
            line = ''
        line += (' ' if line else '') + word
    lines.append(line)
    # The name of an item and its destination pocket each fit on one line.
    if len(lines) == 2 and para.startswith('Orange put the ') and ' in the ' in para:
        item, pocket = para.rsplit(' in the ', 1)
        if max(width(item), width('in the ' + pocket)) <= WIDTH:
            lines = [item, 'in the ' + pocket]
    # Balance the last two lines to avoid leaving a single word by itself.
    elif len(lines) % 2 == 0:
        words = (lines[-2] + ' ' + lines[-1]).split(' ')
        options = [(' '.join(words[:n]), ' '.join(words[n:])) for n in range(1, len(words))]
        lines[-2:] = min((a for a in options if max(map(width, a)) <= WIDTH),
                         key=lambda a: abs(width(a[0]) - width(a[1])) + (width(a[1]) > width(a[0])) * 30)
    assert ' '.join(lines) == para
    assert all(line and width(line) <= WIDTH and len(line.encode()) < 100 for line in lines)
    return lines


# Most residents have no written prefix. The script supplies the
# speaker from the object being addressed. Emily turns to Orange before
# the thanks, even though this one paragraph lacks the inline tag.
PLATES = {
    'YT_NPC1': 'Poké Fan', 'YT_NPC2': 'Gramps', 'YT_NPC3': 'Fisher',
    'YT_FISHING_NO_ROD': 'Fisher', 'YT_FISHING_ADVICE': 'Fisher',
    'YT_NPC4': 'Gentleman', 'YT_NPC5': 'Gentleman', 'YT_NPC6': 'Poké Fan',
    'YT_THANKS': 'Emily',
}


def dialogues(gb, source):
    read = lambda path: (gb / path).read_text(encoding='utf-8')
    texts = {name: paragraphs(source, name) for name in
             re.findall(r'(?m)^(?:Yambera\w+Text|\.SoftGlowText|\.FruitText)(?=:)', source)}
    for name in ('Ralph', 'Emily'):
        house = read(f'maps/Yambera{name}House1F.asm')
        texts[name + 'HomeText'] = paragraphs(house, '.HomeText')
        assert 'jumpstd PictureBookshelfScript' in read(f'maps/Yambera{name}House2F.asm')
    std = read('data/text/std_text.asm')
    for name in ('TVText', 'PictureBookshelfText'):
        texts[name] = paragraphs(std, name)
    common = read('data/text/common_1.asm')
    for name in ('FruitBearingTreeText', 'NothingHereText', 'HeyItsFruitText', 'ObtainedFruitText'):
        texts[name] = paragraphs(common, '_' + name, {'wStringBuffer3': 'CHOPLE BERRY'})
    interface = read('data/text/languages/interface.asm')
    # The independent town owns a temporary Bag. Keep the standard
    # acquisition messages in the same two-line box as the conversation.
    for name, item, pocket, gift in (
        ('Attract', 'TM45 Attract', 'TM POCKET', True),
        ('Rod', 'GOOD ROD', 'KEY POCKET', True),
        ('CalmMind', 'TM04 Calm Mind', 'TM POCKET', False),
        ('Calcium', 'CALCIUM', 'MEDICINE POCKET', False),
        ('MaxLure', 'MAX LURE', 'ITEM POCKET', False),
        ('SweetApple', 'SWEET APPLE', 'ITEM POCKET', False),
        ('CalmMint', 'CALM MINT', 'MEDICINE POCKET', False),
        ('Truffle', 'CANDYTRUFFLE', 'VALUABLES POCKET', False),
    ):
        texts[name + 'Text'] = paragraphs(interface, 'InterfaceText1693_english' if gift else
                                          'InterfaceText1690_english', {'wStringBuffer3': item, 'wStringBuffer4': item})
        texts[name + 'Text'] += paragraphs(interface, 'InterfaceText1694_english',
                                            {'wStringBuffer1': item, 'wStringBuffer3': pocket})
    common2 = read('data/text/common_2.asm')
    texts['DigSpotNeedDigText'] = paragraphs(common2, '_DigSpotNeedDigText')
    pages, ids = [], {}
    for label, parts in texts.items():
        key = text_id(label)
        assert key not in ids
        ids[key] = len(pages)
        speaker = PLATES.get(key)
        for i, paragraph in enumerate(parts):
            # Keep the speaker across continuation pages. Only an explicit
            # prefix changes the nameplate within a block of conversation.
            prefix = re.match(r'^([A-Z]+): ', paragraph)
            if prefix:
                assert prefix[1] in ('EMILY', 'RALPH'), (key, paragraph)
                speaker = prefix[1].title()
                paragraph = paragraph[prefix.end():]
            voice = 'YA_' + speaker.upper() if speaker in ('Emily', 'Ralph') else 'YA_NONE'
            plate = json.dumps(speaker, ensure_ascii=False) if speaker else 'NULL'
            lines = wrap(field_case(paragraph))
            for j in range(0, len(lines), 2):
                first = json.dumps(lines[j], ensure_ascii=False)
                second = json.dumps(lines[j+1], ensure_ascii=False) if j+1 < len(lines) else 'NULL'
                more = int(i+1 < len(parts) or j+2 < len(lines))
                pages.append(f'    {{{first},{second},{plate},{voice},{more}}},')
    assert len(pages) < 255
    return ['// Paragraphs are prompt boundaries. The ROM uses its own font widths.',
            'enum {'] + [f'    {k}={v},' for k, v in ids.items()] + [
                '};', 'static const YamPage yam_pages[]={', *pages, '};']


def movement(source, name):
    """Expand RGBDS REPT and movement labels that share the end of a path."""
    path, repeat = [], None
    for line in block(source, name).splitlines():
        cmd = line.split(';')[0].strip()
        if not cmd or cmd.endswith(':'):
            continue
        if cmd == 'step_end':
            assert repeat is None
            return path
        if cmd.startswith('REPT '):
            assert repeat is None
            repeat = len(path), int(cmd.split()[1])
        elif cmd == 'ENDR':
            start, count = repeat
            path += path[start:] * (count-1)
            repeat = None
        else:
            kind, direction = cmd.split()
            speed = ['step', 'big_step', 'jump_step'].index(kind)
            path.append((speed << 2) + DIRECTIONS.index(direction))
    raise ValueError(name)


def chase(source):
    """Translate only the reachable event scripts, not the Game Boy display code."""
    labels, opcodes, events, paths = {}, [], {}, {}
    code, steps = [], []
    scope = ''

    def target(label):
        return scope + label if label.startswith('.') else label

    def emit(op, a=0, b=0):
        if op not in opcodes:
            opcodes.append(op)
        code.append((op, a, b))

    def actor(name):
        return 'YA_' + ACTORS[name]

    def constant(value):
        return DIRECTIONS.index(value) if value in DIRECTIONS else int(value)

    def path(label):
        if label not in paths:
            paths[label] = len(steps)
            steps.extend(movement(source, label) + [255])
        return paths[label]

    def flag(name):
        key = 'YF_' + re.sub(r'^EVENT_(?:YAMBERA_)?', '', name)
        events.setdefault(key, len(events))
        return key

    def compile_region(start, stop):
        nonlocal scope
        for line in source[source.index('\n'+start+':'):source.index('\n'+stop+':')].splitlines():
            line = line.split(';')[0].strip()
            if not line:
                continue
            if line.endswith(':') or line.startswith('.'):
                label = line.rstrip(':')
                if not label.startswith('.'):
                    scope = label
                name = target(label)
                assert name not in labels
                labels[name] = len(code)
                continue
            cmd, _, args = line.partition(' ')
            args = args.strip()
            parts = [v.strip() for v in args.split(',')]
            first, last = parts[0], parts[-1]
            if cmd in ('opentext', 'closetext', 'promptbutton', 'waitbutton', 'setval'):
                # Text and gifts wait on their own last page. Actors are
                # retained by the N64 event throughout the entire shot.
                continue
            if cmd == 'callasm':
                if args in ('YamberaKeepWalkOnActor', 'YamberaReleaseWalkOnActor'):
                    continue
                emit({'.refresh': 'REFRESH', 'InitDynaTreeRoamers': 'DEPARTED'}[args])
            elif cmd == 'scall' and args == '.rustle':
                emit('RUSTLE')
            elif cmd in ('sjump', 'scall', 'iftrue', 'iffalse', 'ifequal', 'ifnotequal'):
                emit(cmd.upper(), constant(first) if len(parts) == 2 else 0, target(last))
            elif cmd in ('checkevent', 'setevent', 'clearevent'):
                emit(cmd.upper(), flag(args))
            elif cmd in ('checkitem', 'verbosegiveitem'):
                assert args in ('BAMBOO_ROD', 'GOOD_ROD', 'TM_ATTRACT')
                emit(cmd.upper(), 0, 'BAG_' + args)
            elif cmd in ('writetext', 'jumptext'):
                emit('SAY', text_id(args))
                if cmd == 'jumptext':
                    emit('END')
            elif cmd == 'readvar':
                emit({'VAR_XCOORD': 'COLUMN', 'VAR_FACING': 'DIRECTION'}[args])
            elif cmd == 'moveobject':
                emit('PLACE', actor(first), int(parts[1]) + (int(last) << 8))
            elif cmd == 'applymovement':
                emit('MOVE', actor(first), path(last))
            elif cmd in ('appear', 'disappear', 'writeobjectxy'):
                emit(cmd.upper(), actor(args))
            elif cmd == 'faceobject':
                emit('FACE', actor(first), actor(last))
            elif cmd == 'faceplayer':
                if scope != 'YamberaNPC3':  # Local NPCs already turn during dialogue.
                    emit('FACE', actor('YAMBERA_' + ident(scope)), 'YA_ORANGE')
            elif cmd == 'turnobject':
                emit('TURN', actor(first), constant(last))
            elif cmd == 'showemote':
                assert first == 'EMOTE_HEART'
                emit('HEART', actor(parts[1]), int(last))
            elif cmd == 'special':
                emit({'FadeOutToBlackForWarp': 'FADE', 'FadeOutMusic': 'QUIET',
                      'RestartMapMusic': 'RESUME'}[args])
            elif cmd == 'warpblack':
                assert first == 'YAMBERA'
                emit('WARP', int(parts[1]), int(last))
            elif cmd == 'playsound':
                emit('SOUND', 0, args)
            elif cmd == 'cry':
                emit('CRY', 0, 'BD_' + args)
            elif cmd == 'pause':
                emit('PAUSE', int(args))
            elif line in ('end', 'endcallback', 'waitsfx'):
                emit('WAITSFX' if cmd == 'waitsfx' else 'END')
            else:
                raise ValueError((scope, line))

    compile_region('DynaTreeScript', '.rustle')
    compile_region('YamberaNPC3', 'YamberaFishingNoRodText')
    compile_region('YamberaPlaceMaria', '.refresh')
    compile_region('YamberaMaria', 'YamberaStepAside')
    assert len(events) <= 32 and len(code) < 65535 and len(steps) < 65535
    out = ['// The first byte in each movement step holds direction and pace.',
           'static const uint8_t yam_steps[]={']
    for name, pos in paths.items():
        n = steps.index(255, pos)+1
        out.append('    ' + ','.join(map(str, steps[pos:n])) + ', // ' + name)
    out += ['};', 'enum {'] + [f'    {k}={v},' for k,v in events.items()] + ['};', 'enum {']
    out += [f'    YP_{ident(k)}={v},' for k,v in labels.items() if '.' not in k]
    out += ['};', 'enum {']
    out += [f'    YC_{op},' for op in opcodes]
    out += ['};', 'static const YamCommand yam_commands[]={']
    for pc, (op, a, b) in enumerate(code):
        for name, pos in labels.items():
            if pc == pos:
                out.append('    // ' + name)
        if op in ('SJUMP', 'SCALL', 'IFTRUE', 'IFFALSE', 'IFEQUAL', 'IFNOTEQUAL'):
            b = labels[b]
        out.append(f'    {{YC_{op},{a},{b}}},')
    return out + ['};']


def street(source):
    """Read the six townspeople and rewards from the map's event table."""
    residents = {}
    items = []
    for line in source.splitlines():
        line = line.split(';')[0].strip()
        if line.startswith('object_event '):
            x, z, _, motion, rx, rz, *other = [s.strip() for s in line[13:].split(',')]
            name = other[-2]
            if re.fullmatch(r'YamberaNPC\d+', name):
                pattern = re.sub('^SPRITEMOVEDATA_', '', motion)
                assert pattern in ('STANDING_UP', 'SPINRANDOM_SLOW', 'WANDER', 'WALK_LEFT_RIGHT')
                residents[int(name[len('YamberaNPC'):])] = (2*int(x)+1, 2*int(z)+1, pattern, rx, rz)
        elif line.startswith('bg_event '):
            x, z, kind, event = [s.strip() for s in line[9:].split(',')]
            if kind == 'BGEVENT_ITEM':
                item = re.search(r'\bhiddenitem\s+(\w+),', block(source, event))[1]
                items.append((x, z, 'YT_' + item, 'BAG_' + item))
            elif 'DigSpot' in event:
                # The standalone visit has no party with Dig. As on the
                # island routes this check cannot consume a buried reward.
                assert kind in ('BGEVENT_READ', 'BGEVENT_DIG_SPOT')
                items.append((x, z, 'YT_DIG_SPOT_NEED_DIG', 0))
    assert sorted(residents) == list(range(1, 7))
    lines = ['// Original positions and permitted ranges. One cell spans two world units.']
    for n, (x, z, *_) in sorted(residents.items()):
        lines.append(f'#define YAM_NPC{n}_AT {x},{z}')
    lines.append('static const YamRoutine yam_routines[YAM_RESIDENTS]={')
    for _, (_, _, motion, rx, rz) in sorted(residents.items()):
        lines.append(f'    {{YM_{motion},{rx},{rz}}},')
    lines += ['};', 'static const struct {uint8_t x,z,page;uint16_t item;} yam_hidden[]={']
    assert len(items) == 6 and sum(not item for _, _, _, item in items) == 2
    for x, z, page, item in items:
        lines.append(f'    {{{x},{z},{page},{item}}},')
    return lines + ['};']


def export_events(gb):
    source = (gb / 'maps/Yambera.asm').read_text(encoding='utf-8')
    triggers = re.findall(r'coord_event\s+(\d+),\s*(\d+), SCENE_ALWAYS, YamberaChaseEntrance', source)
    assert triggers == [('26', '11'), ('27', '11')]
    source_lines = ['// Generated by tools/import_yambera.py from the IslandWalker GBC scripts.']
    source_lines.extend(dialogues(gb, source))
    source_lines.extend(street(source))
    source_lines.extend(chase(source))
    return '\n'.join(source_lines) + '\n'
