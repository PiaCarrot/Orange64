// Compare each stage of a Safari turn with the supplied GBC project.
// Supply only RandomRange's output. The original cartridge computes
// the species table, catch factors, carry and mood counters.
fn safari(g:&mut GameBoy,s:&Table,serial:usize,row:&[u16]) {
    let [species,rate,factor,eat,angry,mode,roll,delay]=*row else {panic!("bad Safari case {row:?}")};
    write(g,0xff70,1);
    for a in 0xc000..0xe000 {write(g,a,0);}
    for a in 0xff80..0xffff {write(g,a,0);}
    write(g,s["hCGB"].addr,1);
    let id=local(g,s,"Pokemon",species);
    write(g,s["wTempEnemyMonSpecies"].addr,id);
    write(g,s["wEnemyMonCatchRate"].addr,rate);
    let values=|gb:&mut GameBoy| -> [u8;3] {
        ["wSafariCatchFactor","wSafariEatingTurns","wSafariAngryTurns"].map(|name|gb.mmu.read_byte(s[name].addr))
    };
    call(g,s,"SafariInitEncounter");
    let [initial,food,rage]=values(g);
    assert_eq!((food,rage),(0,0));
    let escape=g.mmu.read_byte(s["wSafariEscapeFactor"].addr);
    for (k,n) in [("wSafariCatchFactor",factor),("wSafariEatingTurns",eat),("wSafariAngryTurns",angry)] {
        write(g,s[k].addr,n);
    }
    execute(g,s,"SafariRollFlee",Some(("RandomRange",roll as u8)));
    let flee=(g.cpu.f>>4)&1;
    if mode!=0 {
        let action=if mode==1 {"SafariThrowBait"} else {"SafariThrowRock"};
        execute(g,s,action,Some(("RandomRange",delay as u8)));
    }
    let [now,f1,r1]=values(g);
    if mode!=0 && flee==0 {call(g,s,"SafariAdvanceMood");}
    let [after,f2,r2]=values(g);
    println!("{serial} {initial} {escape} {flee} {now} {f1} {r1} {after} {f2} {r2}");
}
