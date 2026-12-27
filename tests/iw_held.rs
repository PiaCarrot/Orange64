// Execute the cartridge routine through its return. The presentation
// helpers would otherwise wait on input or on the disabled screen. Skip
// only those calls, matching the ROM bank as well as the program counter.
// The item checks, HP arithmetic, stat changes, consumption and party
// updates all still run on VibeEmu's emulated CPU.
fn held_call(g:&mut GameBoy,s:&Table,label:&str,rolls:&[u8]) {
    let used=run_item_command(g,s,label,rolls);
    assert_eq!(used,rolls.len(),"{label}: unused BattleRandom input");
}

// Return the actual number of draws. Focus Band may check a random byte
// even when the hit leaves the holder with HP to spare.
fn run_item_command(g:&mut GameBoy,s:&Table,label:&str,rolls:&[u8])->usize {
    let mut random=rolls.iter();
    let random_pc=s["BattleRandom"].addr;
    assert!(random_pc<0x4000);
    let skip=["ItemRecoveryAnim","StdBattleTextbox","BattleTextbox",
              "UpdateHPBarBattleHuds","RefreshBattleHuds",
              "PlayStatRiseAnimation","PlayStatFallAnimation","AnimateHPBar",
              "AnimateFailedMove","StdAbilityTextbox","UpdateEnemyHUD","UpdatePlayerHUD",
              "BattleCommand_LowerSubNoAnim","AppearUserLowerSub","PlayMultiStatRiseAnimation"].map(|name|s[name]);
    let bank=s["hROMBank"].addr;
    let f=s[label];
    assert!(f.addr>=0x4000 && f.bank<256);
    write(g,0x2000,f.bank);
    write(g,bank,f.bank);
    g.cpu.sp=s["wStackTop"].addr-2;
    write(g,g.cpu.sp,0);
    write(g,g.cpu.sp+1,0xc1);
    g.cpu.pc=f.addr;
    for _ in 0..320_000 {
        let pc=g.cpu.pc;
        if pc==0xc100 {return rolls.len()-random.len();}
        if pc==random_pc || skip.iter().any(|k| k.addr==pc && (pc<0x4000 || k.bank==g.mmu.read_byte(bank) as u16)) {
            if pc==random_pc {
                // Match host input for Starf and Focus Band. The cartridge
                // still performs the roll rejection or threshold comparison.
                g.cpu.a=*random.next().expect("unexpected BattleRandom");
            }
            let sp=g.cpu.sp;
            g.cpu.pc=u16::from_le_bytes([g.mmu.read_byte(sp),g.mmu.read_byte(sp+1)]);
            g.cpu.sp+=2;
            continue;
        }
        if g.cpu.faulted || g.cpu.stopped || g.cpu.halted {break;}
        g.cpu.step(&mut g.mmu);
    }
    panic!("{label} stopped at {:02x}:{:04x} SP {:04x}",g.mmu.read_byte(bank),g.cpu.pc,g.cpu.sp);
}

fn held(g:&mut GameBoy,s:&Table,kind:&str,row:&[u16])->i32 {
    let [side,_,item,block,hp,max_hp,x,y]=*row else {panic!("bad held item row {row:?}")};
    let prefix=if side==0 {"wPlayer"}else{"wEnemy"};
    let mon=if side==0 {"wBattleMon"}else{"wEnemyMon"};
    let party=if side==0 {"wPartyMon1"}else{"wOTPartyMon1"};
    let other=if side==0 {"wEnemyMon"}else{"wBattleMon"};
    let addr=|p:&str,k:&str| s[format!("{p}{k}").as_str()].addr;
    let at=|k:&str| addr(prefix,k);
    let field=|k:&str| addr(mon,k);
    let id=local(g,s,"Item",item);
    for p in [mon,party] {
        write(g,addr(p,"Item"),id);
        big(g,addr(p,"HP"),hp);
        big(g,addr(p,"MaxHP"),max_hp);
    }
    write(g,at("HealBlock"),(block==1) as u16);
    write(g,at("Embargo"),(block==2) as u16);
    if block==3 {write(g,addr(other,"RolePlayAbility"),104);} // Unnerve
    let starf=y.to_le_bytes();
    let draws=if starf[0]&7<5 {1}else{2};
    let rolled=(starf[draws-1]&7) as u16;
    for j in 0..7 {
        let stage=if kind=="statberry" || (kind=="starf" && j==rolled) {x}else{7};
        write(g,at("StatLevels")+j,stage);
        if j<5 {big(g,at("Stats")+2*j,100);}
    }
    // The PP routine and residual effects act on hBattleTurn. The
    // other passive berries address the opposing battler.
    let opposite=matches!(kind,"hpberry"|"statusberry"|"statberry"|"starf");
    write(g,s["hBattleTurn"].addr,if opposite {side^1}else{side});
    let status=|g:&mut GameBoy| {
        i32::from(g.mmu.read_byte(field("Status"))) |
        (i32::from(g.mmu.read_byte(at("SubStatus5"))&1)<<7)
    };
    let value=match kind {
        "recovery"|"barb" => {
            write(g,field("Type2"),x);
            write(g,s["wBattleTerrain"].addr,y); // TERRAIN_GRASSY=1
            held_call(g,s,if kind=="barb" {"ApplyStickyBarbDamage"}else{"ResidualPhaseEarlyRecovery.one"},&[]);
            i32::from(read(g,field("HP")))
        }
        "orb" => {
            write(g,field("Type2"),x);
            write(g,at("Screens"),4); // Safeguard
            if y==1 {write(g,s["wBattleWeather"].addr,2);}
            if y==2 {write(g,s["wBattleTerrain"].addr,2);}
            if y==3 {write(g,field("Status"),64);}
            held_call(g,s,"ApplyStatusOrb",&[]);
            status(g)
        }
        "hpberry" => {
            held_call(g,s,"HandleHPHealingItem",&[]);
            i32::from(read(g,field("HP")))
        }
        "custap" => {
            held_call(g,s,"CheckCustapBerryOrEaten",&[]);
            i32::from((g.cpu.f>>4)&1)
        }
        "statusberry" => {
            write(g,field("Status"),x&127);
            write(g,at("SubStatus5"),x>>7);
            write(g,at("SubStatus3"),y<<7);
            held_call(g,s,"UseHeldStatusHealingItem",&[]);
            held_call(g,s,"UseConfusionHealingItem",&[]);
            status(g)+256*i32::from(g.mmu.read_byte(at("SubStatus3"))>>7)
        }
        "ppberry" => {
            let first=local(g,s,"Move",33); // Tackle
            let second=local(g,s,"Move",x);
            let ups=y/4;
            let empty=y%4;
            for p in [mon,party] {
                write(g,addr(p,"Moves"),first);
                write(g,addr(p,"Moves")+1,second);
                write(g,addr(p,"PP"),if empty==0 {0}else{4});
                write(g,addr(p,"PP")+1,(ups<<6)+(empty==2) as u16);
            }
            held_call(g,s,"HandleMysteryberry.do_it",&[]);
            let pp=read(g,field("PP"));
            assert_eq!(pp,read(g,addr(party,"PP")),"party vs battler's PP: {row:?}");
            assert_eq!((pp>>6)&3,ups,"PP Ups: {row:?}");
            i32::from(64*(pp>>8)+(pp&63))
        }
        "statberry"|"starf" => {
            let random=if kind=="starf" {&starf[..draws]}else{&[]};
            held_call(g,s,"UseHeldStatBoostItem",random);
            let mut result=i32::from((g.mmu.read_byte(at("SubStatus4"))>>3)&1);
            for j in 0..7 {result=result*16+i32::from(g.mmu.read_byte(at("StatLevels")+j));}
            result
        }
        _ => panic!("bad held item group {kind}"),
    };
    let remaining=g.mmu.read_byte(field("Item"));
    assert_eq!(remaining,g.mmu.read_byte(addr(party,"Item")),"party vs battler: {kind} {row:?}");
    assert!(remaining==0 || remaining==id as u8,"unexpected held item: {kind} {row:?}");
    if remaining==0 {-1-value}else{value}
}
