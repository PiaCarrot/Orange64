// Run the original item dispatcher against the matching C fixtures.
// Use the cartridge's own item-ID lookup, inventory and effect code.
#[allow(dead_code)]
mod probe {
    include!("iw_damage.rs");

    fn pop(g:&mut GameBoy) {
        let sp=g.cpu.sp;
        g.cpu.pc=u16::from_le_bytes([g.mmu.read_byte(sp),g.mmu.read_byte(sp+1)]);
        g.cpu.sp+=2;
    }

    // Only return immediately from presentation routines. Substitute the
    // specified party and move choices for UI input. On a rejected PP Up
    // the game asks again; back out rather than choosing another move.
    fn dispatch(g:&mut GameBoy,s:&Table,slot:u16) {
        let skip=["ClearPalettes","PrintText","StdBattleTextbox","BattleTextbox",
                  "Play_SFX_FULL_HEAL","HealHP_SFX_GFX","ItemActionTextWaitButton",
                  "WaitPressAorB_BlinkCursor","WaitSFX","PlayStatRiseAnimation",
                  "PlayStatFallAnimation","PlayMultiStatRiseAnimation"].map(|k|s[k]);
        let party=s["UseItem_SelectMon.SelectMon"];
        let moves=s["MoveSelectionScreen"];
        let bank=s["hROMBank"].addr;
        let entry=s["DoItemEffect"];
        let start_bank=s["_DoItemEffect"].bank;
        write(g,0x2000,start_bank);
        write(g,bank,start_bank);
        g.cpu.sp=s["wStackTop"].addr-2;
        write(g,g.cpu.sp,0);
        write(g,g.cpu.sp+1,0xc1);
        g.cpu.pc=entry.addr;
        let (mut mon_chosen,mut move_chosen)=(false,false);
        for _ in 0..400_000 {
            let pc=g.cpu.pc;
            if pc==0xc100 {return;}
            let mut here=|k:&Symbol| k.addr==pc && (pc<0x4000 || k.bank==g.mmu.read_byte(bank) as u16);
            if here(&party) {
                g.cpu.f=if mon_chosen {0x10}else{0}; // Carry = cancel
                mon_chosen=true;
                pop(g);
            } else if here(&moves) {
                write(g,s["wMenuCursorY"].addr,slot);
                g.cpu.f=if move_chosen {0}else{0x80}; // Nonzero = cancel
                move_chosen=true;
                pop(g);
            } else if skip.iter().any(here) {
                pop(g);
            } else {
                if g.cpu.faulted || g.cpu.stopped || g.cpu.halted {break;}
                g.cpu.step(&mut g.mmu);
            }
        }
        panic!("item dispatcher stopped at {:02x}:{:04x} SP {:04x}",
               g.mmu.read_byte(bank),g.cpu.pc,g.cpu.sp);
    }

    // Read the actual SRAM pocket after ReceiveItem and after use. The
    // ordinary Items pocket stores both bytes of the index. Berries and
    // Medicine select the high byte by pocket.
    fn quantity(g:&mut GameBoy,s:&Table,item:u16)->u32 {
        let pocket=match item>>8 {0=>"wNumItems",3=>"wNumBerries",4=>"wNumMedicine",
                                  _=>panic!("unexpected pocket for item {item}")};
        let p=s[pocket];
        g.cpu.a=p.bank as u8;
        call(g,s,"OpenSRAM");
        assert_eq!(g.mmu.read_byte(p.addr),1,"unexpected {pocket} size");
        let n=if item<256 {
            assert_eq!(read(g,p.addr+1),item);
            g.mmu.read_byte(p.addr+3)
        } else {
            assert_eq!(g.mmu.read_byte(p.addr+1),item as u8);
            g.mmu.read_byte(p.addr+2)
        };
        call(g,s,"CloseSRAM");
        n as u32
    }

    fn run_item(g:&mut GameBoy,s:&Table,row:&[u16])->Vec<u32> {
        let [item,mode,hp,max_hp,status,flags,ability,stage,slot,p0,p1,p2,p3]=*row
            else {panic!("bad medicine fixture {row:?}")};
        let pp=[p0,p1,p2,p3];
        let target=(mode==2) as u16;
        let prefix=if target==0 {"wPartyMon1"}else{"wPartyMon2"};
        let at=|p:&str,k:&str| s[format!("{p}{k}").as_str()].addr;
        let field=|k:&str| at("wBattleMon",k);
        let mon=|k:&str| at(prefix,k);
        write(g,0xff70,2);
        for a in 0xd000..0xe000 {write(g,a,0);}
        write(g,0xff70,1);
        for a in 0xc000..0xe000 {write(g,a,0);}
        for a in 0xff80..0xffff {write(g,a,0);}
        write(g,s["hCGB"].addr,1);
        call(g,s,"InitializeInventory");
        let species=local(g,s,"Pokemon",4);
        let moves=[33,63,150,166].map(|mv|local(g,s,"Move",mv));
        let id=local(g,s,"Item",item);
        write(g,s["wCurItem"].addr,id);
        write(g,s["wItemQuantityChange"].addr,2);
        [g.cpu.h,g.cpu.l]=s["wNumItems"].addr.to_be_bytes();
        call(g,s,"ReceiveItem");
        assert_eq!(quantity(g,s,item),2,"initial quantity");
        write(g,s["wBattleMode"].addr,if mode==0 {0}else{2});
        write(g,s["wCurItem"].addr,id);
        write(g,s["wCurItemQuantity"].addr,0);
        write(g,s["wPartyCount"].addr,1+target);
        write(g,s["wCurPartyMon"].addr,target);
        write(g,s["wCurPartySpecies"].addr,species);
        write(g,s["wTempBattleMonSpecies"].addr,species);
        for i in 0..=target {write(g,s["wPartySpecies"].addr+i,species);}
        write(g,s["wPartySpecies"].addr+target+1,255);
        for p in ["wPartyMon1",prefix,"wBattleMon"] {
            write(g,at(p,"Species"),species);
            write(g,at(p,"Level"),50);
            write(g,at(p,"Happiness"),100);
            big(g,at(p,"HP"),if target==0 || p==prefix {hp}else{100});
            big(g,at(p,"MaxHP"),if target==0 || p==prefix {max_hp}else{100});
            for j in 0..4 {
                write(g,at(p,"Moves")+j,moves[j as usize]);
                write(g,at(p,"PP")+j,pp[j as usize]);
            }
        }
        write(g,mon("Status"),status);
        write(g,field("RolePlayAbility"),ability);
        if target==0 {
            write(g,field("Status"),status&127);
            write(g,s["wPlayerSubStatus5"].addr,status>>7);
        }
        let stages=s["wPlayerStatLevels"].addr;
        for j in 0..7 {
            write(g,stages+j,stage);
            if j<5 {
                big(g,s["wPlayerStats"].addr+2*j,100);
                big(g,field("Stats")+2*j,100);
            }
        }
        let sub3=s["wPlayerSubStatus3"].addr;
        let sub4=s["wPlayerSubStatus4"].addr;
        let mist=s["wPlayerMistCount"].addr;
        write(g,sub3,(flags&1)<<7);
        write(g,sub4,(flags&4)|((flags&8)>>2));
        if flags&1!=0 {write(g,s["wPlayerConfuseCount"].addr,3);}
        if flags&2!=0 {write(g,s["wPlayerEmbargo"].addr,1);}
        if flags&8!=0 {write(g,mist,3);}
        if flags&16!=0 {write(g,s["wPlayerHealBlock"].addr,1);}
        dispatch(g,s,slot);
        let used=(g.mmu.read_byte(s["wItemEffectSucceeded"].addr)==1) as u32;
        let left=quantity(g,s,item);
        let mut levels=0;
        for j in 0..7 {levels=16*levels+u32::from(g.mmu.read_byte(stages+j));}
        let mut out=vec![used,left,read(g,mon("HP")) as u32,g.mmu.read_byte(mon("Status")) as u32,
                         (g.mmu.read_byte(sub3)>>7) as u32,levels,
                         ((g.mmu.read_byte(sub4)>>2)&1) as u32,g.mmu.read_byte(mist) as u32,
                         g.mmu.read_byte(mon("Happiness")) as u32];
        for j in 0..4 {out.push(g.mmu.read_byte(mon("PP")+j) as u32);}
        if mode!=0 {
            out.push(read(g,field("HP")) as u32);
            let toxic=(g.mmu.read_byte(s["wPlayerSubStatus5"].addr)&1)<<7;
            out.push((g.mmu.read_byte(field("Status"))|toxic) as u32);
            for j in 0..4 {out.push((g.mmu.read_byte(field("PP")+j)&63) as u32);}
        }
        out
    }

    // BattleRestorePP.UpdateBattleMonPP advances NUM_MOVES+2 bytes from
    // wBattleMonMoves. The live PP array is ten bytes away in this build.
    // Only isolate that exact write. Check success, quantity, all party
    // bytes under test and the remaining live fields against C as usual.
    // The C fixture asserts its live PP equals the party PP separately.
    fn misdirected_pp(g:&mut GameBoy,s:&Table,row:&[u16],gbc:&[u32],port:&[u32])->bool {
        if row[1]!=1 || gbc[0]!=1 || gbc[..15]!=port[..15] {return false;}
        let wrong=s["wBattleMonMoves"].addr+6;
        if wrong+4!=s["wBattleMonPP"].addr {return false;}
        (0..4).all(|i| {
            gbc[15+i]==u32::from(row[9+i]&63) && port[15+i]==(port[9+i]&63)
                && u32::from(g.mmu.read_byte(wrong+i as u16))==gbc[9+i]
        })
    }

    // Compare each side with a separate prediction. In the GBC field
    // dispatcher PP Max restores up to 10 PP. The port applies all
    // remaining PP Ups, preserving the number of points already spent.
    fn check_pp_max(row:&[u16],gbc:&[u32],port:&[u32]) {
        assert_eq!(row[1],0);
        let i=row[8] as usize;
        let mut pp:Vec<u32>=row[9..].iter().copied().map(u32::from).collect();
        let base=[35,5,40,1][i];
        let step=(base/5u32).min(7);
        let (ups,n)=(pp[i]>>6,pp[i]&63);
        let cap=base+ups*step;
        assert!(n<=cap && (step!=0 || ups==0));
        let restored=u32::from(n<cap);
        let boosted=u32::from(ups<3 && step!=0);
        // Unchanged HP, status, seven neutral stat stages and happiness.
        let expected=|used:u32| [used,2-used,64,0,0,0x7777777,0,0,100];
        assert_eq!(&gbc[..9],&expected(restored),"GBC PP Max: {row:?}");
        assert_eq!(&port[..9],&expected(boosted),"N64 PP Max: {row:?}");
        pp[i]=(ups<<6)|(n+10).min(cap);
        assert_eq!(&gbc[9..],&pp,"GBC PP Max: {row:?}");
        pp[i]=if boosted!=0 {(3<<6)|(n+(3-ups)*step)} else {u32::from(row[9+i])};
        assert_eq!(&port[9..],&pp,"N64 PP Max: {row:?}");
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
        let mut pp_mirror=0;
        let mut spent=0;
        let mut pp_max=std::collections::BTreeSet::new();
        let mut pp_max_diff=0;
        for line in io::stdin().lock().lines() {
            let line=line.unwrap();
            let (input,n64)=line.split_once('|').unwrap();
            let mut cols=input.split_whitespace();
            let kind=cols.next().unwrap();
            let row:Vec<u16>=cols.map(|v|v.parse().unwrap()).collect();
            let gbc=run_item(&mut gb,&s,&row);
            let expected:Vec<u32>=n64.split_whitespace().map(|v|v.parse().unwrap()).collect();
            if kind=="ppmax" {
                check_pp_max(&row,&gbc,&expected);
                assert!(pp_max.insert((row[8],row[9+row[8] as usize])),"duplicate PP Max case");
                if gbc!=expected {pp_max_diff+=1;}
                continue;
            }
            spent+=gbc[0];
            let (n,bad)=counts.entry(kind.to_owned()).or_insert((0,0));
            *n+=1;
            if gbc!=expected && kind=="pp" && misdirected_pp(&mut gb,&s,&row,&gbc,&expected) {
                pp_mirror+=1;
            } else if gbc!=expected {
                if *bad<5 {eprintln!("{input} N64 {n64}, GBC {gbc:?}");}
                *bad+=1;
                failed+=1;
            }
        }
        assert_eq!(counts.len(),5,"Missing medicine group");
        let total:u32=counts.values().map(|(n,_)|n).sum();
        assert_eq!(total,1557,"Missing medicine cases");
        for (group,(n,bad)) in counts {println!("{group}: {n} cases, {bad} unexpected differences");}
        println!("{total} item commands: {spent} consumed, {} no effect.",total-spent);
        println!("Isolated {pp_mirror} GBC live PP miswrites. Party PP compared, port live PP checked separately.");
        assert_eq!(pp_max.len(),424,"Missing PP Max cases");
        assert_eq!(pp_max_diff,420,"Only four full, unboostable moves agree");
        println!("PP Max: {} separate field checks, {pp_max_diff} intentional differences.",pp_max.len());
        if failed!=0 {std::process::exit(1);}
    }
}

fn main() {probe::compare();}
