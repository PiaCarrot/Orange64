// Drive the supplied IslandWalker GBC build through its normal damage commands.
// Input is produced by damage_cases.c. No ROM or emulator code ships on N64.
use std::{collections::HashMap, env, fs, io::{self,BufRead}, path::Path};
use vibe_emu_core::{cartridge::Cartridge, gameboy::GameBoy, hardware::Model};

#[derive(Clone,Copy)]
struct Symbol { bank:u16, addr:u16 }
type Table<'a>=HashMap<&'a str,Symbol>;

fn write(g:&mut GameBoy,at:u16,n:u16){g.mmu.write_byte(at,n as u8)}
fn big(g:&mut GameBoy,at:u16,n:u16){write(g,at,n>>8);write(g,at+1,n)}
fn read(g:&mut GameBoy,at:u16)->u16{
    u16::from_be_bytes([g.mmu.read_byte(at),g.mmu.read_byte(at+1)])
}
fn call(g:&mut GameBoy,s:&Table,label:&str){execute(g,s,label,None)}
fn execute(g:&mut GameBoy,s:&Table,label:&str,variation:Option<(&str,u8)>){
    let random=variation.map(|(key,_)|s[key].addr).unwrap_or(0xffff);
    let f=s[label];
    if f.addr>=0x4000 {
        assert!(f.bank<256);
        write(g,0x2000,f.bank);
        write(g,s["hROMBank"].addr,f.bank);
    }
    // Use the normal WRAM stack and a sentinel return address.
    g.cpu.sp=s["wStackTop"].addr-2;
    write(g,g.cpu.sp,0);
    write(g,g.cpu.sp+1,0xc1);
    g.cpu.pc=f.addr;
    for _ in 0..320_000 {
        if g.cpu.pc==0xc100 { return; }
        if g.cpu.pc==random {
            // Supply only the random byte. The cartridge performs the
            // rotation, range test, multiplication, division and caps.
            g.cpu.a=variation.unwrap().1;
            let sp=g.cpu.sp;
            g.cpu.pc=u16::from_le_bytes([g.mmu.read_byte(sp),g.mmu.read_byte(sp+1)]);
            g.cpu.sp+=2;
            continue;
        }
        if g.cpu.faulted || g.cpu.stopped || g.cpu.halted { break; }
        g.cpu.step(&mut g.mmu);
    }
    panic!("{} stopped at {:02x}:{:04x} SP {:04x}",label,g.mmu.read_byte(s["hROMBank"].addr),g.cpu.pc,g.cpu.sp);
}
fn local(g:&mut GameBoy,s:&Table,kind:&str,n:u16)->u16{
    if n==0 {return 0;}
    [g.cpu.h,g.cpu.l]=n.to_be_bytes();
    call(g,s,&format!("Get{}IDFromIndex",kind));
    let id=g.cpu.a;
    call(g,s,&format!("Get{}IndexFromID",kind));
    assert_eq!(n,u16::from_be_bytes([g.cpu.h,g.cpu.l]),"{} index round-trip {}",kind,id);
    assert_ne!(id,0);
    id as u16
}
fn run(g:&mut GameBoy,s:&Table,serial:usize,row:&[u16]){
    let (row,extra)=row.split_at(36);
    let [side,level,mv,effect,power,kind,crit,weather,terrain,screen,att,def,boost,guard,
         user,foe,ua,da,ui,di,us,ds,uh,dh,ut,ut2,dt,dt2,roll,double,spread,partner,
         streak,minimized,hidden,vanish]=*row else {panic!("bad case {row:?}")};
    let options=if extra.is_empty(){&[0,0,0,0,0,0,109,109,0,0,0,0,0][..]}else{extra};
    let [command,pp,acted,hurt,lost,gravity,user_speed,target_speed,rollout,fury,rage,echo,curled]=*options
        else {panic!("bad command options {options:?}")};
    write(g,0xff70,2);
    for a in 0xd000..0xe000 {write(g,a,0);}
    write(g,s["wDoublesFieldAbilities"].addr+if side==0{3}else{1},partner);
    if streak>0 {
        let mark=s[if side==0{"wPlayerMetronome"}else{"wEnemyMetronome"}].addr;
        write(g,mark,mv);write(g,mark+1,mv>>8);write(g,mark+2,128+streak);
    }
    write(g,0xff70,1);
    for a in 0xc000..0xe000 {write(g,a,0);}
    for a in 0xff80..0xffff {write(g,a,0);}
    write(g,s["hCGB"].addr,1);
    write(g,s["wBattleMode"].addr,2);
    write(g,s["wDoubleBattle"].addr,double);
    write(g,s["wDoublesSpread"].addr,spread<<1);
    write(g,s["wAreaSlots"].addr+1,2);
    write(g,s["hBattleTurn"].addr,side);
    write(g,s["wCriticalHit"].addr,crit);
    write(g,s["wGravity"].addr,gravity);
    write(g,s["wEchoedVoiceChain"].addr,echo);
    write(g,s["wBattleWeather"].addr,weather);
    write(g,s["wBattleTerrain"].addr,[0,3,1,2,4][terrain as usize]);
    let atk=local(g,s,"Move",mv);
    for (a,species,ability,item,status,hp,ty,ty2) in
        [(true,user,ua,ui,us,uh,ut,ut2),(false,foe,da,di,ds,dh,dt,dt2)] {
        let player=a==(side==0);
        let prefix=if player{"wBattleMon"}else{"wEnemyMon"};
        let owner=if player{"Player"}else{"Enemy"};
        let field=|name:&str| s[format!("{prefix}{name}").as_str()].addr;
        let active=|name:&str| s[format!("w{owner}{name}").as_str()].addr;
        let id=local(g,s,"Pokemon",species);
        let held=local(g,s,"Item",item);
        write(g,field("Species"),id);
        write(g,s[if player{"wPartyMon1Species"}else{"wOTPartyMon1Species"}].addr,id);
        write(g,s[if player{"wTempBattleMonSpecies"}else{"wTempEnemyMonSpecies"}].addr,id);
        write(g,field("Level"),level);
        write(g,field("Status"),status);
        write(g,field("RolePlayAbility"),ability);
        write(g,field("Item"),held);
        write(g,field("Type1"),ty);
        write(g,field("Type2"),ty2);
        big(g,field("HP"),hp);
        big(g,field("MaxHP"),300);
        for j in 0..7 {
            write(g,active("StatLevels")+j,match j {0|3 if a=>boost,1|4 if !a=>guard,_=>7});
            if j<5 {
                let raw=match j {0|3 if a=>att,1|4 if !a=>def,2 if a=>user_speed,2=>target_speed,_=>109};
                big(g,active("Stats")+2*j,raw);
                big(g,field("Stats")+2*j,raw);
            }
        }
        if a {
            write(g,field("PP"),pp);
            write(g,active("SubStatus2"),curled | (lost<<1));
            write(g,active("RolloutCount"),rollout);
            write(g,active("FuryCutterCount"),fury);
            write(g,active("RageFistHits"),rage);
            write(g,s[if player{"wCurPlayerMove"}else{"wCurEnemyMove"}].addr,atk);
            for (i,n) in [atk,effect,power,kind,255,20,0].iter().enumerate(){
                write(g,active("MoveStruct")+i as u16,*n);
            }
        } else {
            write(g,active("AttackPending"),1-acted);
            write(g,active("AssuranceDamage"),hurt);
            write(g,active("Screens"),screen);
            write(g,active("Minimized"),minimized);
            write(g,active("SubStatus3"),hidden);
            if vanish!=0 {
                let other=local(g,s,"Move",vanish);
                write(g,active("MoveStruct"),other);
            }
        }
    }
    call(g,s,"CalcPlayerStats");
    call(g,s,"CalcEnemyStats");
    call(g,s,"BattleCommand_DamageStats");
    let power=["","LowKick","WringOut","EruptionPower","TrumpCard","RevengePower",
               "PaybackPower","FacadePower","SmellingSaltPower","ConditionalMove"];
    if (1..10).contains(&command) {
        call(g,s,&format!("BattleCommand_{}",power[command as usize]));
    }
    let (b,c,d,e)=(g.cpu.b,g.cpu.c,g.cpu.d,g.cpu.e);
    call(g,s,"BattleCommand_DamageCalc");
    let initial=read(g,s["wCurDamage"].addr);
    call(g,s,"BattleCommand_Stab");
    let end=read(g,s["wCurDamage"].addr);
    let factor=g.mmu.read_byte(s["wTypeMatchup"].addr);
    if command==10 {call(g,s,"BattleCommand_RolloutPower");}
    execute(g,s,"BattleCommand_DamageVariation",Some(("BattleRandom",(roll as u8).rotate_left(1))));
    if hidden==64 {call(g,s,"BattleCommand_DoubleFlyingDamage");}
    if hidden==32 {call(g,s,"BattleCommand_DoubleUndergroundDamage");}
    let varied=read(g,s["wCurDamage"].addr);
    println!("{serial} {b} {c} {d} {e} {initial} {factor} {end} {varied}");
}

include!("iw_capture.rs");
include!("iw_safari.rs");

fn main(){
    let args:Vec<String>=env::args().collect();
    let root=Path::new(&args[1]);
    let symbols=fs::read_to_string(root.join("pokeiw.sym")).unwrap();
    let s:Table=symbols.lines().filter_map(|line|{
        let mut cols=line.split_whitespace();
        let (bank,addr)=cols.next()?.split_once(':')?;
        Some((cols.next()?,Symbol{bank:u16::from_str_radix(bank,16).ok()?,addr:u16::from_str_radix(addr,16).ok()?}))
    }).collect();
    let mut gb=GameBoy::new(Model::Cgb(Default::default()));
    gb.load_cart(Cartridge::from_bytes(fs::read(root.join("pokeiw.gbc")).unwrap()));
    gb.cpu.ime=false;
    write(&mut gb,0xffff,0);
    write(&mut gb,0xff40,0);
    for line in io::stdin().lock().lines(){
        let line=line.unwrap();
        let mut cols=line.split_whitespace();
        let serial:usize=cols.next().unwrap().parse().unwrap();
        let row:Vec<u16>=cols.map(|s|s.parse().unwrap()).collect();
        if row.len()==8 {safari(&mut gb,&s,serial,&row);}
        else if row.len()==25 {capture(&mut gb,&s,serial,&row);}
        else {run(&mut gb,&s,serial,&row);}
    }
}
