// Replay SetBallCaptureChance, including the original key item lookup,
// fishing ability, displayed time, Dex bit count and critical roll.
fn capture(g:&mut GameBoy,s:&Table,serial:usize,row:&[u16]) {
    let [ball,user,level,ability,gender,foe,base,foe_level,status,maximum,hp,foe_gender,
        first,second,rate,fishing,surfing,cave,night,turn,count,known,charm,key,roll]=*row
        else {panic!("bad capture case {row:?}")};
    write(g,0xff70,1);
    for a in 0xc000..0xe000 {write(g,a,0);}
    for a in 0xff80..0xffff {write(g,a,0);}
    write(g,s["hCGB"].addr,1);
    write(g,s["wBattleMode"].addr,1);
    let active=local(g,s,"Pokemon",user);
    let wild=local(g,s,"Pokemon",foe);
    let item=local(g,s,"Item",ball);
    for (name,n) in [
        ("wTempBattleMonSpecies",active),("wBattleMonSpecies",active),("wPartyMon1Species",active),
        ("wBattleMonLevel",level),("wPartyMon1Gender",gender),("wBattleMonGender",gender),
        ("wBattleMonRolePlayAbility",ability),("wTempEnemyMonSpecies",wild),("wEnemyMonSpecies",wild),
        ("wEnemyMonLevel",foe_level),("wEnemyMonStatus",status),("wEnemyMonGender",foe_gender),
        ("wEnemyMonType1",first),("wEnemyMonType2",second),("wEnemyMonCatchRate",rate),
        ("wBattleType",4*fishing),("wPlayerState",4*surfing),("wEnvironment",4*cave),
        ("wTimeOfDay",2*night),("wTotalBattleTurns",turn),("wCurItem",item)
    ] {write(g,s[name].addr,n);}
    big(g,s["wEnemyMonMaxHP"].addr,maximum);
    big(g,s["wEnemyMonHP"].addr,hp);
    // TryCriticalCapture counts the first 50 bytes only. Add or exclude
    // the current species independently for the Repeat Ball.
    let mut owned=[0u8;63];
    let mut left=count;
    if known!=0 {
        owned[((base-1)/8) as usize]|=1<<((base-1)%8);
        if base<=400 {left-=1;}
    }
    for i in 1..=400 {
        if left==0 {break;}
        if i==base {continue;}
        owned[((i-1)/8) as usize]|=1<<((i-1)%8);
        left-=1;
    }
    assert_eq!(left,0);
    for (i,value) in owned.iter().enumerate() {write(g,s["wPokedexCaught"].addr+i as u16,*value as u16);}
    g.cpu.a=s["wKeyItems"].bank as u8;
    call(g,s,"OpenSRAM");
    write(g,s["wNumKeyItems"].addr,charm);
    write(g,s["wKeyItems"].addr,if charm==0 {255}else{key});
    write(g,s["wKeyItems"].addr+1,255);
    call(g,s,"CloseSRAM");
    execute(g,s,"SetBallCaptureChance",Some(("Random",roll as u8)));
    let value=g.mmu.read_byte(s["wFinalCatchRate"].addr);
    let critical=g.mmu.read_byte(s["wCriticalCapture"].addr);
    let wobble=if value==255 {0} else {
        let table=s["WobbleProbabilities"];
        write(g,0x2000,table.bank);
        let p=table.addr+2*value as u16;
        u16::from_le_bytes([g.mmu.read_byte(p),g.mmu.read_byte(p+1)])
    };
    println!("{serial} {value} {wobble} {critical}");
}
