// Reuse the cartridge call, symbol and runtime index helpers. For items
// that print messages during a command, see the UI skips in iw_held.rs.
#[allow(dead_code)]
mod probe {
    include!("iw_damage.rs");
    include!("iw_held.rs");
    include!("iw_attack.rs");

    fn check(g:&mut GameBoy,s:&Table,kind:&str,row:&[u16])->i32 {
        let side=row[0];
        let ability=row[1];
        write(g,0xff70,2);
        for a in 0xd000..0xe000 {write(g,a,0);}
        write(g,0xff70,1);
        for a in 0xc000..0xe000 {write(g,a,0);}
        for a in 0xff80..0xffff {write(g,a,0);}
        write(g,s["hCGB"].addr,1);
        write(g,s["wBattleMode"].addr,2);
        write(g,s["hBattleTurn"].addr,side);
        let party=if side==0 {"wPlayer"} else {"wEnemy"};
        let at=|k:&str| s[format!("{party}{k}").as_str()].addr;
        // Use the same unequipped Charmander and neutral opposing
        // ability as pair() in battle_commands.c.
        let species=local(g,s,"Pokemon",4);
        for (i,prefix) in ["wBattleMon","wEnemyMon"].iter().enumerate() {
            let key=|k:&str| s[format!("{prefix}{k}").as_str()].addr;
            write(g,key("Species"),species);
            write(g,key("RolePlayAbility"),if i as u16==side {ability}else{97}); // Illuminate
            big(g,key("HP"),100);
            big(g,key("MaxHP"),100);
        }
        let mon=if side==0 {"wBattleMon"} else {"wEnemyMon"};
        let field=|k:&str| s[format!("{mon}{k}").as_str()].addr;
        match (kind,row) {
            ("recovery"|"barb"|"orb"|"hpberry"|"statusberry"|"statberry"|"ppberry"|"starf"|"custap",_) =>
                held(g,s,kind,row),
            ("resist"|"survival"|"confusion"|"trigger"|"reactive"|"gift",_) =>
                attack(g,s,kind,row),
            ("priority",[_,_,id]) => {
                g.cpu.a=local(g,s,"Move",*id) as u8;
                call(g,s,"GetBattleMovePriority");
                // The GBC's priority byte has BASE_PRIORITY added.
                i32::from(g.cpu.a)-7
            }
            ("accuracy",[_,_,defender,user_item,target_item,weather,flags,mv,ty,acc,a,e]) => {
                let dest=if side==0 {"wEnemyMon"}else{"wBattleMon"};
                let foe=if side==0 {"wEnemy"}else{"wPlayer"};
                let opp=|k:&str|s[format!("{foe}{k}").as_str()].addr;
                let target=|k:&str|s[format!("{dest}{k}").as_str()].addr;
                let anim=local(g,s,"Move",*mv);
                let user_id=local(g,s,"Item",*user_item);
                let target_id=local(g,s,"Item",*target_item);
                write(g,s[if side==0 {"wCurPlayerMove"}else{"wCurEnemyMove"}].addr,anim);
                write(g,at("MoveStructAnimation"),anim);
                write(g,at("MoveStructType"),*ty);
                write(g,at("MoveStructAccuracy"),*acc);
                write(g,target("RolePlayAbility"),*defender);
                write(g,field("Item"),user_id);
                write(g,target("Item"),target_id);
                write(g,s["wBattleWeather"].addr,*weather);
                write(g,s["wGravity"].addr,flags&1);
                write(g,opp("AttackPending"),u16::from(flags&2==0));
                write(g,opp("SelectedAttack"),u16::from(flags&4==0));
                write(g,opp("SubStatus3"),(flags&8)<<4); // Confusion
                write(g,opp("SubStatus1"),(flags&16)>>1); // Foresight
                write(g,opp("MiracleEye"),(flags>>5)&1);
                write(g,at("Embargo"),(flags>>6)&1);
                write(g,opp("Embargo"),(flags>>7)&1);
                write(g,at("AccLevel"),*a);
                write(g,opp("EvaLevel"),*e);
                call(g,s,"BeginMoldBreakerMove");
                // Run the two consecutive calls in CheckHit. Preserve bc
                // and hl between them and stop before the random draw.
                call(g,s,"BattleCommand_CheckHit.StatModifiers");
                call(g,s,"ApplyWideBattleAccuracy");
                assert_eq!(g.cpu.b,g.mmu.read_byte(at("MoveStructAccuracy")));
                assert_eq!(user_id,u16::from(g.mmu.read_byte(field("Item"))));
                assert_eq!(target_id,u16::from(g.mmu.read_byte(target("Item"))));
                i32::from(g.cpu.b)
            }
            ("ground",[_,_,ty,root,magnet,roost,gravity,hidden]) => {
                write(g,field("Type1"),*ty);
                write(g,field("Type2"),*ty);
                write(g,at("SubStatus2"),root<<6);
                write(g,at("SubStatus3"),*hidden);
                write(g,at("MagnetRise"),*magnet);
                write(g,at("Roost"),*roost);
                write(g,s["wGravity"].addr,*gravity);
                call(g,s,"Terrain_CheckUserGrounded");
                let value=g.cpu.a;
                write(g,s["hBattleTurn"].addr,1-side);
                call(g,s,"Terrain_CheckTargetGrounded");
                assert_eq!(g.cpu.a,value,"grounded user vs target {row:?}");
                i32::from(value)
            }
            ("weather",[_,_,move_id,hidden]) => {
                let anim=local(g,s,"Move",*move_id);
                write(g,at("MoveStruct"),anim);
                write(g,at("SubStatus3"),*hidden);
                call(g,s,"HiddenUserAvoidsWeather");
                i32::from((g.cpu.f>>7)&1)
            }
            ("hiding",[_,_,move_id,hidden,attack,lock]) => {
                let opponent=if side==0 {"wEnemy"}else{"wPlayer"};
                let target=|key:&str|s[format!("{opponent}{key}").as_str()].addr;
                let hide=local(g,s,"Move",*move_id);
                let anim=local(g,s,"Move",*attack);
                write(g,target("MoveStruct"),hide);
                write(g,at("MoveStruct"),anim);
                write(g,target("SubStatus3"),*hidden);
                write(g,target("SubStatus5"),lock<<5); // SUBSTATUS_LOCK_ON
                call(g,s,"BattleCommand_CheckHit.LockOn");
                let mut landed=(g.cpu.f&0x80)==0;
                if !landed {
                    call(g,s,"BattleCommand_CheckHit.FlyDigMoves");
                    landed=g.cpu.f&0x80!=0;
                }
                let remaining=(g.mmu.read_byte(target("SubStatus5"))>>5)&1;
                i32::from(landed)+2*i32::from(remaining)
            }
            ("yawn",[_,_,noise,weather]) => {
                write(g,s["wBattleWeather"].addr,*weather);
                if *noise!=0 {
                    let singer=if side==0 {"wEnemy"} else {"wPlayer"};
                    write(g,s[format!("{singer}RolloutCount").as_str()].addr,0x81);
                    write(g,s[format!("{singer}SubStatus3").as_str()].addr,2);
                }
                write(g,s["hBattleTurn"].addr,1-side);
                call(g,s,"YawnCanSleep");
                i32::from(g.cpu.a)
            }
            ("uproar",[_,_,left,hit]) => {
                write(g,at("RolloutCount"),0x80|left);
                write(g,at("SubStatus3"),2); // SUBSTATUS_RAMPAGE
                write(g,s["wAttackMissed"].addr,1-hit);
                call(g,s,"BattleCommand_EndUproar");
                // Once the lock bit clears, the byte may still contain
                // the old Rollout count. UproarIsActive ignores it.
                call(g,s,"UproarIsActive");
                if g.cpu.a==0 {0} else {i32::from(g.mmu.read_byte(at("RolloutCount"))&127)}
            }
            ("speed",[_,_,raw,stage,status,weather,electric,tailwind]) => {
                write(g,field("Status"),*status);
                write(g,s["wBattleWeather"].addr,*weather);
                write(g,s["wBattleTerrain"].addr,3*electric); // TERRAIN_ELECTRIC
                write(g,at("Tailwind"),*tailwind);
                for j in 0..7 {
                    write(g,at("StatLevels")+j,if j==2 {*stage}else{7});
                    if j<5 {big(g,at("Stats")+2*j,if j==2 {*raw}else{100});}
                }
                call(g,s,if side==0 {"CalcPlayerStats"}else{"CalcEnemyStats"});
                call(g,s,"GetEffectiveBattleSpeeds");
                let speed=if side==0 {[g.cpu.b,g.cpu.c]}else{[g.cpu.d,g.cpu.e]};
                i32::from(u16::from_be_bytes(speed))
            }
            _ => panic!("Unknown battle command {kind} {row:?}"),
        }
    }

    pub fn compare() {
        let root=env::args_os().nth(1).map(std::path::PathBuf::from).unwrap();
        let symbols=fs::read_to_string(root.join("pokeiw.sym")).unwrap();
        let s:Table=symbols.lines().filter_map(|line| {
            let mut cols=line.split_whitespace();
            let (bank,addr)=cols.next()?.split_once(':')?;
            Some((cols.next()?,Symbol{bank:u16::from_str_radix(bank,16).ok()?,
                                      addr:u16::from_str_radix(addr,16).ok()?}))
        }).collect();
        let mut gb=GameBoy::new(Model::Cgb(Default::default()));
        gb.load_cart(Cartridge::from_bytes(fs::read(root.join("pokeiw.gbc")).unwrap()));
        gb.cpu.ime=false;
        write(&mut gb,0xffff,0);
        write(&mut gb,0xff40,0);
        let mut counts=std::collections::BTreeMap::new();
        let mut failed=0;
        for line in io::stdin().lock().lines() {
            let line=line.unwrap();
            let (input,n64)=line.split_once('|').unwrap();
            let mut cols=input.split_whitespace();
            let kind=cols.next().unwrap();
            let row:Vec<u16>=cols.map(|v|v.parse().unwrap()).collect();
            let gbc=check(&mut gb,&s,kind,&row);
            let (n,bad)=counts.entry(kind.to_owned()).or_insert((0,0));
            *n+=1;
            if gbc!=n64.trim().parse::<i32>().unwrap() {
                if *bad<5 {eprintln!("{input} N64 {n64}, GBC {gbc}");}
                *bad+=1;
                failed+=1;
            }
        }
        assert_eq!(counts.len(),23,"Missing command group");
        for (group,(n,bad)) in counts {println!("{group}: {n} cases, {bad} differences");}
        if failed!=0 {std::process::exit(1);}
    }
}

fn main() {probe::compare();}
