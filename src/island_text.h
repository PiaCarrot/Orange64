#pragma once
#include <stdbool.h>

// English labels from the original GBC scripts. Menu choices are one-based.
typedef enum IslandLine {
    ISLE_NONE = 0,

    // maps/ValenciaIsland
    ISLE_ValenciaCrossText1, // ???
    ISLE_ValenciaCrossText2, // ???
    ISLE_ValenciaYoungsterText, // Youngster
    ISLE_ValenciaTechnologyGuyText, // Fisher
    ISLE_ValenciaLassText, // Lass
    ISLE_ASIvyScriptText1, // Professor Ivy
    ISLE_ASIvyScriptText2, // Professor Ivy
    ISLE_ASIvyScriptText3, // Professor Ivy
    ISLE_ASIvyScriptText4, // Professor Ivy
    ISLE_ASIvyScriptText5, // Professor Ivy
    ISLE_ReceivedAltStarterText, // extra: starter
    ISLE_ASIvyScriptText6, // Professor Ivy
    ISLE_ASIvyScriptText7, // Professor Ivy
    ISLE_ASIvyScriptText8, // Professor Ivy
    ISLE_ASIvyScriptText9, // Professor Ivy
    ISLE_ASIvyScriptText10, // Professor Ivy
    ISLE_ASIvyScriptText11, // Professor Ivy
    ISLE_ASIvyScriptText12, // Professor Ivy
    ISLE_ASIvyScriptText13, // Professor Ivy
    ISLE_PlayersHouseSignText,
    ISLE_IvysHouseSignText,
    ISLE_IvysLabSignText,
    ISLE_ValenciaIslandSignText,

    // maps/Route49
    ISLE_ValenciaCooltrainerText, // Cool Trainer
    ISLE_ValenciaCooltrainerText2, // Cool Trainer
    ISLE_Route49LoreleiText1, // ???
    ISLE_Route49LoreleiText2, // Prima
    ISLE_Route49LoreleiText3, // Prima
    ISLE_Route49LoreleiText4, // Prima
    ISLE_Route49LoreleiText5, // Prima
    ISLE_Route49LoreleiText6, // Prima
    ISLE_TrainerTipsRoute49SignText,
    ISLE_Route49SignText,

    // maps/Route49North
    ISLE_Route49NorthLassText, // Lass

    // maps/TangeloIsland
    ISLE_TangeloPokeballGuyNoRoom,
    ISLE_TangeloBallGuyDayText, // Ball Guy
    ISLE_TangeloBallGuyNightText, // Ball Guy
    ISLE_TangeloBallGuyAlreadyGotText, // Ball Guy
    ISLE_BerrySellerGotPinkText, // Berry Seller
    ISLE_BerrySellerGavePinkText, // Berry Seller
    ISLE_TangeloIslandSignText,
    ISLE_TangeloCenterSignText,
    ISLE_TraceyTangeloText1, // Tracey
    ISLE_TraceyTangeloText2, // Tracey
    ISLE_TraceyTangeloText3, // Tracey
    ISLE_TangeloMarillScriptText, // Marill
    ISLE_TangeloRocketText1, // Rocket Grunt / continued
    ISLE_TangeloRocketText2, // Rocket Grunt
    ISLE_TangeloRocketWinText, // Rocket Grunt
    ISLE_TangeloRocketLossText, // Rocket Grunt
    ISLE_TangeloRocketText3, // Rocket Grunt
    ISLE_TangeloTraceyText1, // ???
    ISLE_LaprasText, // Lapras / continued
    ISLE_LaprasPartyFullText,
    ISLE_ReceivedLaprasText,
    ISLE_TangeloTraceyWinText, // Tracey
    ISLE_TangeloTraceyLossText, // Tracey
    ISLE_GetSurfHMText,

    // maps/Route50
    ISLE_YoungsterDonnySeenText, // Youngster Donny
    ISLE_YoungsterDonnyBeatenText, // Youngster Donny
    ISLE_YoungsterDonnyAfterText, // Youngster Donny
    ISLE_YoungsterJaviSeenText, // Youngster Javier
    ISLE_YoungsterJaviBeatenText, // Youngster Javier
    ISLE_YoungsterJaviAfterText, // Youngster Javier
    ISLE_BeautyRoseSeenText, // Beauty Rose
    ISLE_BeautyRoseBeatenText, // Beauty Rose
    ISLE_BeautyRoseAfterText, // Beauty Rose
    ISLE_BugcatcherAshtonSeenText, // Bug Catcher Ashton
    ISLE_BugcatcherAshtonBeatenText, // Bug Catcher Ashton
    ISLE_BugcatcherAshtonAfterText, // Bug Catcher Ashton
    ISLE_Route50SignText,
    ISLE_TrainerTipsRoute50SignText,
    ISLE_Route50CooltrainerText, // Cool Trainer

    // maps/Route51
    ISLE_Route51SignText,
    ISLE_Route51HikerText, // Hiker
    ISLE_Route51YoungsterText, // Youngster
    ISLE_YoungsterAlexSeenText, // Youngster Alex
    ISLE_YoungsterAlexBeatenText, // Youngster Alex
    ISLE_YoungsterAlexAfterText, // Youngster Alex
    ISLE_YoungsterJebadiahSeenText, // Youngster Jebadiah
    ISLE_YoungsterJebadiahBeatenText, // Youngster Jebadiah
    ISLE_YoungsterJebadiahAfterText, // Youngster Jebadiah
    ISLE_LassMaribelleSeenText, // Lass Maribelle
    ISLE_LassMaribelleBeatenText, // Lass Maribelle
    ISLE_LassMaribelleAfterText, // Lass Maribelle

    // maps/TangeloJungle
    ISLE_TangeloJungleSignText,
    ISLE_TangeloCrossDratiniText, // ??? / continued
    ISLE_TangeloCrossEncounterText, // ??? / continued
    ISLE_TangeloJungleCrossWinText, // Cross
    ISLE_TangeloJungleCrossLossText, // Cross
    ISLE_TangeloJungleCrossText_HeWon, // Cross
    ISLE_TangeloJungleCrossText_HeLost, // Cross
    ISLE_TangeloJungleCaterpieText, // Bug Catcher
    ISLE_TangeloOfficerText, // Officer Jenny
    ISLE_TangeloOfficerKeepAtItText, // Officer Jenny
    ISLE_BugCatcherFMicaSeenText, // Bug Catcher Mica
    ISLE_BugCatcherFMicaBeatenText, // Bug Catcher Mica
    ISLE_BugCatcherFMicaAfterText, // Bug Catcher Mica
    ISLE_BugCatcherFHannahSeenText, // Bug Catcher Hannah
    ISLE_BugCatcherFHannahBeatenText, // Bug Catcher Hannah
    ISLE_BugCatcherFHannahAfterText, // Bug Catcher Hannah
    ISLE_BugCatcherOwenSeenText, // Bug Catcher Owen
    ISLE_BugCatcherOwenBeatenText, // Bug Catcher Owen
    ISLE_BugCatcherOwenAfterText, // Bug Catcher Owen
    ISLE_BugCatcherEricSeenText, // Bug Catcher Eric
    ISLE_BugCatcherEricBeatenText, // Bug Catcher Eric
    ISLE_BugCatcherEricAfterText, // Bug Catcher Eric
    ISLE_BugCatcherRyanSeenText, // Bug Catcher Ryan
    ISLE_BugCatcherRyanBeatenText, // Bug Catcher Ryan
    ISLE_BugCatcherRyanAfterText, // Bug Catcher Ryan

    // maps/Route52
    ISLE_Route52SignText,
    ISLE_TrainerTipsRoute52SignText,
    ISLE_SwimmerFDahliaSeenText, // Swimmer Dahlia
    ISLE_SwimmerFDahliaBeatenText, // Swimmer Dahlia
    ISLE_SwimmerFDahliaAfterText, // Swimmer Dahlia
    ISLE_SwimmerFMayaSeenText, // Swimmer Maya
    ISLE_SwimmerFMayaBeatenText, // Swimmer Maya
    ISLE_SwimmerFMayaAfterText, // Swimmer Maya
    ISLE_SwimmerFZoeySeenText, // Swimmer Zoey
    ISLE_SwimmerFZoeyBeatenText, // Swimmer Zoey
    ISLE_SwimmerFZoeyAfterText, // Swimmer Zoey
    ISLE_SwimmerMChadSeenText, // Swimmer Chad
    ISLE_SwimmerMChadBeatenText, // Swimmer Chad
    ISLE_SwimmerMChadAfterText, // Swimmer Chad
    ISLE_SwimmerMLukeSeenText, // Swimmer Luke
    ISLE_SwimmerMLukeBeatenText, // Swimmer Luke
    ISLE_SwimmerMLukeAfterText, // Swimmer Luke
    ISLE_LassMillieSeenText, // Lass Millie
    ISLE_LassMillieBeatenText, // Lass Millie
    ISLE_LassMillieAfterText, // Lass Millie
    ISLE_LassSandySeenText, // Lass Sandy
    ISLE_LassSandyBeatenText, // Lass Sandy
    ISLE_LassSandyAfterText, // Lass Sandy

    // maps/MikanIsland
    ISLE_MikanIslandSignText,
    ISLE_MikanIslandGymSignText,
    ISLE_MikanIslandAriaSignText,
    ISLE_MikanIslandBerryMasterSignText,
    ISLE_MikanGrannyText, // Granny Nagle
    ISLE_MikanGrannyText2, // Granny Nagle
    ISLE_MikanGrannyText3, // Granny Nagle
    ISLE_MikanGrannyThankYouText, // Granny Nagle
    ISLE_MikanGrannyNotEnoughMoneyText, // Granny Nagle
    ISLE_MikanGrannyRefusedText, // Granny Nagle
    ISLE_MikanGrannyNoRoomText, // Granny Nagle
    ISLE_MikanKimonoGirlText, // Kimono Girl
    ISLE_MikanBlackbeltText, // Black Belt
    ISLE_MikanBlackbeltDebugText, // Black Belt / extra: chain
    ISLE_MikanSwimmerGirlText, // Swimmer
    ISLE_MikanIslandRanchSignText,

    // maps/MikanRanch
    ISLE_MikanRanchRancherText, // Rancher
    ISLE_MikanRanchSignText,
    ISLE_MikanRanchBarnSignText,
    ISLE_MikanRanchMiltankText, // Miltank
    ISLE_MikanRanchTaurosText, // Tauros

    // maps/MikanThicket
    ISLE_MikanThicketCissySignText,

    // maps/AlteringCave
    ISLE_AlteringCaveFeederWantToPutInABlock,
    ISLE_AlteringCaveStrangeDeviceText,
    ISLE_AlteringCaveFeederWhatKindText,
    ISLE_AlteringCaveDontHaveBlockText,
    ISLE_WantToRemoveBlockAlteringCaveFeederText,
    ISLE_AlteringCaveFeederPlacedBlockText,
    ISLE_RemovedBlockAlteringCaveFeederText,

    // maps/Route53
    ISLE_Route53SignText,
    ISLE_Route53JennyText, // Officer Jenny
    ISLE_Route53CooltrainerText, // Trainer
    ISLE_Route53JunctionSignText,
    ISLE_AthleteTommySeenText, // Athlete Tommy
    ISLE_AthleteTommyBeatenText, // Athlete Tommy
    ISLE_AthleteTommyAfterText, // Athlete Tommy
    ISLE_FisherBobbySeenText, // Fisher Bobby
    ISLE_FisherBobbyBeatenText, // Fisher Bobby
    ISLE_FisherBobbyAfterText, // Fisher Bobby

    // maps/Route54
    ISLE_Route54YoungsterSeenText, // Youngster Kirk
    ISLE_Route54YoungsterBeatenText, // Youngster Kirk
    ISLE_Route54YoungsterAfterText, // Youngster Kirk
    ISLE_Route54LassSeenText, // Lass Nora
    ISLE_Route54LassBeatenText, // Lass Nora
    ISLE_Route54LassAfterText, // Lass Nora
    ISLE_Route54BeautySeenText, // Beauty Celine
    ISLE_Route54BeautyBeatenText, // Beauty Celine
    ISLE_Route54BeautyAfterText, // Beauty Celine
    ISLE_Route54AthleteSeenText, // Athlete Ryker
    ISLE_Route54AthleteBeatenText, // Athlete Ryker
    ISLE_Route54AthleteAfterText, // Athlete Ryker
    ISLE_Route54FisherSeenText, // Fisher Marlin
    ISLE_Route54FisherBeatenText, // Fisher Marlin
    ISLE_Route54FisherAfterText, // Fisher Marlin
    ISLE_Route54SignpostText,

    // maps/MandarinNorth
    ISLE_MandarinNorthLookerText1, // ???
    ISLE_MandarinNorthLookerText2, // ???
    ISLE_MandarinNorthLookerText3, // ??? / continued
    ISLE_MandarinNorthCooltrainerText1, // Trainer
    ISLE_MandarinNorthCooltrainerText2, // Trainer
    ISLE_MandarinNorthTeacherMText1, // Teacher
    ISLE_MandarinNorthTeacherMText2, // Teacher
    ISLE_MandarinNorthPokefanFText1, // Granny
    ISLE_MandarinNorthPokefanFText2, // Granny
    ISLE_MandarinNorthPokefanFText3, // Granny
    ISLE_MandarinNorthZoruaText, // Zorua
    ISLE_MandarinNorthZoruaHelpedText, // Zorua
    ISLE_MandarinNorthCrossText, // Cross
    ISLE_MandarinNorthSignText,
    ISLE_MandarinNorthCutMasterSignText,
    ISLE_MandarinNorthNameRaterSignText,
    ISLE_MandarinNorthRadioTowerSignText,
    ISLE_MandarinNorthGrowlitheText, // Growlithe
    ISLE_MandarinNorthVoltorbText, // Voltorb
    ISLE_MandarinNorthPoliwagText, // Poliwag
    ISLE_MandarinNorthGrimerText, // Grimer

    // maps/Route68South
    ISLE_Route68SouthSignText,

    // maps/MillsweetCamp
    ISLE_MillsweetCampSignText,
    ISLE_QuackenpokerLabSignText,
    ISLE_AppraisalHouseSignText,
    ISLE_MillsweetCampFisherText, // Fisher
    ISLE_MillsweetCampFisher2Text, // Fisher
    ISLE_MillsweetCampFisher3Text, // Fisher

    // maps/SunburstIsland
    ISLE_OnixRockText,
    ISLE_SunburstIslandSignText,
    ISLE_SunburstBazaarSignText,
    ISLE_SunburstMateosShopSignText,
    ISLE_SunburstArtisansCaveSignText,
    ISLE_SunburstCurioShopSignText,
    ISLE_SunburstLassText, // Lass
    ISLE_SunburstGlassblowerText, // Glassblower
    ISLE_SunburstGlassblowerText2, // Glassblower
    ISLE_SunburstTraceyText, // Tracey
    ISLE_SunburstMarillText, // Marill
    ISLE_SunburstYellowText, // ???
    ISLE_SunburstIslandBrockText1, // ???
    ISLE_SunburstIslandBrockText2, // Brock / continued
    ISLE_SunburstIslandBrockText3, // Mateo / continued

    // maps/CrystalCave1F
    ISLE_CrystalCave1FMateoText1, // Mateo
    ISLE_CrystalCave1FMateoText2, // Brock
    ISLE_CrystalCave1FMateoText3, // Mateo
    ISLE_CrystalCave1FMateoText4, // Mateo

    // maps/CrystalCaveB1F
    ISLE_CrystalCaveB1FCrystalOnixEventText1, // Brock / continued
    ISLE_CrystalCaveB1FCrystalOnixEventText2, // Brock / continued
    ISLE_CrystalCaveB1FCrystalOnixEventText3, // Brock / continued
    ISLE_CrystalCaveB1FCrystalOnixEventText4, // Brock / continued
    ISLE_CrystalCaveB1FCrystalOnixEventText5, // Brock
    ISLE_CrystalCaveB1FMateoText, // Mateo
    ISLE_CrystalCaveB1FBrockText1, // Brock
    ISLE_CrystalCaveB1FBrockWinText, // Brock
    ISLE_CrystalCaveB1FBrockText2, // Brock
    ISLE_CrystalCaveB1FCrystalOnixText, // Crystal Onix
    ISLE_CrystalCaveB1FCrystalOnixText2, // Brock
    ISLE_CrystalCaveB1FCrystalOnixText3, // Mateo / continued
    ISLE_CrystalCaveB1FCrystalOnixText3a, // Mateo / continued

    // maps/CrystalCaveGate
    ISLE_CrystalCaveGateGlassBlowerText1, // Glassblower
    ISLE_AlreadyGotHardStoneText, // Glassblower
    ISLE_CrystalCaveGateGlassBlower2Text1, // Glassblower
    ISLE_NoRoomForHardStoneText,

    // maps/Route55
    ISLE_Route55LoreleiText_Seen, // Prima
    ISLE_Route55LoreleiWinText, // Prima
    ISLE_Route55LoreleiLastMonText, // Prima
    ISLE_Route55LoreleiText_YouWon, // Prima
    ISLE_Route55LoreleiExpShareText, // Prima
    ISLE_Route55AthleteZackSeenText, // Athlete Zack
    ISLE_Route55AthleteZackBeatenText, // Athlete Zack
    ISLE_Route55AthleteZackAfterText, // Athlete Zack
    ISLE_Route55YoungsterJosephSeenText, // Youngster Joseph
    ISLE_Route55YoungsterJosephBeatenText, // Youngster Joseph
    ISLE_Route55YoungsterJosephAfterText, // Youngster Joseph
    ISLE_Route55SwimmerFLaraSeenText, // Swimmer Lara
    ISLE_Route55SwimmerFLaraBeatenText, // Swimmer Lara
    ISLE_Route55SwimmerFLaraAfterText, // Swimmer Lara
    ISLE_Route55SwimmerFMinnieSeenText, // Swimmer Minnie
    ISLE_Route55SwimmerFMinnieBeatenText, // Swimmer Minnie
    ISLE_Route55SwimmerFMinnieAfterText, // Swimmer Minnie
    ISLE_Route55SignText,
    ISLE_RangiIslandSignText,
    ISLE_ZigsDigsSignText,

    // maps/PinkanIsland
    ISLE_PinkanJennyStopText, // Officer Jenny
    ISLE_PinkanJennyWelcomeText, // Officer Jenny
    ISLE_PinkanJennyReminderText, // Officer Jenny
    ISLE_PinkanIslandFeederWantToPutInABlock,
    ISLE_PinkanIslandStrangeDeviceText,
    ISLE_PinkanIslandFeederWhatKindText,
    ISLE_PinkanIslandDontHaveBlockText,
    ISLE_WantToRemoveBlockPinkanFeederText,
    ISLE_PinkanFeederPlacedBlockText,
    ISLE_RemovedBlockPinkanFeederText,
    ISLE_PinkanIslandSignText,
    ISLE_PinkanHouseSignText,

    // maps/Route56West
    ISLE_Route56WestBarrySeenText, // Swimmer Barry
    ISLE_Route56WestBarryBeatenText, // Swimmer Barry
    ISLE_Route56WestBarryAfterText, // Swimmer Barry
    ISLE_Route56WestRondellSeenText, // Swimmer Rondell
    ISLE_Route56WestRondellBeatenText, // Swimmer Rondell
    ISLE_Route56WestRondellAfterText, // Swimmer Rondell
    ISLE_Route56WestStaceySeenText, // Swimmer Stacey
    ISLE_Route56WestStaceyBeatenText, // Swimmer Stacey
    ISLE_Route56WestStaceyAfterText, // Swimmer Stacey
    ISLE_Route56WestCindySeenText, // Swimmer Cindy
    ISLE_Route56WestCindyBeatenText, // Swimmer Cindy
    ISLE_Route56WestCindyAfterText, // Swimmer Cindy
    ISLE_Route56WestWallaceSeenText, // Sailor Wallace
    ISLE_Route56WestWallaceBeatenText, // Sailor Wallace
    ISLE_Route56WestWallaceAfterText, // Sailor Wallace
    ISLE_Route56WestBrentSeenText, // Fisher Brent
    ISLE_Route56WestBrentBeatenText, // Fisher Brent
    ISLE_Route56WestBrentAfterText, // Fisher Brent
    ISLE_Route56WestKevinSeenText, // Bird Keeper Kevin
    ISLE_Route56WestKevinBeatenText, // Bird Keeper Kevin
    ISLE_Route56WestKevinAfterText, // Bird Keeper Kevin
    ISLE_Route56WestSignpostText,

    // maps/FukuharaNo4
    ISLE_FukuharaNo4WarningSignText,

    // maps/Route56East
    ISLE_Route56EastSignpostText,
    ISLE_Route56EastNPC1Text, // Sightseer

    // maps/Route57
    ISLE_Route57SignpostText,
    ISLE_Route57Signpost_2Text,
    ISLE_Route57Trainer1SeenText, // Model Marlene
    ISLE_Route57Trainer1BeatenText, // Model Marlene
    ISLE_Route57Trainer1Text, // Model Marlene
    ISLE_Route57IvoSeenText, // Bug Catcher Ivo
    ISLE_Route57IvoBeatenText, // Bug Catcher Ivo
    ISLE_Route57IvoAfterText, // Bug Catcher Ivo
    ISLE_Route57ReedSeenText, // Bird Keeper Reed
    ISLE_Route57ReedBeatenText, // Bird Keeper Reed
    ISLE_Route57ReedAfterText, // Bird Keeper Reed
    ISLE_Route57FinnSeenText, // Swimmer Finn
    ISLE_Route57FinnBeatenText, // Swimmer Finn
    ISLE_Route57FinnAfterText, // Swimmer Finn
    ISLE_Route57NellSeenText, // Sightseer Nell
    ISLE_Route57NellBeatenText, // Sightseer Nell
    ISLE_Route57NellAfterText, // Sightseer Nell
    ISLE_Route57PaxSeenText, // Athlete Pax
    ISLE_Route57PaxBeatenText, // Athlete Pax
    ISLE_Route57PaxAfterText, // Athlete Pax

    // maps/UnnamedIsland1
    ISLE_UnnamedIsland1SignpostText,
    ISLE_UnnamedIsland1AmosSeenText, // Fisher Amos
    ISLE_UnnamedIsland1AmosBeatenText, // Fisher Amos
    ISLE_UnnamedIsland1AmosAfterText, // Fisher Amos
    ISLE_UnnamedIsland1HazelSeenText, // Bug Catcher Hazel
    ISLE_UnnamedIsland1HazelBeatenText, // Bug Catcher Hazel
    ISLE_UnnamedIsland1HazelAfterText, // Bug Catcher Hazel
    ISLE_UnnamedIsland1OrinSeenText, // Sightseer Orin
    ISLE_UnnamedIsland1OrinBeatenText, // Sightseer Orin
    ISLE_UnnamedIsland1OrinAfterText, // Sightseer Orin

    // maps/SevenGrapefruits
    ISLE_SevenGrapefruitsSignpostText,
    ISLE_SevenGrapefruitsNPC1Text, // Bug Catcher
    ISLE_SevenGrapefruitsNPC2Text, // Teacher
    ISLE_SevenGrapefruitsNPC3Text, // Snorlax
    ISLE_SevenGrapefruitsClementineSeenText, // Lass Clementine
    ISLE_SevenGrapefruitsClementineBeatenText, // Lass Clementine
    ISLE_SevenGrapefruitsClementineAfterText, // Lass Clementine

    // maps/Route58
    ISLE_Route58CoraSeenText, // Swimmer Cora
    ISLE_Route58CoraBeatenText, // Swimmer Cora
    ISLE_Route58CoraAfterText, // Swimmer Cora
    ISLE_Route58WadeSeenText, // Diver Wade
    ISLE_Route58WadeBeatenText, // Diver Wade
    ISLE_Route58WadeAfterText, // Diver Wade
    ISLE_Route58HankSeenText, // Sailor Hank
    ISLE_Route58HankBeatenText, // Sailor Hank
    ISLE_Route58HankAfterText, // Sailor Hank

    // maps/Route58East
    ISLE_Route58EastSignpostText,
    ISLE_Route58EastSignpost_2Text,
    ISLE_Route58EastLyraSeenText, // Beauty Lyra
    ISLE_Route58EastLyraBeatenText, // Beauty Lyra
    ISLE_Route58EastLyraAfterText, // Beauty Lyra
    ISLE_Route58EastDaneSeenText, // Cool Trainer Dane
    ISLE_Route58EastDaneBeatenText, // Cool Trainer Dane
    ISLE_Route58EastDaneAfterText, // Cool Trainer Dane
    ISLE_Route58EastOtisSeenText, // Fisher Otis
    ISLE_Route58EastOtisBeatenText, // Fisher Otis
    ISLE_Route58EastOtisAfterText, // Fisher Otis

    // maps/NavelIsland
    ISLE_NavelIslandSignpostText,
    ISLE_NavelIslandSignpost_2Text,
    ISLE_NavelIslandSignpost_3Text,
    ISLE_NavelIslandSignpost_4Text,
    ISLE_NavelIslandNPC1Text, // Lass
    ISLE_NavelIslandNPC2Text, // Twin
    ISLE_DannyNavelText1, // ???
    ISLE_NavelIslandDannyCallsDown_Dialogue, // ???
    ISLE_NavelSummitDanny_Gift, // ???
    ISLE_NavelSummitDanny_Introduction, // ???
    ISLE_NavelSummitDanny_CableCar, // Danny
    ISLE_NavelSummitDanny_Farewell, // Danny

    // maps/Route59
    ISLE_Route59SignpostText,
    ISLE_Route59NPC1Text, // Sightseer

    // maps/MoroIsland
    ISLE_MoroIslandSignpostText,
    ISLE_MoroIslandSignpost_2Text,
    ISLE_MoroIslandSignpost_3Text,

    // maps/FukuharaNo41F
    ISLE_FukuharaTraceyComeOverText, // Tracey
    ISLE_FukuharaTraceyChallengeText, // Tracey
    ISLE_FukuharaTraceyLastMonText, // Tracey
    ISLE_FukuharaTraceyWinText, // Tracey
    ISLE_FukuharaTraceyAfterBattleText, // Tracey
    ISLE_FukuharaTraceyRoute56Text, // Tracey

    // maps/FukuharaF2
    ISLE_FukuharaCelebiTimeTravelText, // extra: nickname

    // maps/FukuharaNo4BF3
    ISLE_FukuharaOldAmberPromptText,
    ISLE_FukuharaOldAmberEmptyText,

    // maps/MtNavel1F
    ISLE_MtNavelNils_Seen, // Boarder Nils
    ISLE_MtNavelNils_Beaten, // Boarder Nils
    ISLE_MtNavelNils_Chat, // Boarder Nils

    // maps/MtNavel2F
    ISLE_MtNavelCrossEncounter_Challenge, // Cross
    ISLE_MtNavelCrossEncounter_Defeated, // Cross
    ISLE_MtNavelCrossEncounter_Farewell, // Cross
    ISLE_MtNavelFaye_Seen, // Lass Faye
    ISLE_MtNavelFaye_Beaten, // Lass Faye
    ISLE_MtNavelFaye_Chat, // Lass Faye

    // maps/MtNavelB1F
    ISLE_MtNavelTess_Seen, // Lass Tess
    ISLE_MtNavelTess_Beaten, // Lass Tess
    ISLE_MtNavelTess_Chat, // Lass Tess
    ISLE_MtNavelBryn_Seen, // Boarder Bryn
    ISLE_MtNavelBryn_Beaten, // Boarder Bryn
    ISLE_MtNavelBryn_Chat, // Boarder Bryn

    // maps/NavelGym
    ISLE_NavelGymSwitch_LockedText,
    ISLE_NavelGymDanny_Challenge, // Danny
    ISLE_NavelGymDanny_LastMon, // Danny
    ISLE_NavelGymDanny_AfterText, // Danny
    ISLE_NavelGymDanny_Beaten, // Danny
    ISLE_NavelGymDanny_Badge,
    ISLE_NavelGymDanny_Avalanche, // Danny
    ISLE_NavelGymDanny_Ride, // Danny
    ISLE_NavelGymCableCar_LockedText,
    ISLE_NavelGymGuide_Advice, // Gym Guide
    ISLE_NavelGymGuide_Congrats, // Gym Guide
    ISLE_NavelGymKit_Seen, // Cool Trainer Kit
    ISLE_NavelGymKit_Beaten, // Cool Trainer Kit
    ISLE_NavelGymKit_Chat, // Cool Trainer Kit
    ISLE_NavelGymMina_Seen, // Cool Trainer Mina
    ISLE_NavelGymMina_Beaten, // Cool Trainer Mina
    ISLE_NavelGymMina_Chat, // Cool Trainer Mina
    ISLE_NavelGymClive_Seen, // Hiker Clive
    ISLE_NavelGymClive_Beaten, // Hiker Clive
    ISLE_NavelGymClive_Chat, // Hiker Clive
    ISLE_NavelGymRoan_Seen, // Boarder Roan
    ISLE_NavelGymRoan_Beaten, // Boarder Roan
    ISLE_NavelGymRoan_Chat, // Boarder Roan
    ISLE_NavelGymEira_Seen, // Lass Eira
    ISLE_NavelGymEira_Beaten, // Lass Eira
    ISLE_NavelGymEira_Chat, // Lass Eira

    // maps/IvysHouse
    ISLE_HopeText, // Hope
    ISLE_HopeVariantsText, // Hope
    ISLE_HopeAbilitiesText, // Hope
    ISLE_HopeSpecialPokemonText, // Hope
    ISLE_FaithText, // Faith

    // maps/Pokecenter2F
    ISLE_Text_BattleReceptionistIntro, // Receptionist
    ISLE_Text_TradeReceptionistIntro, // Receptionist
    ISLE_YourFriendIsNotReadyText,
    ISLE_Text_MustSaveGame, // Receptionist
    ISLE_Text_PleaseWait, // Receptionist
    ISLE_Text_LinkTimedOut, // Receptionist
    ISLE_Text_PleaseComeAgain, // Receptionist
    ISLE_Text_IncompatibleRooms, // Receptionist
    ISLE_Text_PleaseComeIn, // Receptionist
    ISLE_Text_TradeRoomClosed, // Receptionist
    ISLE_Text_BattleRoomClosed, // Receptionist
    ISLE_Text_MysteryGiftDeliveryGuy_Intro, // Delivery Guy
    ISLE_Text_MysteryGiftDeliveryGuy_HereYouGo, // Delivery Guy
    ISLE_Text_MysteryGiftDeliveryGuy_Outro, // Delivery Guy
    ISLE_Text_MysteryGiftDeliveryGuy_NoRoom, // Delivery Guy
    ISLE_Text_MysteryGiftDeliveryGuy_SaidNo, // Delivery Guy

    // maps/Colosseum
    ISLE_Colosseum_FriendReadyText,

    // maps/TangeloIslandNorthHouse
    ISLE_TangeloNorthHouseOfficerJennyText1, // Officer Jenny
    ISLE_TangeloNorthHouseOfficerJennyText2, // Officer Jenny

    // maps/TangeloIslandEastHouse
    ISLE_TangeloEastHouseLassText, // Lass
    ISLE_TangeloEastHouseGentlemanText, // Gentleman

    // maps/TangeloIslandWestHouse
    ISLE_TangeloWestHouseOldmanText, // Grampy
    ISLE_TangeloWestHouseOldmanText2, // Granddaughter
    ISLE_TangeloWestHouseOldmanText3, // Granddaughter
    ISLE_TangeloWestHouseOldmanText4, // Grampy
    ISLE_TangeloWestHouseSidequestText, // Grampy
    ISLE_TangeloWestHouseSidequestText2, // Grampy
    ISLE_TangeloWestHouseSidequestText3, // Grampy
    ISLE_TangeloWestHouseSidequestText4, // Grampy
    ISLE_TangeloWestHouseSidequestText5, // Grampy
    ISLE_TangeloWestHouseSidequestText6, // Grampy
    ISLE_TangeloWestHouseSidequestText7, // Granddaughter
    ISLE_TangeloWestHouseSidequestText8, // Granddaughter
    ISLE_TangeloWestHouseSidequestText9, // Granddaughter
    ISLE_TangeloWestHouseSidequestText10, // Grampy
    ISLE_TangeloWestHouseCooltrainerFText, // Granddaughter
    ISLE_TangeloWestHouseNoRoom,
    ISLE_TangeloWestHouseSidequestText11, // Granddaughter
    ISLE_TangeloWestHouseLedgerText,

    // maps/TangeloIslandSouthHouse
    ISLE_CyndaquilGiftText1, // Gentleman
    ISLE_CyndaquilGiftText2, // Gentleman
    ISLE_CyndaquilPokeballTangeloText,
    ISLE_TangeloGentlemanText2, // Gentleman
    ISLE_CyndaquilPartyFullText,
    ISLE_ReceivedCyndaquilText,

    // maps/TangeloIslandPokecenter1F
    ISLE_TangeloIslandPokecenter1FYoungsterText, // Youngster
    ISLE_TangeloIslandPokecenter1FLittleGirlText, // Little Girl
    ISLE_TangeloIslandPokecenter1FPCGuyText, // PC Guy
    ISLE_TraceyTangeloCenterText1, // ???
    ISLE_TraceyTangeloCenterText2, // ??? / continued

    // maps/TangeloIslandPokemart
    ISLE_TangeloIslandMartCooltrainerMText, // Cool Trainer
    ISLE_TangeloIslandMartBugCatcherText, // Bug Catcher

    // maps/TangeloJungleRoute51Gate
    ISLE_TangeloJungleRoute51GateTVText,
    ISLE_TangeloJungleRoute51GateJennyDayText, // Officer Jenny
    ISLE_TangeloJungleRoute51GateJennyNiteText, // Officer Jenny
    ISLE_TangeloJungleRoute51GateSightseerText, // Sightseer

    // maps/TangeloJungleRoute51Gate2F
    ISLE_TangeloJungleRoute51Gate2FBinocularsDayText,
    ISLE_TangeloJungleRoute51Gate2FBinocularsEveText,
    ISLE_TangeloJungleRoute51Gate2FBinocularsNiteText,
    ISLE_TangeloJungleRoute51Gate2FBinocularsWrongWayText,
    ISLE_TangeloJungleRoute51Gate2FBugCatcherText, // Bug Catcher
    ISLE_TangeloJungleRoute51Gate2FYoungsterText, // Youngster
    ISLE_TangeloJungleRoute51Gate2FLassText, // Lass

    // maps/TangeloJungleRoute52Gate
    ISLE_TangeloJungleRoute52GateTVText,
    ISLE_TangeloJungleRoute52GateJennyDayText, // Officer Jenny
    ISLE_TangeloJungleRoute52GateJennyNiteText, // Officer Jenny

    // maps/TangeloJungleRoute52Gate2F
    ISLE_TangeloJungleRoute52Gate2FBinocularsDayText,
    ISLE_TangeloJungleRoute52Gate2FBinocularsEveText,
    ISLE_TangeloJungleRoute52Gate2FBinocularsNiteText,
    ISLE_TangeloJungleRoute52Gate2FBinocularsWrongWayText,
    ISLE_TangeloJungleRoute52Gate2FBugCatcherText, // Bug Catcher

    // maps/TangeloJungleHouse
    ISLE_TotodileGiftText1, // Fishing Guru
    ISLE_TotodileGiftText2, // Fishing Guru
    ISLE_TotodileTangeloText,
    ISLE_TotodilePartyFullText,
    ISLE_ReceivedTotodileText,
    ISLE_TotodileTangeloText2, // Fishing Guru

    // maps/Route52Pokecenter1F
    ISLE_Route52PCCaterpieText, // Caterpie
    ISLE_BugCatcherSimonText1, // Bug Catcher Simon
    ISLE_BugCatcherSimonText2, // Bug Catcher Simon

    // maps/MikanIslandPokecenter1F
    ISLE_MikanIslandPokecenter1FPCGuyText, // PC Girl
    ISLE_MikanIslandPCSailorText, // Sailor
    ISLE_MikanIslandPCPokefanFText, // Pokéfan

    // maps/MikanIslandPokemart
    ISLE_MikanIslandMartSwimmerMText, // Swimmer

    // maps/MikanIslandHouse
    ISLE_MikanFishingPoleCrafterText1, // Pat
    ISLE_MikanFishingPoleCrafterText2, // Pat
    ISLE_MikanFishingPoleCrafterText3, // Pat
    ISLE_MikanFishingPoleCrafterText4, // Pat
    ISLE_MikanFishingPoleCrafterText5,
    ISLE_MikanFishingPoleCrafterText6, // Pat
    ISLE_MikanFishingPoleCrafterText7, // Pat
    ISLE_MikanFishingPoleCrafterText8, // Pat
    ISLE_MikanFishingPoleCrafterText9, // Pat
    ISLE_MikanFishingPoleCrafterText10, // Pat

    // maps/MikanIslandBerryMasterHouse
    ISLE_MikanBerryMasterText, // Berry Master
    ISLE_MikanBerryMasterText2, // Berry Master
    ISLE_MikanBerryMasterWifeText, // Berry Master's Wife
    ISLE_MikanBerryGDIntroductionText, // Berry Master's Grandkid
    ISLE_MikanBerryGDMenuText, // Berry Master's Grandkid
    ISLE_MikanBerryGDExplainText, // Berry Master's Grandkid
    ISLE_MikanBerryGDColorsText, // Berry Master's Grandkid
    ISLE_MikanBerryGDTalkText, // Berry Master's Grandkid
    ISLE_MikanBerryGDWhatKindShouldIMakeText, // Berry Master's Grandkid
    ISLE_MikanBerryGDBlockIsDoneText, // Berry Master's Grandkid
    ISLE_MikanBerryGDNoRoomText, // Berry Master's Grandkid
    ISLE_MikanBerryGDBurnedItText, // Berry Master's Grandkid
    ISLE_MikanBerryGDComeAgainText, // Berry Master's Grandkid

    // maps/MikanGym
    ISLE_CissyUnbeatenSignText,
    ISLE_CissyBeatenSignText,
    ISLE_MikanGymGuideText, // Gym Guide
    ISLE_MikanGymGuideWinText, // Gym Guide
    ISLE_MikanGymMaleGuardText, // Guard
    ISLE_MikanGymFemaleGuardText, // Guard
    ISLE_CissyBeforeBattleText, // Cissy
    ISLE_CissyBeatenText, // Cissy
    ISLE_CissyLastMonText, // Cissy
    ISLE_CissyOakChallengeText, // Professor Oak
    ISLE_CissyOakChallengePikaOrEeveeText, // Professor Oak
    ISLE_PlayerReceivedCoralEyeBadgeText,
    ISLE_CissyExplainTMText, // Cissy
    ISLE_CissyAfterBattleText, // Cissy
    ISLE_SwimmerFAllieSeenText, // Swimmer Allie
    ISLE_SwimmerFAllieBeatenText, // Swimmer Allie
    ISLE_SwimmerFAllieAfterText, // Swimmer Allie
    ISLE_SwimmerFMorganSeenText, // Swimmer Morgan
    ISLE_SwimmerFMorganBeatenText, // Swimmer Morgan
    ISLE_SwimmerFMorganAfterText, // Swimmer Morgan
    ISLE_BeautyYevonSeenText, // Beauty Yevon
    ISLE_BeautyYevonBeatenText, // Beauty Yevon
    ISLE_BeautyYevonAfterText, // Beauty Yevon
    ISLE_SwimmerMBradSeenText, // Swimmer Brad
    ISLE_SwimmerMBradBeatenText, // Swimmer Brad
    ISLE_SwimmerMBradAfterText, // Swimmer Brad
    ISLE_SwimmerMLoganSeenText, // Swimmer Logan
    ISLE_SwimmerMLoganBeatenText, // Swimmer Logan
    ISLE_SwimmerMLoganAfterText, // Swimmer Logan
    ISLE_FisherPikeSeenText, // Fisher Pike
    ISLE_FisherPikeBeatenText, // Fisher Pike
    ISLE_FisherPikeAfterText, // Fisher Pike
    ISLE_MikanGymSentaText1, // Senta
    ISLE_MikanGymSentaText2, // Senta

    // maps/MikanRanchBarn
    ISLE_MikanRanchBarnMiltankText, // Miltank
    ISLE_MikanRanchBarnTaurosText, // Tauros
    ISLE_MikanRanchMooMooSellerText, // Milk Seller
    ISLE_MikanRanchMooMooSellerThankYouText, // Milk Seller
    ISLE_MikanRanchMooMooSellerNotEnoughMoneyText, // Milk Seller
    ISLE_MikanRanchMooMooSellerRefusedText, // Milk Seller
    ISLE_MikanRanchMooMooSellerNoRoomText, // Milk Seller
    ISLE_MikanRanchBarnHayText,
    ISLE_MikanRanchBarnMilkJugText,
    ISLE_MikanRanchBarnTroughText,

    // maps/MikanRanchHouse
    ISLE_MikanRanchHouseImportsText, // Ranch Owner
    ISLE_MikanRanchHouseChooseBreedText, // Ranch Owner
    ISLE_MikanRanchHouseConfirmText, // Ranch Owner
    ISLE_MikanRanchHouseNotEnoughMoneyText, // Ranch Owner
    ISLE_MikanRanchHouseNoRoomText,
    ISLE_MikanRanchHousePurchasedText, // Ranch Owner
    ISLE_MikanRanchHouseComeAgainText, // Ranch Owner
    ISLE_MikanRanchHouseOwnerText, // Ranch Owner

    // maps/AriasHouse
    ISLE_LunaNoRoomText,
    ISLE_LunaText, // Luna
    ISLE_AriaTooBusyText, // Aria
    ISLE_AriaWantsToGossipText, // Aria
    ISLE_AriaGossipRefusedText, // Aria
    ISLE_AriaLetsGossipText, // Aria
    ISLE_Gossip1Text, // Aria
    ISLE_Gossip1Text2, // Luna / continued
    ISLE_Gossip1Text3, // Aria
    ISLE_GossipEndText, // Aria
    ISLE_Gossip2Text, // Aria / continued
    ISLE_Gossip2Text2, // Aria
    ISLE_Gossip3Text, // Aria / continued
    ISLE_Gossip4Text, // Aria / continued
    ISLE_Gossip4Text2, // Luna / continued
    ISLE_Gossip5Text, // Aria
    ISLE_Gossip5Text2, // Luna / continued
    ISLE_Gossip6Text, // Aria
    ISLE_Gossip6Text2, // Luna / continued

    // maps/MikanThicketHouse
    ISLE_ChikoritaGiftText1, // Flower Girl
    ISLE_ChikoritaGiftText2, // Flower Girl
    ISLE_ChikoritaMikanText,
    ISLE_ChikoritaPartyFullText,
    ISLE_ReceivedChikoritaText,
    ISLE_ChikoritaMikanText2, // Flower Girl

    // maps/CissysHouse
    ISLE_SentaPostCissyText, // Senta

    // maps/MikanIslandRoute53Gate1F
    ISLE_MikanIslandRoute53GateTVText,
    ISLE_MikanIslandRoute53GateJennyDayText, // Officer Jenny
    ISLE_MikanIslandRoute53GateJennyNiteText, // Officer Jenny
    ISLE_MikanIslandRoute53GateSightseerText, // Sightseer
    ISLE_MikanIslandRoute53GateSightseerText2, // Sightseer

    // maps/MikanIslandRoute53Gate2F
    ISLE_MikanIslandRoute53Gate2FBinocularsDayText,
    ISLE_MikanIslandRoute53Gate2FBinocularsEveText,
    ISLE_MikanIslandRoute53Gate2FBinocularsNiteText,
    ISLE_MikanIslandRoute53Gate2FBinocularsWrongWayText,

    // maps/AbandonedHouse
    ISLE_AbandonedHouseWhisperGetOutText,
    ISLE_AbandonedHouseWhisperLeaveHomeText,
    ISLE_AbandonedHouseWhisperMomText,
    ISLE_MandarinNorthExcelScopeReaction,
    ISLE_AbandonedHouseZoruaText,

    // maps/MandarinNorthHouse
    ISLE_MandarinNorthHouseRockerText1, // Rocker
    ISLE_MandarinNorthHouseRockerText2, // Rocker
    ISLE_MandarinNorthHouseRockerText3, // Rocker

    // maps/MandarinNorthCutMasterHouse
    ISLE_MandarinNorthCutMasterText1, // Cut Master
    ISLE_MandarinNorthCutMasterText2, // Cut Master
    ISLE_MandarinNorthCutMasterText3, // Cut Master
    ISLE_MandarinNorthFarfetchdText, // Farfetch'd
    ISLE_CutMasterHouseCrossText,

    // maps/MandarinNorthPokecenter1F
    ISLE_MandarinNorthPokecenter1FPCGuyText, // PC Guy
    ISLE_MandarinNorthPCBugCatcherFText, // Bug Catcher

    // maps/MandarinNorthPokemart
    ISLE_MandarinNorthMartCooltrainerMText, // Trainer

    // maps/RaticateRadioB1F
    ISLE_RaticateRadioB1FLookerText1, // Looker
    ISLE_RaticateRadioB1FLookerLossText, // Looker
    ISLE_RaticateRadioB1FLookerWinText, // Looker
    ISLE_RaticateRadioB1FLookerText2, // Looker
    ISLE_RaticateRadioB1FLookerText3, // Looker / extra: agent number
    ISLE_RaticateRadioB1FGrunt1SeenText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt1BeatenText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt1AfterText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt2SeenText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt2BeatenText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt2AfterText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt3SeenText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt3BeatenText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt3AfterText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt4SeenText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt4BeatenText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt4AfterText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt5SeenText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt5BeatenText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt5AfterText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt6SeenText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt6BeatenText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt6AfterText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt7SeenText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt7BeatenText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt7AfterText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt8SeenText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt8BeatenText, // Rocket Grunt
    ISLE_RaticateRadioB1FGrunt8AfterText, // Rocket Grunt
    ISLE_RaticateRadioB1FScientistSeenText, // Scientist
    ISLE_RaticateRadioB1FScientistBeatenText, // Scientist
    ISLE_RaticateRadioB1FScientistAfterText, // Scientist
    ISLE_RaticateRadioPC0Text,
    ISLE_RaticateRadioPC1Text,
    ISLE_RaticateRadioPC2Text,
    ISLE_RaticateRadioPC3Text,
    ISLE_RaticateRadioPC4Text,
    ISLE_RaticateRadioPC5Text,
    ISLE_RaticateRadioPC6Text,
    ISLE_RaticateRadioPC7Text,
    ISLE_RaticateRadioPC7Text2,
    ISLE_RaticateRadioPC8Text,
    ISLE_RaticateRadioB1FButchText1, // ???
    ISLE_RaticateRadioB1FButchText2,
    ISLE_RaticateRadioB1FButchWinText,
    ISLE_RaticateRadioB1FButchText3, // Butch
    ISLE_RaticateRadioB1FCassidyText1, // ???
    ISLE_RaticateRadioB1FCassidyText2,
    ISLE_RaticateRadioB1FCassidyWinText,
    ISLE_RaticateRadioB1FCassidyText3, // Cassidy
    ISLE_RaticateRadioB1FLookerText4, // Looker / extra: agent number
    ISLE_RaticateRadioB1FLookerAfterHealingText, // Looker

    // maps/RaticateRadioB2F
    ISLE_RaticateRadioB2F_TrapText, // Cassidy
    ISLE_RaticateRadioB2F_BroadcastText, // Butch
    ISLE_RaticateRadioB2F_NeedMonText, // Looker
    ISLE_RaticateRadioB2FLookerText1, // Looker / continued
    ISLE_RaticateRadioB2FLookerText2, // Cassidy / continued
    ISLE_RaticateRadioB2FYellowText, // ??? / continued
    ISLE_RaticateRadioB2FYellowText2, // Cassidy / continued
    ISLE_RaticateRadioB2FLookerText3, // Looker / extra: agent number
    ISLE_RaticateRadioB2FButchCassidyText, // Butch / continued
    ISLE_RaticateRadioB2FYellowPartnerText, // No. 1000
    ISLE_RaticateRadioB2FLookerText4, // Looker / extra: agent number
    ISLE_RaticateRadioB2FButchCassidyWinText,
    ISLE_RaticateRadioB2FYellowText3, // No. 1000 / continued
    ISLE_YellowGivesPokegearText,

    // maps/RaticateRadioLobby
    ISLE_RaticateRadioFoundASwitchText,
    ISLE_RaticateRadioFoundASwitchText2,
    ISLE_RaticateRadioFoundASwitchText3,
    ISLE_RaticateRadioLobbyReceptionistText1, // Receptionist
    ISLE_RaticateRadioLobbyReceptionistWinText, // Receptionist
    ISLE_RaticateRadioLobbyLookerText, // Looker
    ISLE_RaticateRadioLobbyLookerText2, // Looker

    // maps/MillsweetLab
    ISLE_MillsweetLabNoRoomText,
    ISLE_MillsweetLabQuackenpokerText1, // Prof. Quackenpoker
    ISLE_PlayerReceivedJumpDexText,
    ISLE_MillsweetLabMagikarpText, // Magikarp
    ISLE_MillsweetLabQuackenpokerText2, // Prof. Quackenpoker
    ISLE_MillsweetLabQuackenpokerText3, // Prof. Quackenpoker
    ISLE_MillsweetLabQuackenpokerText25, // Prof. Quackenpoker
    ISLE_MillsweetLabQuackenpokerText50, // Prof. Quackenpoker
    ISLE_MillsweetLabQuackenpokerText75, // Prof. Quackenpoker
    ISLE_MillsweetLabQuackenpokerText100, // Prof. Quackenpoker
    ISLE_MillsweetLabTankText,
    ISLE_MillsweetLabIncubatorIntroText, // Prof. Quackenpoker

    // maps/MillsweetMagikarpHouse
    ISLE_MagikarpLengthRaterText_WorldsLargestMagikarp, // Angler
    ISLE_MagikarpLengthRaterText_YouHaveAMagikarp, // Angler
    ISLE_MagikarpLengthRaterText_Memento, // Angler
    ISLE_MagikarpLengthRaterText_Bonus, // Angler
    ISLE_MagikarpLengthRaterText_TooShort, // Angler
    ISLE_MagikarpLengthRaterText_NotMagikarp, // Angler
    ISLE_MagikarpLengthRaterText_Refused, // Angler
    ISLE_MagikarpLengthRaterText_Tiers, // Angler
    ISLE_MagikarpLengthRaterText_Huge, // Angler

    // maps/SunburstIslandPokecenter1F
    ISLE_SunburstIslandPokecenter1FGameboyKidText, // Youngster
    ISLE_SunburstIslandPokecenter1FPCGuyText, // PC Guy
    ISLE_SunburstIslandPokecenter1FPCGirlText, // PC Girl

    // maps/MateosHouse
    ISLE_MateosHouseCrystalText,
    ISLE_MateosCrucibleText,
    ISLE_MateosOvenText,
    ISLE_CrystalOnixFigurineText,
    ISLE_MateosHouseBrockText1, // ??? / continued
    ISLE_MateosHouseBrockText2, // ???
    ISLE_MateosHouseBrockText3, // Brock
    ISLE_MateosHouseBrockText4, // Mateo
    ISLE_MateosHouseBrockText5, // Brock
    ISLE_MateosHouseBrockText6, // Brock
    ISLE_MateosHouseBrockText7, // Brock
    ISLE_MateosHouseBrockText8, // Mateo
    ISLE_MarissaText1, // Marissa
    ISLE_MarissaText2, // Marissa
    ISLE_MarissaText3, // Marissa
    ISLE_MateoScriptText1, // Mateo
    ISLE_GotBigOnixText,
    ISLE_GotBigOnixText2,

    // maps/GlassBlowersHouse1
    ISLE_GlassBlowersHouse1CrystalText,
    ISLE_GlassBlowersHouse1CrucibleText,
    ISLE_GlassBlowersHouse1OvenText,
    ISLE_GlassBlower1Text1, // Glassblower
    ISLE_GlassBlower1Text2, // Glassblower
    ISLE_AlreadyGotCharcoalText, // Glassblower
    ISLE_NoRoomForCharcoalText,

    // maps/GlassBlowersHouse2
    ISLE_GlassBlowersHouse2CrystalText,
    ISLE_GlassBlowersHouse2CrucibleText,
    ISLE_GlassBlowersHouse2OvenText,
    ISLE_Text_MillionDollarSunburstGlass, // Receptionist
    ISLE_Text_ThoughtKidsWereLoaded, // Receptionist
    ISLE_Text_RefusedToBuySunburstGlass, // Receptionist

    // maps/CurioShop
    ISLE_CurioShopNoRoomText,
    ISLE_CurioShopOwnerEvoItemText, // Shopkeeper
    ISLE_CurioShopOwnerText, // Shopkeeper
    ISLE_CurioShopOwnerRotomOvenText, // Shopkeeper
    ISLE_CurioShopOwnerRotomWashText, // Shopkeeper
    ISLE_CurioShopOwnerRotomFrostText, // Shopkeeper
    ISLE_CurioShopOwnerRotomFanText, // Shopkeeper
    ISLE_CurioShopOwnerRotomMowText, // Shopkeeper
    ISLE_CurioShopOwnerTentacoolDollText, // Shopkeeper
    ISLE_CurioShopOwnerPikachuBedText, // Shopkeeper
    ISLE_CurioShopGotRotomOvenText,
    ISLE_CurioShopGotRotomWasherText,
    ISLE_CurioShopGotRotomFrostText,
    ISLE_CurioShopGotRotomFanText,
    ISLE_CurioShopGotRotomMowText,
    ISLE_CurioShopGotPikachuBedText,
    ISLE_CurioShopGotTentacoolDollText,
    ISLE_CursioShopSetItUpAtHome,
    ISLE_CurioShopOwnerNotEnoughMoneyText, // Shopkeeper
    ISLE_CurioShopOwnerRefusedText, // Shopkeeper
    ISLE_CurioShopOwnerThankYouText, // Shopkeeper
    ISLE_CurioShopOwnerPikachuBedGoneText, // Shopkeeper

    // maps/SunburstHouse
    ISLE_SunburstHouseCooltrainerText, // Trainer

    // maps/Route55ManiacsHouse
    ISLE_Route55GemManiacGreetingText, // Gem Maniac
    ISLE_Route55GemManiacOfferText, // Gem Maniac / extra: price
    ISLE_Route55GemManiacThankYouText, // Gem Maniac
    ISLE_Route55GemManiacWrongItemText, // Gem Maniac
    ISLE_Route55GemManiacNoItemText, // Gem Maniac
    ISLE_Route55RuinManiacGreetingText, // Ruin Maniac
    ISLE_Route55RuinManiacOfferText, // Ruin Maniac / extra: price
    ISLE_Route55RuinManiacThankYouText, // Ruin Maniac
    ISLE_Route55RuinManiacWrongItemText, // Ruin Maniac
    ISLE_Route55RuinManiacNoItemText, // Ruin Maniac
    ISLE_Route55GourmetManiacGreetingText, // Gourmet
    ISLE_Route55GourmetManiacOfferText, // Gourmet / extra: price
    ISLE_Route55GourmetManiacThankYouText, // Gourmet
    ISLE_Route55GourmetManiacWrongItemText, // Gourmet
    ISLE_Route55GourmetManiacNoItemText, // Gourmet
    ISLE_Route55ManiacHouseOwnerText, // Owner
    ISLE_Route55ManiacHouseOwnerText2, // Owner

    // maps/PinkanHouse
    ISLE_PinkanHouseOfficerText, // Officer

    // maps/Route56KinnowGate
    ISLE_Route56KinnowGate_MapEvents_DayText, // Officer Jenny
    ISLE_Route56KinnowGate_MapEvents_NightText, // Officer Jenny

    // maps/KinnowIslandRoute57Gate
    ISLE_KinnowIslandRoute57Gate_MapEvents_DayText, // Officer Jenny
    ISLE_KinnowIslandRoute57Gate_MapEvents_NightText, // Officer Jenny

    // maps/Route58NavelGate
    ISLE_Route58NavelGate_MapEvents_DayText, // Officer Jenny
    ISLE_Route58NavelGate_MapEvents_NightText, // Officer Jenny

    // maps/NavelLowerStation
    ISLE_NavelLowerStationBoard_Prompt, // Attendant

    // maps/NavelUpperStation
    ISLE_NavelUpperStationRangi_Dialogue, // Rangi
    ISLE_NavelUpperStationBoard_Prompt, // Attendant
    ISLE_NavelCableLocked_Text, // Attendant

    // maps/NavelIslandPokecenter1F
    ISLE_NavelIslandPokecenter1FPCGirl_Text, // PC Girl
    ISLE_NavelIslandPokecenter1FBoarder_Text, // Boarder

    // maps/NavelIslandPokemart
    ISLE_NavelIslandMartLass_Text, // Lass

    // maps/Route59MoroGate
    ISLE_Route59MoroGate_MapEvents_DayText, // Officer Jenny
    ISLE_Route59MoroGate_MapEvents_NightText, // Officer Jenny

    // data/text/std_text
    ISLE_NurseMornText, // Nurse
    ISLE_NurseDayText, // Nurse
    ISLE_NurseEveText, // Nurse
    ISLE_NurseNiteText, // Nurse
    ISLE_NurseAskHealText, // Nurse
    ISLE_NurseTakePokemonText, // Nurse
    ISLE_NurseReturnPokemonText, // Nurse
    ISLE_NurseGoodbyeText, // Nurse
    ISLE_NursePokerusText, // Nurse
    ISLE_DifficultBookshelfText,
    ISLE_PictureBookshelfText,
    ISLE_MagazineBookshelfText,
    ISLE_MerchandiseShelfText,
    ISLE_LookTownMapText,
    ISLE_WindowText,
    ISLE_TVText,
    ISLE_TrashCanText,
    ISLE_PokecenterSignText,
    ISLE_MartSignText,
    ISLE_Pokecenter2FSignText,

    // engine/events/overworld
    ISLE_SkyMonScriptText,
    ISLE_DepthsMonScriptText,

    // engine/phone/scripts/faith
    ISLE_FaithOfferNumberText, // Faith
    ISLE_FaithRegisteredNumberText,
    ISLE_FaithPhoneFullText,

    // data/events/npc_trade_text
    ISLE_CharlieTradeIntroText, // Charlie
    ISLE_CharlieTradeCancelText, // Charlie
    ISLE_CharlieTradeWrongText, // Charlie
    ISLE_CharlieTradeCompleteText, // Charlie
    ISLE_CharlieTradeAfterText, // Charlie

    // data/text/pokescan
    ISLE_PokeScanTextIntroduction, // Charity
    ISLE_PokeScanTextNeedMore, // Charity / extra: number still needed
    ISLE_PokeScanTextReward, // Charity
    ISLE_PokeScanTextInstructions, // Charity

    // engine/games/target_practice
    ISLE_SentaPracticeScript_PerfectText, // Senta
    ISLE_SentaPracticeScript_GoldText, // Senta
    ISLE_SentaPracticeScript_SilverText, // Senta
    ISLE_SentaPracticeScript_BronzeText, // Senta
    ISLE_SentaPracticeScript_InviteText, // Senta
    ISLE_SentaPracticeScript_Rules, // Senta

    // engine/games/wave_race
    ISLE_WaveRaceInvite_Invite, // Cissy
    ISLE_WaveRaceInvite_Rules, // Cissy

    // maps/PlayersHouse1F
    ISLE_RotomFormChangeSucceededText,
    ISLE_RotomFormChangeFailedText,

    // engine/events/millsweet_fishing
    ISLE_MillsweetDisablePondText, // Angler
    ISLE_MillsweetEnablePondText, // Angler
    ISLE_MillsweetNormalFishingText,
    ISLE_MillsweetPondFishingText,

    // engine/events/incubator
    ISLE_IncubatorDepositText,
    ISLE_IncubatorChooseMonText,
    ISLE_IncubatorCancelledText,
    ISLE_IncubatorLastMonText,
    ISLE_IncubatorLastHealthyMonText,
    ISLE_IncubatorRemoveMailText,
    ISLE_IncubatorOnlyMagikarpText,
    ISLE_IncubatorDepositedText,
    ISLE_IncubatorPartyFullText,
    ISLE_IncubatorWithdrawnText,
    ISLE_IncubatorGrewText,
    ISLE_IncubatorLovedText,
    ISLE_IncubatorNoEffectText,
    ISLE_IncubatorCorruptText,

    // data/text/common_1
    ISLE_FruitBearingTreeText,
    ISLE_HeyItsFruitText, // extra: fruit
    ISLE_ObtainedFruitText, // extra: fruit
    ISLE_FruitPackIsFullText,
    ISLE_NothingHereText,
    ISLE_RepelWoreOffText,
    ISLE_PlayerFoundItemText, // extra: item

    // data/text/common_2
    ISLE_BadgeRequiredText,
    ISLE_UseCutText, // extra: Pokemon
    ISLE_CutNothingText,
    ISLE_UsedSurfText, // extra: Pokemon
    ISLE_CantSurfText,
    ISLE_AlreadySurfingText,
    ISLE_UsedDiveText, // extra: Pokemon
    ISLE_CantDiveText,
    ISLE_CanDiveText,
    ISLE_AskDiveDownText,
    ISLE_AskDiveUpText,
    ISLE_AskSurfText,
    ISLE_UseWaterfallText, // extra: Pokemon
    ISLE_HugeWaterfallText,
    ISLE_AskWaterfallText,
    ISLE_UseDigText, // extra: Pokemon
    ISLE_CantUseDigText,
    ISLE_AlreadyUsingStrengthText,
    ISLE_UseStrengthText, // extra: Pokemon
    ISLE_MoveBoulderText, // extra: Pokemon
    ISLE_AskStrengthText,
    ISLE_BouldersMoveText,
    ISLE_BouldersMayMoveText,
    ISLE_UseWhirlpoolText, // extra: Pokemon
    ISLE_MayPassWhirlpoolText,
    ISLE_AskWhirlpoolText,
    ISLE_UseHeadbuttText, // extra: Pokemon
    ISLE_HeadbuttNothingText,
    ISLE_AskHeadbuttText,
    ISLE_UseRockSmashText, // extra: Pokemon
    ISLE_MaySmashText,
    ISLE_AskRockSmashText,
    ISLE_AskDigSpotText,
    ISLE_DigSpotNeedDigText,
    ISLE_DigSpotAlreadyDugText,
    ISLE_RodBiteText,
    ISLE_RodNothingText,
    ISLE_AskCutText,
    ISLE_CanCutText,
    ISLE_FoundItemText, // extra: item
    ISLE_CantCarryItemText,

    // data/text/common_3
    ISLE_ReceivedItemText, // extra: item
    ISLE_PutItemInPocketText, // extra: item, pocket
    ISLE_PocketIsFullText, // extra: pocket
    ISLE_MartHowManyText, // Clerk
    ISLE_MartFinalPriceText, // Clerk / extra: quantity, item, price
    ISLE_NothingToSellText,
    ISLE_MartSellHowManyText, // Clerk
    ISLE_MartSellPriceText, // Clerk / extra: price
    ISLE_MartWelcomeText, // Clerk
    ISLE_MartThanksText, // Clerk
    ISLE_MartNoMoneyText, // Clerk
    ISLE_MartPackFullText,
    ISLE_MartCantBuyText, // Clerk
    ISLE_MartComeAgainText, // Clerk
    ISLE_MartAskMoreText, // Clerk
    ISLE_MartBoughtText, // extra: price, item
    ISLE_AskGiveNicknameText, // extra: species

    // menus/IvysHouse
    ISLE_HopeMenu_1,
    ISLE_HopeMenu_2,
    ISLE_HopeMenu_3,
    ISLE_HopeMenu_4,

    // menus/MikanIslandBerryMasterHouse
    ISLE_BerryGDMenu_1,
    ISLE_BerryGDMenu_2,
    ISLE_BerryGDMenu_3,
    ISLE_BerryGDMenu_4,
    ISLE_BerryGDColors_1,
    ISLE_BerryGDColors_2,
    ISLE_BerryGDColors_3,
    ISLE_BerryGDColors_4,
    ISLE_BerryGDColors_5,
    ISLE_BerryGDColors_6,

    // menus/MikanRanchHouse
    ISLE_RanchBreeds_1,
    ISLE_RanchBreeds_2,
    ISLE_RanchBreeds_3,
    ISLE_RanchBreeds_4,

    // maps/TangeloIsland
    ISLE_TangeloRocketText1_Part2, // ???
    ISLE_LaprasText_Part2,

    // maps/TangeloJungle
    ISLE_TangeloCrossDratiniText_Part2, // Cross
    ISLE_TangeloCrossEncounterText_Part2, // Cross

    // maps/MandarinNorth
    ISLE_MandarinNorthLookerText3_Part2, // Looker

    // maps/SunburstIsland
    ISLE_SunburstIslandBrockText2_Part2, // ???
    ISLE_SunburstIslandBrockText3_Part2, // Brock / continued
    ISLE_SunburstIslandBrockText3_Part3, // Mateo

    // maps/CrystalCaveB1F
    ISLE_CrystalCaveB1FCrystalOnixEventText1_Part2, // Mateo / continued
    ISLE_CrystalCaveB1FCrystalOnixEventText1_Part3, // Brock
    ISLE_CrystalCaveB1FCrystalOnixEventText2_Part2, // Mateo
    ISLE_CrystalCaveB1FCrystalOnixEventText3_Part2, // Mateo
    ISLE_CrystalCaveB1FCrystalOnixEventText4_Part2, // Mateo
    ISLE_CrystalCaveB1FCrystalOnixText3_Part2, // Brock
    ISLE_CrystalCaveB1FCrystalOnixText3a_Part2, // Brock

    // maps/TangeloIslandPokecenter1F
    ISLE_TraceyTangeloCenterText2_Part2, // Tracey

    // maps/AriasHouse
    ISLE_Gossip1Text2_Part2, // Aria / continued
    ISLE_Gossip1Text2_Part3, // Luna
    ISLE_Gossip2Text_Part2, // Aria
    ISLE_Gossip3Text_Part2, // Aria
    ISLE_Gossip4Text_Part2, // Aria
    ISLE_Gossip4Text2_Part2, // Aria
    ISLE_Gossip5Text2_Part2, // Aria
    ISLE_Gossip6Text2_Part2, // Aria

    // maps/RaticateRadioB2F
    ISLE_RaticateRadioB2FLookerText1_Part2, // Butch / continued
    ISLE_RaticateRadioB2FLookerText1_Part3, // Looker
    ISLE_RaticateRadioB2FLookerText2_Part2, // Looker / continued
    ISLE_RaticateRadioB2FLookerText2_Part3, // Butch
    ISLE_RaticateRadioB2FYellowText_Part2, // Looker
    ISLE_RaticateRadioB2FYellowText2_Part2, // No. 1000 / continued
    ISLE_RaticateRadioB2FYellowText2_Part3, // Butch
    ISLE_RaticateRadioB2FButchCassidyText_Part2, // Cassidy
    ISLE_RaticateRadioB2FYellowText3_Part2, // Yellow / extra: agent number

    // maps/MateosHouse
    ISLE_MateosHouseBrockText1_Part2, // Brock

    // engine/events/pokeblocks
    ISLE_MakePokeblockFromBerry_ConfirmText, // Berry Master's Grandkid / extra: berry
    ISLE_MakePokeblockFromBerry_NotBerryText, // Berry Master's Grandkid
    ISLE_COUNT
} IslandLine;

// Text contains intentional paragraph breaks only. A blank speaker requests
// an unlabelled message box. Use extra for the named buffer in the comments.
// A few shared shop/item strings use multiple fields separated by '\n'.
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
