"""Import the original English starter story, Valencia and first Route 49 scenes.

Run python3 tools/story_text.py ~/IslandWalker (or append --check).
Text labels are selected in story order. The source scripts still determine
which branch, music, movements and choices the scene controller should use.
"""
import argparse
import json
import re
import subprocess
from pathlib import Path

OUT = Path(__file__).resolve().parents[1] / 'src'
COMMON2 = 'data/text/common_2'
COMMON3 = 'data/text/common_3'
INTERFACE = 'data/text/languages/interface'
STD = 'data/text/std_text'
HOME = 'maps/PlayersHouse1F'
LAB = 'maps/IvysLab'
BASEMENT = 'maps/IvysLabB1'
TOWN = 'maps/ValenciaIsland'
ROUTE = 'maps/Route49'
IVY = 'Professor Ivy'

# Separate the titles of signs, diary entries and email fields from their
# body text. These original "line" commands are headings, not GB word wraps.
HEADINGS = {
    'IvysLabSignText': {'IVY RESEARCH'},
    'ValenciaIslandSignText': {'IVY RESEARCH'},
    'IvysLabBookShelfText': {'#MON Research'},
    'IvysLabPoster2Text2': {'DAY 1'},
    'IvysLabPoster2Text3': {'DAY 6'},
    'IvysLabPoster2Text4': {'DAY 14'},
    'IvysLabB1PCText2': {'TO: PHILENA'},
}


def normalize(text, speaker):
    """Expand the GB character map and sentence-case the original emphasis."""
    tags = {IVY: 'IVY', 'Mom': 'MOM', 'Charity': 'CHARITY', 'Prima': 'PRIMA',
            'Hope': 'HOPE', 'Faith': 'FAITH', '???': '???'}
    if speaker in tags:
        tag = tags[speaker] + ': '
        text = '\n'.join(p[len(tag):] if p.startswith(tag) else p for p in text.split('\n'))
    # Unexpected speaker changes must be handled as separate records.
    for name in tags.values():
        assert not re.search(r'(?:^|\n)' + re.escape(name) + ': ', text), text

    for orig, display in [
        ('<PLAYER>', '{PLAYER}'), ('…', '...'), ('POKéMON', 'Pokémon'),
        ('#MON', 'Pokémon'), ('#DEX', 'Pokédex'), ('POKé BALL', 'Poké Ball'),
        ('# BALLS', 'Poké Balls'), ('#BALL', 'Poké Ball'), ('PROF.IVY', 'Prof. Ivy'),
        ('GAMEBOY', 'Game Boy'), ('No.1', 'No. 1'), ('No.2', 'No. 2'),
        ('KEY POCKET', 'Key Pocket'), ('BALL POCKET', 'Ball Pocket'),
        ('AUNT PRIMA', 'Aunt Prima'), ('ITEMFINDER', 'Itemfinder'), ('your MOM', 'your mom'),
        ('Wild Pokémon', 'wild Pokémon'), ('TRAINER TIPS', 'Trainer Tips'),
        ('SPECIAL Pokémon', 'Special Pokémon'), ('REGIONAL FORMS', 'Regional Forms'),
    ]:
        text = text.replace(orig, display)
    common = {'AIDES', 'TRAINER', 'ITEMS', 'SPLASH', 'ABILITY', 'ABILITIES',
              'FORMS', 'TYPE', 'BERRIES', 'PINK', 'DATE', 'TIME'}
    def word(m):
        value = m[0]
        if value in {'GS', 'TV', 'PLAYER', 'MON'}:
            return value
        before = text[:m.start()].rstrip(' ')
        if value in common and before and before[-1] not in '.!?\n':
            return value.lower()
        return value.title()
    text = re.sub(r'\b[A-Z]{2,}\b', word, text)
    # Only the two runtime substitutions survive the import.
    clean = text.replace('{PLAYER}', '').replace('{MON}', '')
    assert re.fullmatch(r'[\n -~é]+', clean), repr(text)
    assert not re.search(r'[#@{}<>]', clean), text
    assert text == text.strip() and '  ' not in text and '\n\n' not in text, repr(text)
    return text


class Script:
    def __init__(self, source):
        self.source = source
        self.files = {}
        self.rows = []

    def block(self, path, label):
        if path not in self.files:
            asm = (self.source / (path + '.asm')).read_text(encoding='utf-8-sig')
            blocks = re.split(r'(?m)^([.\w]+)::?[ \t]*(?:;.*)?$', asm)
            self.files[path] = dict(zip(blocks[1::2], blocks[2::2]))
        return self.files[path][label]

    def menu(self, path, label):
        return [s.strip() for s in re.findall(r'(?m)^\s*db\s+"([^"@]*)@"', self.block(path, label))]

    def add(self, key, path, label, speaker=None, **ram):
        # Inline string buffers continue exactly where the preceding @ was.
        # Only line and cont mark physical GB wraps. A trailing hyphen in
        # these selected labels splits a word across two physical lines.
        text = ''
        for raw in self.block(path, label).splitlines():
            line = raw.partition(';')[0].strip()
            if not line:
                continue
            op, _, arg = line.partition(' ')
            if op in ('done', 'prompt', 'text_end'):
                break
            if op == 'text_ram':
                text += ram.pop(arg.strip())
                continue
            assert op in ('text', 'line', 'cont', 'para'), (label, line)
            s = re.fullmatch(r'"([^"]*)"', arg.strip()).group(1).rstrip('@')
            heading = (op == 'line' and label in HEADINGS and
                       text.rsplit('\n', 1)[-1] in HEADINGS[label])
            if op == 'para' or heading:
                text += '\n'
            elif op in ('line', 'cont'):
                text = text[:-1] if text.endswith('-') else text + ' '
            text += s
        else:
            raise ValueError('Unterminated text at ' + label)
        assert not ram, (label, ram)
        self.rows.append((key, path, label, speaker, normalize(text, speaker)))

    def choices(self, path, label, keys):
        values = self.menu(path, label)
        assert len(values) == len(keys)
        for index, (key, value) in enumerate(zip(keys, values), 1):
            if key:
                self.rows.append((key, path, f'{label} [{index}]', None, normalize(value, None)))

    def item(self, key, name_id, pocket_id, standard=False):
        # Script_verbosegiveitem and ReceiveItemScript use separate receipt
        # labels. Both follow up with Script_itemnotify and a pocket name.
        [name] = self.menu(INTERFACE, f'InterfaceText{name_id}_english')
        [pocket] = self.menu(INTERFACE, f'InterfaceText{pocket_id}_english')
        path, label = ((STD, 'ReceivedItemText') if standard else
                       (INTERFACE, 'InterfaceText1693_english'))
        self.add('GOT_' + key, path, label, wStringBuffer4=name)
        self.add('STORED_' + key, INTERFACE, 'InterfaceText1694_english',
                 wStringBuffer1=name, wStringBuffer3=pocket)


def import_story(source):
    script = Script(source)
    add = script.add
    for i in range(1, 8):
        add(f'IVY_SPEECH_{i}', COMMON2 if i in (1, 4, 5, 6) else COMMON3, f'_IvySpeech{i}', IVY)
    script.choices('data/player_names', '.FemaleNames',
                   ('NAME_NEW', 'NAME_ORANGE', 'NAME_INDIGO', 'NAME_PIA', 'NAME_SONY', 'NAME_TITLE'))
    script.choices('data/player_names', '.MaleNames',
                   (None, None, None, 'NAME_JAMES', 'NAME_NINTEN', None))
    add('MOM_HELLO', HOME, 'ElmsLookingForYouText', 'Mom')
    add('MOM_DOLL', HOME, 'PickADollText', 'Mom')
    script.choices(HOME, '.AltStarterMenuData', ('DOLL_PIKACHU', 'DOLL_EEVEE'))
    add('MOM_GOOD_LUCK', HOME, 'MomChoseAltStarterText', 'Mom')
    add('MOM_DEFAULT', HOME, 'MomDefaultText', 'Mom')
    add('MOM_STARTER', HOME, 'MomGotStarterText', 'Mom')
    add('CROSS_1', TOWN, 'ValenciaCrossText1', '???')
    add('CROSS_2', TOWN, 'ValenciaCrossText2', '???')
    add('IVY_INTRO', LAB, 'IvyText_Intro', IVY)
    add('IVY_CHOOSE', LAB, 'IvyText_ChooseAPokemon', IVY)
    add('IVY_WALK_OFFER', LAB, 'IvysLabCantLeaveText', IVY)
    add('IVY_NOT_YET', LAB, 'IvysLabCantLeaveText2', IVY)
    for mon in ('Charmander', 'Squirtle', 'Bulbasaur'):
        add('TAKE_' + mon.upper(), LAB, 'Take' + mon + 'Text', IVY)
    add('IVY_DECLINE', LAB, 'DidntChooseStarterText', IVY)
    add('IVY_APPROVE', LAB, 'ChoseStarterText', IVY)
    add('OTHER_BALL', LAB, 'ElmPokeBallText')
    add('RECEIVED_STARTER', LAB, 'ReceivedStarterText', wStringBuffer3='{MON}')
    add('NICKNAME', COMMON2, '_CaughtAskNicknameText', wStringBuffer1='{MON}')
    add('IVY_LETS_GO', LAB, 'IvysLabIvyLetsGoText', IVY)
    for i in range(1, 14):
        add(f'TOUR_{i}', TOWN, f'ASIvyScriptText{i}', IVY)
    add('RECEIVED_ALT', TOWN, 'ReceivedAltStarterText', wStringBuffer3='{MON}')
    for mon in ('Eevee', 'Pikachu', 'Dratini'):
        add('NICKNAME_' + mon.upper(), 'engine/events/hidden_starter_2', 'Nickname' + mon + 'Text')
    add('IVY_DIRECTIONS', LAB, 'IvyAfterGettingStarterText', IVY)
    add('GOT_DEX', LAB, 'IvysLabGotDexText')
    add('IVY_RESEARCH', LAB, 'IvyAfterGettingStarterText2', IVY)
    add('IVY_ERRAND', LAB, 'IvyAfterGettingStarterText3', IVY)
    add('IVY_GS_BALL', BASEMENT, 'IvyBasementIvyGSBallText', IVY)
    add('IVY_TAKE_GS', BASEMENT, 'IvysLabBasementCantLeaveText', IVY)
    script.item('GS', 634, 1698)
    add('IVY_FAREWELL', BASEMENT, 'IvysLabBasementTookGSBallText', IVY)
    add('IVY_AFTER_GS', LAB, 'IvyGSBallText2', IVY)
    add('CHARITY', BASEMENT, 'CharityText', 'Charity')
    add('GATE_BLOCKED', ROUTE, 'ValenciaCooltrainerText', 'Cooltrainer')
    add('GATE_HELLO', ROUTE, 'ValenciaCooltrainerText2', 'Cooltrainer')
    for i in range(1, 7):
        add(f'PRIMA_{i}', ROUTE, f'Route49LoreleiText{i}', '???' if i == 1 else 'Prima')
    script.item('BALLS', 656, 1699, standard=True)
    add('YOUNGSTER', TOWN, 'ValenciaYoungsterText', 'Youngster')
    add('FISHER', TOWN, 'ValenciaTechnologyGuyText', 'Fisher')
    add('LASS', TOWN, 'ValenciaLassText', 'Lass')
    add('NORTH_LASS', 'maps/Route49North', 'Route49NorthLassText', 'Lass')
    add('SIGN_HOME', TOWN, 'PlayersHouseSignText')
    add('SIGN_IVY', TOWN, 'IvysHouseSignText')
    add('SIGN_LAB', TOWN, 'IvysLabSignText')
    add('SIGN_VALENCIA', TOWN, 'ValenciaIslandSignText')
    add('SIGN_ROUTE', ROUTE, 'Route49SignText')
    add('SIGN_TIPS', ROUTE, 'TrainerTipsRoute49SignText')
    add('HOME_BOOKS', STD, 'PictureBookshelfText')
    for which in ('Stove', 'Sink', 'Fridge', 'TV'):
        add('HOME_' + which.upper(), HOME, 'PlayersHouse1F' + which + 'Text')
    add('LAB_POSTER', LAB, 'IvysLabPoster1Text')
    for i in range(1, 5):
        add(f'LAB_LOG_{i}', LAB, f'IvysLabPoster2Text{i}')
    add('LAB_LOG_CONTINUE', LAB, 'IvysLabPoster2Continue')
    add('LAB_BOOKS', LAB, 'IvysLabBookShelfText')
    add('LAB_TRASH', LAB, 'IvysLabTrashcanText')
    add('LAB_NO_HEAL', LAB, 'ElmsLabHealingMachineText1')
    add('LAB_HEAL', LAB, 'ElmsLabHealingMachineText2')
    add('LAB_GYARADOS', LAB, 'IvysGyaradosText', 'Gyarados')
    add('LAB_TV', LAB, 'IvysLabOldTVText')
    add('BASEMENT_TV', BASEMENT, 'IvysLabB1OldTVText')
    add('BASEMENT_PC', BASEMENT, 'IvysLabB1PCText')
    add('BASEMENT_EMAIL', BASEMENT, 'IvysLabB1PCText2')
    add('NEIGHBOR', 'maps/ValenciaNeighborHouse', 'ValenciaNeighborGiveTownMap', 'Lass')
    script.item('MAP', 645, 1698)
    add('NEIGHBOR_AFTER', 'maps/ValenciaNeighborHouse', 'ValenciaNeighborAlreadyGotTownMap', 'Lass')
    add('NEIGHBOR_MAP', 'maps/ValenciaNeighborHouse', 'TownMapText')
    house = 'maps/IvysHouse'
    add('HOPE', house, 'HopeText', 'Hope')
    script.choices(house, '.HopeTeacherMenuData', ('MENU_FORMS', 'MENU_ABILITIES', 'MENU_SPECIAL', 'MENU_NOTHING'))
    add('HOPE_FORMS', house, 'HopeVariantsText', 'Hope')
    add('HOPE_ABILITIES', house, 'HopeAbilitiesText', 'Hope')
    add('HOPE_SPECIAL', house, 'HopeSpecialPokemonText', 'Hope')
    add('FAITH', house, 'FaithText', 'Faith')
    add('MOM_FIRST_BADGE', HOME, 'MomFirstBadgeText', 'Mom')
    return script.rows


def generate(source):
    rows = import_story(source)
    rev = subprocess.check_output(['git', '-C', source, 'rev-parse', 'HEAD'], text=True).strip()
    assert len(set(r[0] for r in rows)) == len(rows)
    cap = max(len(row[-1].encode()) for row in rows) + 1
    banner = f'// Generated by tools/story_text.py from IslandWalker {rev}.'
    hdr = [banner, '#pragma once', '', '// IDs follow scene order. The comments give the source and nameplate.',
           'typedef enum LineId {', '    LINE_NONE = 0,']
    data = [banner]
    last = None
    for key, path, label, speaker, text in rows:
        if path != last:
            hdr.extend(['', f'    // {path}.asm'])
            last = path
        nameplate = ' - ' + speaker if speaker else ''
        hdr.append(f'    {"LINE_" + key + ",":<30} // {label}{nameplate}')
        data.append('    [LINE_' + key + '] = {' + (json.dumps(speaker) if speaker else 'NULL') + ',')
        paragraphs = text.split('\n')
        for i, paragraph in enumerate(paragraphs):
            part = ('\n' if i else '') + paragraph
            data.append('        ' + json.dumps(part, ensure_ascii=False))
        data[-1] += '},'
    hdr.extend(['', '    LINE_COUNT', '} LineId;', '',
                '// UTF-8 byte capacity for the longest unexpanded line, including the terminator.',
                f'enum {{ STORY_TEXT_CAPACITY = {cap} }};', '',
                '// Expand {PLAYER} and {MON} before wrapping. Newlines mark paragraphs.',
                '// LINE_NONE and unknown IDs yield an empty string with no speaker.',
                'const char *story_text(int id);',
                '// NULL for signs, narration, menus and announcements.',
                'const char *story_speaker(int id);'])
    print(len(rows), 'passages,', sum(len(r[-1].encode())+1 for r in rows),
          'text bytes,', cap, 'bytes for the longest unexpanded line with terminator')
    return {'story_text.h': '\n'.join(hdr) + '\n', 'story_text_lines.inc': '\n'.join(data) + '\n'}


def main():
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument('source', nargs='?', type=Path, default=Path.home() / 'IslandWalker')
    args.add_argument('--check', action='store_true')
    opts = args.parse_args()
    for name, text in generate(opts.source).items():
        path = OUT / name
        if opts.check:
            if path.read_text(encoding='utf-8') != text:
                raise SystemExit('Out of date: ' + name)
        else:
            path.write_bytes(text.encode('utf-8'))


if __name__ == '__main__':
    main()
