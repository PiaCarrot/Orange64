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
    ISLE_YoungsterJaviSeenText, // Youngster Javi
    ISLE_YoungsterJaviBeatenText, // Youngster Javi
    ISLE_YoungsterJaviAfterText, // Youngster Javi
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
