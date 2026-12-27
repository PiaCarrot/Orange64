// These are direct calls into the ROM, using the presentation-only skips in
// iw_held.rs. All rows begin on the attacking side, including Natural Gift.
fn attack(g:&mut GameBoy,s:&Table,kind:&str,row:&[u16])->i32 {
    let [side,_,defender,item,flags,mv,ty,effect,factor,damage,hp,max_hp,random]=*row
        else {panic!("bad attack row {row:?}")};
    let d=side^1;
    let holder=if kind=="gift" {side}else{d};
    let mon=|i:u16| if i==0 {"wBattleMon"}else{"wEnemyMon"};
    let party=|i:u16| if i==0 {"wPartyMon1"}else{"wOTPartyMon1"};
    let prefix=|i:u16| if i==0 {"wPlayer"}else{"wEnemy"};
    let addr=|p:&str,name:&str| s[format!("{p}{name}").as_str()].addr;
    let at=|i:u16,k:&str| addr(prefix(i),k);
    let user=|k:&str| addr(mon(side),k);
    let target=|k:&str| addr(mon(d),k);
    let id=local(g,s,"Item",item);
    let anim=local(g,s,"Move",mv);
    write(g,s["hBattleTurn"].addr,side);
    write(g,s[if side==0 {"wCurPlayerMove"}else{"wCurEnemyMove"}].addr,anim);
    write(g,at(side,"MoveStructAnimation"),anim);
    write(g,at(side,"MoveStructType"),ty);
    write(g,at(side,"MoveStructEffect"),effect);
    write(g,target("RolePlayAbility"),defender);
    for p in [mon(holder),party(holder)] {write(g,addr(p,"Item"),id);}
    for p in [mon(d),party(d)] {
        big(g,addr(p,"HP"),hp);
        big(g,addr(p,"MaxHP"),max_hp);
    }
    for j in 0..7 {
        write(g,at(d,"StatLevels")+j,7);
        if j<5 {big(g,at(d,"Stats")+2*j,100);}
    }
    if flags&1!=0 {
        write(g,at(d,"SubStatus4"),16);
        write(g,at(d,"SubstituteHP"),max_hp/4);
    }
    if flags&2!=0 {write(g,at(holder,"Embargo"),1);}
    if flags&4!=0 {write(g,at(d,"SubStatus1"),32);}
    if flags&8!=0 {write(g,at(d,"HealBlock"),1);}
    if flags&16!=0 {big(g,at(holder,"KnockedOffItems"),item.swap_bytes());}
    if flags&32!=0 {write(g,at(d,"SubStatus1"),4);}
    write(g,s["wTypeMatchup"].addr,factor);
    write(g,s["wTypeModifier"].addr,factor);
    big(g,s["wCurDamage"].addr,damage);
    let value=match kind {
        "resist" => {
            let entry=if mv==165 {"BattleCommand_Stab"}else{"ApplyTypeResistBerry"};
            held_call(g,s,entry,&[]);
            assert_eq!(g.mmu.read_byte(s["wTypeMatchup"].addr),factor as u8,"matchup: {row:?}");
            i32::from(read(g,s["wCurDamage"].addr))
        }
        "confusion" => {
            write(g,s["hBattleTurn"].addr,d);
            // Test the Sash from matched incoming damage. The earlier
            // GBC HitSelfInConfusion reads Attack's low byte after
            // replacing H in the HL pointer, so the ROM reads a different
            // address on each side. The port uses the actual Attack.
            write(g,s["wIsConfusionDamage"].addr,1);
            held_call(g,s,"ConfusionFocusSash",&[]);
            g.cpu.c=1; // self-damage ignores the user's Substitute
            held_call(g,s,if d==0 {"DoPlayerDamage"}else{"DoEnemyDamage"},&[]);
            256*i32::from(read(g,target("HP")))+i32::from(g.mmu.read_byte(at(d,"SubstituteHP")))
        }
        "survival" => {
            // False Swipe runs its own clamp before ApplyDamage.
            if mv==206 {held_call(g,s,"BattleCommand_FalseSwipe",&[]);}
            let draws=run_item_command(g,s,"BattleCommand_ApplyDamage",&[random as u8]);
            // A broken Substitute leaves a stale HP byte behind.
            let doll=if g.mmu.read_byte(at(d,"SubStatus4"))&16!=0 {
                g.mmu.read_byte(at(d,"SubstituteHP"))
            }else{0};
            2*(256*i32::from(read(g,target("HP")))+i32::from(doll))+draws as i32
        }
        "trigger" => {
            held_call(g,s,"CheckReactiveStatItem",&[]);
            let mut stages=0;
            for j in 0..7 {stages=16*stages+i32::from(g.mmu.read_byte(at(d,"StatLevels")+j));}
            stages
        }
        "reactive" => {
            // wCurDamage describes the last strike. The cumulative damage
            // field may also contain damage taken in an earlier strike.
            big(g,at(d,"DamageTaken"),max_hp-hp);
            held_call(g,s,"ApplyEnigmaBerry",&[]);
            held_call(g,s,"TryActivateReactiveBerries",&[]);
            let def=i32::from(g.mmu.read_byte(at(d,"StatLevels")+1));
            let spd=i32::from(g.mmu.read_byte(at(d,"StatLevels")+4));
            ((i32::from(read(g,user("HP")))*256+i32::from(read(g,target("HP"))))*16+def)*16+spd
        }
        "gift" => {
            big(g,s["wBattleScriptBufferAddress"].addr,s["wBattleScriptBuffer"].addr.swap_bytes());
            held_call(g,s,"DoNaturalGift",&[]);
            if id==0 || g.mmu.read_byte(user("Item"))!=0 {0}
            else {
                i32::from(g.mmu.read_byte(at(side,"MoveStructType")))*256+
                i32::from(g.mmu.read_byte(at(side,"MoveStructPower")))
            }
        }
        _ => panic!("unsupported hit case {kind}"),
    };
    let remaining=g.mmu.read_byte(addr(mon(holder),"Item"));
    assert!(remaining==0 || remaining==id as u8,"unexpected held item: {kind} {row:?}");
    assert_eq!(remaining,g.mmu.read_byte(addr(party(holder),"Item")),"party vs active: {kind} {row:?}");
    let consumed=item!=0 && remaining==0;
    assert_eq!(read(g,at(holder,"RecycleItems")).swap_bytes(),if consumed {item}else{0},
               "Recycle slot: {kind} {row:?}");
    if consumed {-1-value}else{value}
}
