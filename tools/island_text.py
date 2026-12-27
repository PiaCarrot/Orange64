"""Build the English IslandWalker field scripts, with a ROM-resident line index.

Run python3 tools/island_text.py ~/IslandWalker [--check]. Input is an
IslandWalker source tree, not the Editor or the N64 filesystem directory.
"""
from argparse import ArgumentParser
from dataclasses import dataclass
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[1]
REVISION = 'dc2ab13c3a1f7d349097b45c83136dbdfd1a9dcd'
AREAS = dict(VALENCIA='ValenciaIsland', ROUTE='Route49', NORTH='Route49North',
             TANGELO='TangeloIsland', ROUTE50='Route50', ROUTE51='Route51',
             JUNGLE='TangeloJungle', ROUTE52='Route52', MIKAN='MikanIsland',
             RANCH='MikanRanch', THICKET='MikanThicket', ALTERING_CAVE='AlteringCave',
    ROUTE53='Route53',
    ROUTE54='Route54',
    MANDARIN='MandarinNorth',
    ROUTE68_SOUTH='Route68South',
    MILLSWEET='MillsweetCamp',
    SUNBURST='SunburstIsland',
    CRYSTAL_1F='CrystalCave1F',
    CRYSTAL_B1F='CrystalCaveB1F',
    CRYSTAL_GATE='CrystalCaveGate',
    CRYSTAL_B2F='CrystalCaveB2F',
    CRYSTAL_TREASURE='CrystalCaveB2FTreasureRoom',
    ROUTE55='Route55',
    ROUTE55_COVE='Route55Cove',
    PINKAN='PinkanIsland')
ROOMS = dict(
    IVY_HOUSE='IvysHouse', POKECENTER_2F='Pokecenter2F', TRADE_CENTER='TradeCenter',
    COLOSSEUM='Colosseum', TIME_CAPSULE='TimeCapsule',
    TANGELO_NORTH_HOUSE='TangeloIslandNorthHouse', TANGELO_EAST_HOUSE='TangeloIslandEastHouse',
    TANGELO_WEST_HOUSE='TangeloIslandWestHouse', TANGELO_SOUTH_HOUSE='TangeloIslandSouthHouse',
    TANGELO_CENTER='TangeloIslandPokecenter1F', TANGELO_MART='TangeloIslandPokemart',
    ROUTE_51_GATE='TangeloJungleRoute51Gate', ROUTE_51_GATE_2F='TangeloJungleRoute51Gate2F',
    ROUTE_52_GATE='TangeloJungleRoute52Gate', ROUTE_52_GATE_2F='TangeloJungleRoute52Gate2F',
    JUNGLE_HOUSE='TangeloJungleHouse', ROUTE_52_CENTER='Route52Pokecenter1F',
    MIKAN_CENTER='MikanIslandPokecenter1F', MIKAN_MART='MikanIslandPokemart',
    MIKAN_HOUSE='MikanIslandHouse', BERRY_MASTER_HOUSE='MikanIslandBerryMasterHouse',
    MIKAN_GYM='MikanGym', RANCH_BARN='MikanRanchBarn', RANCH_HOUSE='MikanRanchHouse',
    ARIAS_HOUSE='AriasHouse', THICKET_HOUSE='MikanThicketHouse', CISSYS_HOUSE='CissysHouse',
    ROUTE_53_GATE='MikanIslandRoute53Gate1F', ROUTE_53_GATE_2F='MikanIslandRoute53Gate2F',
    ABANDONED_HOUSE='AbandonedHouse',
    MANDARIN_HOUSE='MandarinNorthHouse',
    CUT_MASTER_HOUSE='MandarinNorthCutMasterHouse',
    NAME_RATER_HOUSE='MandarinNorthNameRaterHouse',
    MANDARIN_CENTER='MandarinNorthPokecenter1F',
    MANDARIN_MART='MandarinNorthPokemart',
    RADIO_B1='RaticateRadioB1F',
    RADIO_B2='RaticateRadioB2F',
    RADIO_LOBBY='RaticateRadioLobby',
    MILLSWEET_LAB='MillsweetLab',
    MAGIKARP_HOUSE='MillsweetMagikarpHouse',
    SUNBURST_CENTER='SunburstIslandPokecenter1F',
    MATEOS_HOUSE='MateosHouse',
    GLASSBLOWERS_HOUSE_1='GlassBlowersHouse1',
    GLASSBLOWERS_HOUSE_2='GlassBlowersHouse2',
    CURIO_SHOP='CurioShop',
    SUNBURST_HOUSE='SunburstHouse',
    ROUTE_55_MANIACS_HOUSE='Route55ManiacsHouse',
    PINKAN_HOUSE='PinkanHouse')

from world import eastern_maps
EAST_FIELDS=eastern_maps.fields()
EAST_SCRIPTS=set(EAST_FIELDS.values())|set(eastern_maps.ROOMS.values())
AREAS.update(EAST_FIELDS)
ROOMS.update(eastern_maps.ROOMS)
STANDARD = '''NurseMorn NurseDay NurseEve NurseNite NurseAskHeal NurseTakePokemon
NurseReturnPokemon NurseGoodbye NursePokerus DifficultBookshelf PictureBookshelf
MagazineBookshelf MerchandiseShelf LookTownMap Window TV TrashCan PokecenterSign
MartSign Pokecenter2FSign'''.split()
COMMON = '''FruitBearingTree HeyItsFruit ObtainedFruit FruitPackIsFull NothingHere
RepelWoreOff PlayerFoundItem UseCut CutNothing UsedSurf CantSurf AlreadySurfing
AskSurf UseHeadbutt AskHeadbutt HeadbuttNothing UseRockSmash MaySmash AskRockSmash MayPassWhirlpool AskWhirlpool UseWhirlpool
UseDig CantUseDig AskDigSpot DigSpotNeedDig DigSpotAlreadyDug RodBite RodNothing
AskCut CanCut FoundItem CantCarryItem ReceivedItem PutItemInPocket PocketIsFull
MartHowMany MartFinalPrice NothingToSell MartSellHowMany MartSellPrice MartWelcome
MartThanks MartNoMoney MartPackFull MartCantBuy MartComeAgain MartAskMore MartBought
AskGiveNickname BadgeRequired UsedDive CantDive CanDive AskDiveDown AskDiveUp
UseWaterfall HugeWaterfall AskWaterfall AlreadyUsingStrength UseStrength MoveBoulder
AskStrength BouldersMove BouldersMayMove'''.split()
LOCAL = [('engine/games/target_practice','SentaPracticeScript'),
         ('engine/games/wave_race','WaveRaceInvite')]
MENUS = [
    ('IvysHouse','.HopeTeacherMenuData','HopeMenu'),
    ('MikanIslandBerryMasterHouse','.MenuData','BerryGDMenu'),
    ('MikanIslandBerryMasterHouse','.ColorNames','BerryGDColors'),
    ('MikanRanchHouse','.MenuData','RanchBreeds'),
]


def blocks(text):
    """Global text labels and named local data blocks, in source order."""
    parts = re.split(r'(?m)^([.\w]+)::?[ \t]*(?:;.*)?$', text)
    return dict(zip(parts[1::2], parts[2::2]))


class Source:
    def __init__(self, root):
        self.root=root
        self.cache={}

    def text(self, path):
        if path.startswith('maps/') and path[5:] in EAST_SCRIPTS:
            return eastern_maps.map_script(self.root,path[5:])
        return (self.root/(path+'.asm')).read_text(encoding='utf-8-sig')

    def file(self, path):
        if path not in self.cache:
            raw=self.text(path)
            self.cache[path]=(dict(eastern_maps.labels(raw))
                              if path.startswith('maps/') and path[5:] in EAST_SCRIPTS
                              else blocks(raw))
        return self.cache[path]

    def scripts(self):
        for name in (*AREAS.values(), *ROOMS.values()):
            path='maps/'+name
            for label,data in self.file(path).items():
                locale=re.match(r'\s*text_localized (InterfaceText\d+)',data)
                if locale:
                    data=self.file('data/text/languages/interface')[locale[1]+'_english']
                if data.lstrip().startswith('text_localized_table '):
                    table=data.split()[1]
                    en=re.search(r'locale_dba LANGUAGE_ENGLISH,\s*(\w+)',
                                 self.file('data/text/maps/route51')[table])[1]
                    data=self.file('data/text/maps/route51/english')[en]
                if data.lstrip().startswith('text ') or (name in EAST_SCRIPTS and
                                                       data.lstrip().startswith('text_ram ')):
                    yield path, label if label[0]!='.' else name+'_'+label[1:], data
        for path, match in [('data/text/std_text', {k+'Text' for k in STANDARD}),
                            ('engine/events/overworld', {'SkyMonScriptText','DepthsMonScriptText'}),
                            ('engine/phone/scripts/faith', {'FaithOfferNumberText','FaithRegisteredNumberText',
                                                            'FaithPhoneFullText'})]:
            entries=self.file(path)
            assert match<=entries.keys(), (path,match-entries.keys())
            for label,data in entries.items():
                if label in match:
                    yield path,label,data
        path='data/events/npc_trade_text'
        for label,data in self.file(path).items():
            if label.startswith('CharlieTrade') and label.endswith('Text'):
                yield path,label,data
        path='data/text/pokescan'
        for tag in ('Introduction','NeedMore','Reward','Instructions'):
            key='PokeScanText'+tag
            yield path,key,self.file(path)[key+'_english']
        for path,scope in LOCAL:
            for label,data in self.file(path).items():
                if data.lstrip().startswith('text '):
                    assert label[0]=='.'
                    yield path,scope+'_'+label[1:],data
        path='maps/PlayersHouse1F'
        for label in ('RotomFormChangeSucceededText','RotomFormChangeFailedText'):
            yield path,label,self.file(path)[label]
        for path in ('engine/events/millsweet_fishing','engine/events/incubator'):
            for label,data in self.file(path).items():
                locale=re.match(r'\s*text_localized (InterfaceText\d+)',data)
                if locale: yield path,label,self.file('data/text/languages/interface')[locale[1]+'_english']
        shared={f'_{k}Text' for k in COMMON}
        for i in range(1,4):
            path=f'data/text/common_{i}'
            for label,data in self.file(path).items():
                if label not in shared: continue
                shared.remove(label)
                m=re.search(r'text_localized (InterfaceText\d+)',data)
                if m:
                    data=self.file('data/text/languages/interface')[m[1]+'_english']
                # Common messages have an initial underscore on the actual
                # text label. The scripts call the identically named stub.
                yield path,label[1:],data
        assert not shared, shared
        for name,label,key in MENUS:
            words=re.findall(r'"([^"]+)@"',self.file('maps/'+name)[label])
            assert len(words)==(6 if label=='.ColorNames' else 4)
            for i,word in enumerate(words,1):
                yield 'menus/'+name,f'{key}_{i}',f'text "{word}"\ndone'


HEADER = """#pragma once
#include <stdbool.h>

// English labels from the original GBC scripts. Menu choices are one-based.
typedef enum IslandLine {
    ISLE_NONE = 0,
"""
END = """    ISLE_COUNT
} IslandLine;

// Text contains intentional paragraph breaks only. A blank speaker requests
// an unlabelled message box. Use extra for the named buffer in the comments.
// A few shared shop/item strings use multiple fields separated by '\\n'.
bool island_read(IslandLine line,char *text,unsigned capacity,char speaker[24],
                 const char *player,const char *extra);

// A speaker change or a long passage can have a continuation. Follow it
// before asking a question or advancing the script. Ends with ISLE_NONE.
IslandLine island_next(IslandLine line);

// area is the outdoor map ID from world.h. room is ROOM_OUTSIDE outdoors.
// Object or bg_event index is 1-based, including hidden and conditional rows.
// Special scripts must still check their own flags before using these lines.
IslandLine island_default(int area,int room,bool bg,unsigned index);
// The three original trainer texts, for ordinary trainer objects only.
enum { ISLE_SEEN=0, ISLE_BEATEN=1, ISLE_AFTER=2 };
IslandLine island_trainer(int area,int room,unsigned index,unsigned phase);
"""


def header(entries):
    lines=[HEADER]
    previous=''
    for path,label,info in entries:
        if path!=previous:
            lines.append(f'\n    // {path}\n')
            previous=path
        lines.append(f'    ISLE_{label},'+(' // '+info if info else '')+'\n')
    return ''.join(lines)+END


# Only names of characters who are speaking belong on the upper plate.
# Expository text, menu prompts, item boxes and signposts have no speaker.
PLATES = {
    'Route53Jenny':'Officer Jenny','Route53Cooltrainer':'Trainer','MandarinNorthCooltrainer':'Trainer',
    'MandarinNorthTeacher':'Teacher','MandarinNorthPokefanF':'Granny','MandarinNorthZorua':'Zorua',
    'MandarinNorthHouseRocker':'Rocker','MandarinNorthCutMaster':'Cut Master',
    'MandarinNorthMartCooltrainer':'Trainer','MandarinNorthPokecenter1FPCGuy':'PC Guy',
    'MandarinNorthPCBugCatcherF':'Bug Catcher','RaticateRadioLobbyReceptionist':'Receptionist',
    'RaticateRadioB1FLooker':'Looker','RaticateRadioB1FNamba':'Dr. Namba',
    'MillsweetCampFisher':'Fisher','MillsweetLabQuackenpoker':'Prof. Quackenpoker',
    'MillsweetLabIncubatorIntro':'Prof. Quackenpoker','MagikarpLengthRater':'Angler',
    'MillsweetDisablePond':'Angler','MillsweetEnablePond':'Angler',
    'SunburstLass':'Lass','SunburstGlassblower':'Glassblower','SunburstHouseCooltrainer':'Trainer',
    'SunburstIslandPokecenter1FGameboyKid':'Youngster',
    'SunburstIslandPokecenter1FPCGuy':'PC Guy','SunburstIslandPokecenter1FPCGirl':'PC Girl',
    'MateoScript':'Mateo','GlassBlower1':'Glassblower','AlreadyGotCharcoal':'Glassblower',
    'CrystalCaveGateGlassBlower':'Glassblower','AlreadyGotHardStone':'Glassblower',
    'CrystalCave1FMateo':'Mateo','CrystalCaveB1FBrock':'Brock','CurioShopOwner':'Shopkeeper',
    'Route55Lorelei':'Prima','Route55GemManiac':'Gem Maniac','Route55GourmetManiac':'Gourmet',
    'Route55RuinManiac':'Ruin Maniac','Route55ManiacHouseOwner':'Owner',
    'PinkanHouseOfficer':'Officer',
    'ValenciaYoungster':'Youngster', 'ValenciaTechnology':'Fisher',
    'ValenciaLass':'Lass', 'ValenciaCross':'???', 'ASIvy':'Professor Ivy',
    'ValenciaCooltrainer':'Cool Trainer', 'Route49Lorelei':'Prima',
    'Route49NorthLass':'Lass', 'TangeloBallGuy':'Ball Guy', 'BerrySeller':'Berry Seller',
    'TraceyTangelo':'Tracey', 'TangeloMarill':'Marill', 'TangeloRocket':'Rocket Grunt',
    'TangeloTracey':'Tracey', 'Route50Cooltrainer':'Cool Trainer',
    'Route51Youngster':'Youngster', 'Route51Hiker':'Hiker',
    'TangeloJungleCross':'Cross', 'TangeloJungleCaterpie':'Bug Catcher',
    'TangeloOfficer':'Officer Jenny', 'MikanGranny':'Granny Nagle',
    'MikanKimono':'Kimono Girl', 'MikanBlackbelt':'Black Belt', 'MikanSwimmer':'Swimmer',
    'MikanRanchRancher':'Rancher', 'MikanRanchMiltank':'Miltank', 'MikanRanchTauros':'Tauros',
    'Hope':'Hope', 'Faith':'Faith', 'Text_MysteryGift':'Delivery Guy',
    'Text_':'Receptionist', 'TangeloNorthHouseOfficer':'Officer Jenny',
    'TangeloEastHouseGentleman':'Gentleman', 'TangeloEastHouseLass':'Lass',
    'TangeloWestHouseOldman':'Grampy', 'TangeloWestHouseSidequest':'Grampy',
    'TangeloWestHouseCooltrainer':'Granddaughter', 'CyndaquilGift':'Gentleman',
    'TangeloIslandPokecenter1FYoungster':'Youngster',
    'TangeloIslandPokecenter1FLittleGirl':'Little Girl',
    'TangeloIslandPokecenter1FPCGuy':'PC Guy', 'TangeloIslandMartCooltrainer':'Cool Trainer',
    'TangeloIslandMartBugCatcher':'Bug Catcher',
    'TotodileGift':'Fishing Guru', 'TotodileTangeloText2':'Fishing Guru',
    'BugCatcherSimon':'Bug Catcher Simon', 'MikanIslandPokecenter1FPCGuy':'PC Girl',
    'MikanIslandPCSailor':'Sailor', 'MikanIslandPCPokefan':'Pokéfan',
    'MikanIslandMartSwimmer':'Swimmer', 'MikanFishingPoleCrafter':'Pat',
    'MikanBerryMasterWife':"Berry Master's Wife", 'MikanBerryMaster':'Berry Master',
    'MikanBerryGD':"Berry Master's Grandkid",
    'MikanGymGuide':'Gym Guide', 'MikanGymMaleGuard':'Guard', 'MikanGymFemaleGuard':'Guard',
    'Cissy':'Cissy', 'MikanGymSenta':'Senta', 'MikanRanchBarnMiltank':'Miltank',
    'MikanRanchBarnTauros':'Tauros', 'MikanRanchMooMooSeller':'Milk Seller',
    'MikanRanchHouse':'Ranch Owner', 'Aria':'Aria', 'Gossip':'Aria',
    'ChikoritaGift':'Flower Girl', 'ChikoritaMikanText2':'Flower Girl',
    'Senta':'Senta', 'Nurse':'Nurse', 'CharlieTrade':'Charlie', 'PokeScan':'Charity',
    'WaveRace':'Cissy', 'Mart':'Clerk'
}
SPECIAL_PLATES = {
    'TangeloWestHouseOldmanText2':'Granddaughter','TangeloWestHouseOldmanText3':'Granddaughter',
    'TangeloWestHouseSidequestText7':'Granddaughter','TangeloWestHouseSidequestText8':'Granddaughter',
    'TangeloWestHouseSidequestText9':'Granddaughter','TangeloWestHouseSidequestText11':'Granddaughter',
    'TraceyTangeloCenterText1':'???', 'TraceyTangeloCenterText2':'???',
    'FaithRegisteredNumberText':'', 'FaithPhoneFullText':'',
    'MakePokeblockFromBerry_ConfirmText':"Berry Master's Grandkid",
    'MakePokeblockFromBerry_NotBerryText':"Berry Master's Grandkid",
    'MikanFishingPoleCrafterText5':'', 'MikanRanchHouseNoRoomText':'',
    'MartBoughtText':'','MartPackFullText':'', 'MikanGrannyNoRoomText':'Granny Nagle',
}
TAGS = {s:s.title() for s in ('???','PRIMA','TRACEY','MARILL','LAPRAS','CROSS','HOPE',
                             'FAITH','GENTLEMAN','CATERPIE','CISSY','SENTA','LUNA','ARIA','CHARITY',
                             'MATEO','BROCK','LOOKER','GROWLITHE','VOLTORB','POLIWAG','GRIMER',
                             'MARISSA','MAGIKARP','BUTCH','CASSIDY','YELLOW')}
TAGS.update({'<№>.1000':'No. 1000','CRYSTAL ONIX':'Crystal Onix',"FARFETCH'D":"Farfetch'd"})
TAGS.update(DANNY='Danny',RANGI='Rangi',JENNY='Officer Jenny',IVY='Professor Ivy', OAK='Professor Oak')
TRAINER_CLASS = {'YOUNGSTER':'Youngster','LASS':'Lass','BEAUTY':'Beauty','FISHER':'Fisher',
                 'ATHLETE':'Athlete','SCIENTIST':'Scientist','GRUNTM':'Agent','GRUNTF':'Agent',
                 'SWIMMERF':'Swimmer','SWIMMERM':'Swimmer',
                 'SAILOR':'Sailor','BIRD_KEEPER':'Bird Keeper','MODEL':'Model',
                 'SIGHTSEERF':'Sightseer','SIGHTSEERM':'Sightseer','DIVER_MALE':'Diver','HIKER':'Hiker',
                 'COOLTRAINERM':'Cool Trainer','COOLTRAINERF':'Cool Trainer',
                 'BOARDER':'Boarder','LASS_NAVEL':'Lass',
                 'BUG_CATCHER':'Bug Catcher','BUG_CATCHER_F':'Bug Catcher'}
EXTRA = {
    **{f'Route55{k}ManiacOfferText':'price' for k in ('Gem','Gourmet','Ruin')},
    'ReceivedAltStarterText':'starter', 'MikanBlackbeltDebugText':'chain',
    'PokeScanTextNeedMore':'number still needed', 'HeyItsFruitText':'fruit',
    'ObtainedFruitText':'fruit', 'PlayerFoundItemText':'item', 'FoundItemText':'item',
    'ReceivedItemText':'item', 'PutItemInPocketText':'item, pocket',
    'PocketIsFullText':'pocket', 'MartFinalPriceText':'quantity, item, price',
    'MartSellPriceText':'price', 'MartBoughtText':'price, item',
    'AskGiveNicknameText':'species',
    'MakePokeblockFromBerry_ConfirmText':'berry',
    **{k+'Text':'Pokemon' for k in ('UseCut','UsedSurf','UsedDive','UseWaterfall',
                                     'UseDig','UseRockSmash','UseWhirlpool','UseHeadbutt','UseStrength','MoveBoulder')},
}


PLATES.update({
    'FukuharaTracey':'Tracey','MtNavelCross':'Cross',
    'Route56EastNPC1':'Sightseer','Route59NPC1':'Sightseer',
    'SevenGrapefruitsNPC1':'Bug Catcher','SevenGrapefruitsNPC2':'Teacher',
    'SevenGrapefruitsNPC3':'Snorlax','NavelIslandNPC1':'Lass','NavelIslandNPC2':'Twin',
    'NavelIslandMartLass':'Lass','NavelIslandPokecenter1FPCGirl':'PC Girl',
    'NavelIslandPokecenter1FBoarder':'Boarder','NavelGymGuide':'Gym Guide',
    'NavelGymDanny':'Danny','NavelSummitDanny':'Danny','NavelUpperStationRangi':'Rangi',
    'NavelLowerStationBoard':'Attendant','NavelUpperStationBoard':'Attendant',
    'NavelCableLocked':'Attendant',
})
SPECIAL_PLATES.update(NavelGymDanny_Badge='',NavelSummitDanny_Introduction='???')
EXTRA['FukuharaCelebiTimeTravelText']='nickname'

def speaker(path,label,trainers):
    if 'Gate_MapEvents_' in label:return 'Officer Jenny'
    if label in SPECIAL_PLATES: return SPECIAL_PLATES[label]
    if label in trainers: return trainers[label]
    if path.startswith('menus/') or 'Sign' in label: return ''
    if 'Gate' in label and not label.startswith('CrystalCave'):
        for key,value in [('Jenny','Officer Jenny'), ('Sightseer','Sightseer'),
                         ('BugCatcher','Bug Catcher'), ('Lass','Lass'), ('Youngster','Youngster')]:
            if key in label: return value
        return ''
    return next((v for k,v in PLATES.items() if label.startswith(k)),'')


HEADINGS={
    'FukuharaNo4WarningSignText':{'FUKUHARA ISLAND'},
    'NavelIslandSignpost_3Text':{'LEADER: DANNY'},
    'IvysLabSignText':{'IVY RESEARCH'},'ValenciaIslandSignText':{'IVY RESEARCH'},
    'MikanIslandGymSignText':{'LEADER: CISSY'},'TangeloWestHouseLedgerText':{"TODAY'S CHORES"},
    'CissyUnbeatenSignText':{'CERTIFIED TRAINERS','CROSS'},
    'CissyBeatenSignText':{'CERTIFIED TRAINERS','CROSS','TRACEY'},
    # Keep the shot allowance together on the next two-line dialogue page.
    'SentaPracticeScript_Rules':{'First 10 targets, then 15, then 20!'},
}
KEEP_CASE={'OK','PC','GS','UFO','TV','PP','HM','TM','SELECT'}
COMMON_WORDS=set('''ABILITIES ABILITY AIDES BATTLE BERRIES BURN CHAMPION FORMS ITEMS MORNING
NIGHT PHONE REGIONAL SPECIAL SPLASH SURFING TRAINER TRAINERS TYPE WILD'''.split())


def field_case(text):
    """Convert GBC emphasis to the name and sentence casing used in field dialogue."""
    def word(m):
        v=m[0]
        if v in KEEP_CASE: return v
        if v in COMMON_WORDS and m.start() and text[:m.start()].rstrip()[-1:] not in ('.','!','?'):
            return v.lower()
        return v.title()
    return re.sub(r'\b[A-Z]{2,}s?\b',word,text)


def normalize(text):
    """Expand the GBC character map and use the N64 font's casing."""
    text=text.replace('<PLAYER>','\x01').replace('<CODE>','\x02').replace('<№>','No')
    text=text.replace('↑','Up:').replace('↓','Down:').replace('→','Right:')
    # The HUD draws the Poké Dollar sign for the ASCII dollar token.
    for a,b in [('#GEAR','Pokégear'),('¥','$'),('←','<-'),('…','...'),('“','"'),('”','"'),
                ('POKéMON','Pokémon'),('POKéSCAN','PokéScan'),('#MON','Pokémon'),
                ('#BLOCK','Pokéblock'),('#DEX','Pokédex'),('# BALLS','Poké Balls'),
                ('# BALL','Poké Ball'),('#BALL','Poké Ball'),('# MART','Poké Mart'),
                ('POKé BALL','Poké Ball'),('GAMEBOY','Game Boy'),('ITEMFINDER','Itemfinder'),
                ('PROF.IVY','Prof. Ivy'),('No.1','No. 1'),('No.2','No. 2'),
                ('(S)','(s)'),('TRAINER TIPS','Trainer Tips'),('CERTIFIED TRAINERS','Certified Trainers'),
                ('REGIONAL FORMS','Regional Forms'),('SPECIAL Pokémon','Special Pokémon'),
                ('TODAY\'S CHORES',"Today's Chores"),('POKé','Poké'),
                ('CHARIOTS OF THE','Chariots of the'),('Hmm? what','Hmm? What')]:
        text=text.replace(a,b)
    text=field_case(text)
    text=re.sub(r'\s+([.,?!])',r'\1',text) if '...' not in text else text
    text=re.sub(' +',' ',text).strip(' ')
    assert text and re.fullmatch('[\x01-\x04 -~é]+',text), repr(text)
    assert not re.search('[#@{}>]',text), text
    return text


def paragraphs(label,body,constants):
    text=''
    count=0
    for source in body.splitlines():
        line=source.partition(';')[0].strip()
        if not line: continue
        op,_,value=line.partition(' ')
        if op in ('done','prompt','text_end'): break
        if op=='text_start': continue
        if op in ('text_ram','text_decimal','deciram'):
            count+=1
            text+=chr(1+count)
            continue
        assert op in ('text','line','cont','para'),(label,line)
        s=re.fullmatch(r'"([^"]*)"', value.strip())[1].rstrip('@')
        s=re.sub(r'\{d:(\w+)\}', lambda m:str(constants[m[1]]),s)
        if op=='para' or (op in ('line','cont') and text.rsplit('\n',1)[-1] in HEADINGS.get(label,())):
            text+='\n'
        elif op in ('line','cont'):
            if text.endswith('-'):
                if not text.endswith(('hot-','fruit-')) and not s.startswith('type'):
                    text=text[:-1]
            else:
                text+=' '
        text+=s
    else:
        raise ValueError(f'Unterminated text at {label}')
    expected=len(EXTRA[label].split(',')) if label in EXTRA else 0
    assert count==expected,(label,count)
    return text.split('\n')


@dataclass
class Passage:
    source: str
    label: str
    speaker: str
    text: str
    more: str=''

    @property
    def maximum(self):
        """At most 15 bytes for the player and 31 per extra argument."""
        return len(self.text.encode())+self.text.count('\x01')*14+sum(
            self.text.count(chr(i))*30 for i in range(2,5))

    @property
    def info(self):
        s=self.speaker
        if '\x02' in self.text and self.label not in EXTRA: s+= ' / extra: agent number'
        if self.label in EXTRA: s+=(' / ' if s else '')+'extra: '+EXTRA[self.label]
        if self.more: s+=(' / ' if s else '')+'continued'
        return s


def passages(src,trainers):
    main=[]
    tail=[]
    rules=src.text('engine/games/target_practice')
    constants={k:int(n) for k,n in re.findall(r'(?m)^DEF (PRACTICE_\w+) EQU (\d+)\b',rules)}
    constants['PRACTICE_PERFECT']=sum(constants[f'PRACTICE_TARGETS_{n}'] for n in range(1,4))
    for path,label,body in src.scripts():
        if label.startswith(('Route56EastTracey','Route56EastSpot')):continue
        plate=speaker(path,label,trainers)
        parts=[]
        lines=paragraphs(label,body,constants)
        if label=='FukuharaTraceyRoute56Text':
            lines=["The east exit leads to Route 56.", "Surf across the bay and you'll see the gate to Kinnow Island."]
        if label=='CissyAfterBattleText':
            # The N64 race opens with Scald. Keep the Champion rematch
            # separate so players can find the race on their first visit.
            lines.append("Until then, come see me for a Wave Race!")
        for i,text in enumerate(lines):
            if label=='LaprasText' and i>0: plate=''
            tag,colon,words=text.partition(': ')
            if colon and tag in TAGS:
                plate=TAGS[tag]
                text=words
            text=normalize(text)
            if parts and parts[-1].speaker==plate:
                piece=parts[-1]
                old=piece.text
                piece.text+='\n'+text
                if piece.maximum<=712: continue
                piece.text=old
            key=label if not parts else f'{label}_Part{len(parts)+1}'
            if parts: parts[-1].more=key
            piece=Passage(path,key,plate,text)
            assert len(plate.encode())<=23 and piece.maximum<=712,(key,plate,piece.maximum)
            parts.append(piece)
        main.append(parts[0])
        tail.extend(parts[1:])
    main.extend(tail)
    # Append engine prompts after the existing map and continuation IDs.
    path='engine/events/pokeblocks'
    for tag in ('ConfirmText','NotBerryText'):
        key='MakePokeblockFromBerry_'+tag
        words=paragraphs(key,src.file(path)['.'+tag],{})
        main.append(Passage(path,key,speaker(path,key,trainers),'\n'.join(map(normalize,words))))
    assert len(main)==len({p.label for p in main})
    return main


# A few scripts begin with a conditional jump, helper command or an event
# controlled by a coordinate. Use the first ordinary interaction, with
# branching and any change to the world state left to the story script.
OVERRIDES={
    'TangeloBerrySellerScript':'MartWelcomeText',
    'TangeloNorthHouseOfficerScript':'TangeloNorthHouseOfficerJennyText1',
    'TangeloWestHouseOldmanScript':'TangeloWestHouseOldmanText',
    'MikanGymCissyScript':'CissyBeforeBattleText',
    'AlteringCaveFeederScript':'AlteringCaveStrangeDeviceText',
    'CableClubFriendScript':'Colosseum_FriendReadyText',
    'NavelSummitDanny':'NavelSummitDanny_Gift',
    'NavelGymDanny':'NavelGymDanny_Challenge',
    'NavelGymGuide':'NavelGymGuide_Advice',
    'NavelGymCableCar':'NavelGymCableCar_LockedText',
    'FukuharaTraceyTalkScript':'FukuharaTraceyChallengeText',
    'FukuharaOldAmberScript':'FukuharaOldAmberPromptText',
    'NavelLowerStationBoard':'NavelLowerStationBoard_Prompt',
    'NavelUpperStationBoard':'NavelUpperStationBoard_Prompt',
    'Charlie':'CharlieTradeIntroText',
}
STUBS={
    'MillsweetPondAnglerScript':'MillsweetCampFisher2Text',
    'StrengthBoulderScript':'BouldersMayMoveText','DifficultBookshelfScript':'DifficultBookshelfText',
    'MonSkyScript':'SkyMonScriptText', 'MonDepthsScript':'DepthsMonScriptText',
    'SmashRockScript':'MaySmashText', 'PokecenterNurseScript':'NurseDayText',
    'PokeScanAideScript':'PokeScanTextIntroduction', 'SentaPracticeScript':'SentaPracticeScript_InviteText',
}
IGNORE={'FukuharaF2CelebiNothing','FukuharaNo4BF1BloodMoonScript',
        'FukuharaPastUrsaluna','NavelDockedCar',
        'MandarinNorthMoveReminder','MandarinNorthNameRater','PinkanJennyTalkScript',
        'ObjectEvent','Pokecenter2FLinkRecordSign','TradeCenterConsoleScript',
        'ColosseumConsoleScript','MikanRanchCombatScript','MikanRanchBlazeScript','MikanRanchAquaScript'}


def entry(script,body):
    if script in OVERRIDES: return OVERRIDES[script]
    if script in IGNORE: return ''
    if script.endswith('Binoculars'): return script+'DayText'
    head=body.strip().split()
    if not head: raise ValueError(script)
    if head[0]=='fruittree': return 'FruitBearingTreeText'
    if head[0] in ('itemball','digspot','shelldigspot','hiddenitem','mysteriousshell'):
        return ''
    if 'pokemart ' in body: return 'MartWelcomeText'
    m=re.search(r'(?m)^\s*(?:jumptext(?:faceplayer)?|writetext|farwritetext|jumpstd|farsjump)\s+(\w+)',body)
    if m:
        key=m[1].replace('BlackbeltDebugText','BlackbeltText')
        return STUBS.get(key,key)
    raise ValueError((script,body[:90]))


def trainer_phases(raw,script,body):
    # Follow the actual post-battle script. Marlene's follow-up has no
    # "After" suffix, and every Mt. Navel trainer reuses .Seen/.Beaten/.Chat.
    args=body.strip().split('\n')[0].partition(' ')[2]
    cls,who,_,seen,beaten,_,post=map(str.strip,args.split(','))
    local=re.split(r'(?m)^\w+::?',raw.split('\n'+script+':',1)[1],maxsplit=1)[0]
    follow=local.split('\n'+post+':',1)[1]
    after=re.search(r'(?m)^\s*(?:jumptext(?:faceplayer)?|writetext)\s+([.\w]+)',follow)[1]
    trio=tuple(script+'_'+v[1:] if v.startswith('.') else v for v in (seen,beaten,after))
    if cls in ('GRUNTM','GRUNTF'): plate='Rocket Grunt'
    elif cls=='SCIENTIST': plate='Scientist'
    else:
        # Newer party constants include the trainer class before the name.
        name='Javier' if who=='JAVI' else who.rsplit('_',1)[-1].title()
        plate=TRAINER_CLASS[cls]+' '+name
    return trio,plate


def field_map(src):
    maps={}
    trainers={}
    phases=[]
    for room,names in enumerate((AREAS,ROOMS)):
        for id_,name in names.items():
            key='AREAS+ROOM_'+id_ if room else id_
            table=maps[key]=[[],[]]
            path='maps/'+name
            labels=src.file(path)
            raw=src.text(path)
            # person_event uses sprite,z,x instead of x,z,sprite. The
            # scripts occupy the same column and share one object index.
            for kind,row in re.findall(r'(?m)^\s*(bg_event|person_event|object_event)\s+([^;\n]+)',raw):
                fields=[x.strip() for x in row.split(',')]
                bg=kind=='bg_event'
                assert len(fields)==(4 if bg else 13), (name,row)
                script=fields[3 if bg else 11]
                if id_=='ROUTE56_EAST' and not table[bg]:
                    # Reserve the first object and sign indices without
                    # emitting a conversation or moving any later IDs.
                    table[bg].append(('unused',None))
                    continue
                if name in EAST_SCRIPTS and script.startswith('.'):
                    script=name+'_MapEvents_'+script[1:]
                body=labels.get(script,'')
                if body.lstrip().startswith('trainer '):
                    trio,plate=trainer_phases(raw,script,body)
                    for label in trio: trainers[label]=plate
                    phases.append(trio)
                    default=trio[0]
                else:
                    if name=='NavelGym' and bg:
                        default='NavelGymSwitch_LockedText'
                    elif name in EAST_SCRIPTS and (local:=re.search(
                            r'(?m)^\s*(?:jumptext(?:faceplayer)?|writetext)\s+\.(\w+)',body)):
                        # The gate's local objects and lines share MapEvents scope.
                        stem=script.rsplit('_',1)[0] if '_MapEvents_' in script else script
                        default=stem+'_'+local[1]
                    else:
                        default=entry(script,body)
                table[bg].append((script,default))
    assert len(phases)==77, len(phases)
    return maps,trainers,phases


def lookup(maps,phases,pieces):
    valid={q.label for q in pieces}
    lines=['// Generated by tools/island_text.py. Slots are in GBC event order.',
           'static const FieldSlots places[AREAS+ROOM_COUNT] = {']
    rows=[]
    for zone,groups in maps.items():
        count,bg=map(len,groups)
        if not count and not bg: continue
        lines.append(f'    [{zone}] = {{{len(rows)}, {count}, {bg}}},')
        for category,items in zip(('object','bg'),groups):
            for number,(script,label) in enumerate(items,1):
                if label and label not in valid:
                    raise ValueError((zone,category,number,script,label))
                rows.append(f'    ISLE_{label or "NONE"}, // {zone} {category} {number} {script}')
    lines+=['};','static const uint16_t defaults[] = {']+rows
    lines+=['};','static const uint16_t encounters[][3] = {']
    for phases_ in phases:
        lines.append('    {'+', '.join('ISLE_'+v for v in phases_)+'},')
    lines+=['};','static const uint16_t continuations[][2] = {']
    for p in pieces:
        if p.more:
            lines.append(f'    {{ISLE_{p.label}, ISLE_{p.more}}},')
    return '\n'.join(lines+['};',''])


def bank(pieces):
    # One 4-byte entry per label. Word offsets allow a 128 KiB bank and
    # duplicate lines can point at an existing record. There is no padding
    # to individual 16-byte DMA boundaries other than the enclosing bank.
    start=(16+4*len(pieces)+15)&~15
    data=bytearray(start)
    seen={}
    for index,p in enumerate(pieces):
        row=(p.speaker+'\0'+p.text+'\0').encode('utf-8')
        if row not in seen:
            seen[row]=len(data)//2
            data+=row
            if len(data)&1: data.append(0)
        assert len(row)<=736 and 0<len(p.text)
        struct.pack_into('>HH',data,16+4*index,seen[row],len(row))
    data+=bytes(-len(data)%16)
    struct.pack_into('>4sHHI',data,0,b'IWT1',len(pieces),start,len(data))
    return bytes(data)


def build(src):
    maps,names,phases=field_map(src)
    pieces=passages(src,names)
    files={'src/island_text.h':header((p.source,p.label,p.info) for p in pieces).encode(),
           'src/island_defaults.inc':lookup(maps,phases,pieces).encode(),
           'filesystem/island.bin':bank(pieces)}
    print(f'{len(pieces)} entries, {sum(bool(p.more) for p in pieces)} continuations, '
          f'{len(maps)} maps, {len(phases)} trainers, {len(files["filesystem/island.bin"]):,} bytes')
    return files


def main():
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path)
    parser.add_argument('--check',action='store_true')
    args=parser.parse_args()
    for rel,data in build(Source(args.source)).items():
        path=ROOT/rel
        if not args.check:
            path.parent.mkdir(parents=True,exist_ok=True)
            path.write_bytes(data)
        if path.read_bytes()!=data:
            raise ValueError(f'{path} differs from the supplied source')


if __name__=='__main__':
    main()
