// Offline authoring tool. Link against the user's VibeEmu core and run
// with the local IslandWalker source directory and an output directory.
// Calls the original Game Boy sound driver in a fresh, save-free session.
use std::{collections::HashMap,env,fs,path::Path};
use vibe_emu_core::{cartridge::Cartridge,gameboy::GameBoy,hardware::Model};

fn call(gb:&mut GameBoy, pc:u16) {
    // A two-byte JR loop in scratch WRAM serves as the return address.
    gb.cpu.sp=0xcff0;
    gb.mmu.write_byte(0xcff0,0x00);
    gb.mmu.write_byte(0xcff1,0xc8);
    gb.cpu.pc=pc;
    // Long pitch slides in SFX_BERRY_FANFARE use repeated subtraction.
    // Bound failures without truncating a legitimate multi-frame update.
    let end=gb.cpu.cycles+2_800_000;
    while gb.cpu.pc!=0xc800 && gb.cpu.cycles<end { gb.cpu.step(&mut gb.mmu); }
    assert_eq!(gb.cpu.pc,0xc800,"routine at {pc:04x}");
}

fn main() {
    let args:Vec<String>=env::args().collect();
    let root=Path::new(&args[1]);
    let output=Path::new(&args[2]);
    fs::create_dir_all(output).unwrap();
    let rom=fs::read(root.join("pokeiw.gbc")).unwrap();
    let sym=fs::read_to_string(root.join("pokeiw.sym")).unwrap();
    let symbols:HashMap<_,_>=sym.lines().filter_map(|line| {
        let mut words=line.split_whitespace();
        let value=u16::from_str_radix(words.next()?.split(':').nth(1)?,16).ok()?;
        Some((words.next()?,value))
    }).collect();
    let constants=fs::read_to_string(root.join("constants/sfx_constants.asm")).unwrap();
    let names:Vec<_>=constants.lines().filter_map(|line|
        line.trim_start().strip_prefix("const SFX_")?.split_whitespace().next()
    ).collect();
    let flags=[5,6,7,8].map(|n| symbols[format!("wChannel{n}Flags1").as_str()]);
    // Additional source sound IDs used by battle animations. The move
    // tracing tool supplies a deduplicated list. The default invocation
    // remains limited to the field and battle menu effects.
    let custom=args.get(3).map(|path| fs::read_to_string(path).unwrap());
    let rows=if let Some(list)=&custom {list.as_str()} else {include_str!("../src/effects.def")};
    for row in rows.lines() {
        let Some(entry)=row.strip_prefix("EFFECT(") else { continue; };
        let mut cols=entry.split(", ");
        let name=cols.next().unwrap();
        let id=u8::from_str_radix(&cols.next().unwrap()[2..],16).unwrap();
        assert_eq!(names[id as usize],name,"SFX constants changed");
        let mut gb=GameBoy::new(Model::Cgb(Default::default()));
        gb.load_cart(Cartridge::from_bytes(rom.clone()));
        let out=gb.mmu.apu.enable_output(44100);
        gb.cpu.ime=false;
        gb.mmu.write_byte(0xffff,0);
        gb.mmu.write_byte(symbols["hROMBank"],1);
        gb.mmu.write_byte(0xc800,0x18);
        gb.mmu.write_byte(0xc801,0xfe);
        call(&mut gb,symbols["InitSound"]);
        let start=gb.cpu.cycles;
        let mut pcm=Vec::new();
        let mut active=false;
        let mut silent=0;
        // Unlike a normal one-shot the two transformation channels
        // wait for 13 explicit phase changes from SetMegaSoundPhase.
        // Match the three 64+20 ring cycles and 24/18/18/24 cracks in
        // engine/battle/mega_evolution.asm. The 3D shrink takes 30 VIs.
        let phases=[0u64,64,84,148,168,232,252,282,306,324,342,366,438];
        for i in 0..520 {
            if i==10 {
                if name=="READ_TEXT_2" {
                    call(&mut gb,symbols["PlayClickSFX"]);
                } else {
                    gb.cpu.d=0;
                    gb.cpu.e=id;
                    call(&mut gb,symbols["PlaySFX"]);
                }
                assert_eq!(gb.mmu.read_byte(symbols["wCurSFX"]),id);
            }
            if name=="MEGA_TRANSFORMATION" && i>=10 {
                if let Some(phase)=phases.iter().position(|&n|n==i-10) {
                    for key in ["wChannel5Condition","wChannel8Condition"] {
                        gb.mmu.write_byte(symbols[key],phase as u8+1);
                    }
                }
            }
            call(&mut gb,symbols["UpdateSound"]);
            // One CGB refresh is 154 lines of 456 cycles each.
            while gb.cpu.cycles<start+(i+1)*70224 {gb.cpu.step(&mut gb.mmu);}
            while let Some((left,right))=out.pop_stereo() {
                let mono=((left as i32+right as i32)/2) as i16;
                pcm.extend_from_slice(&mono.to_le_bytes());
            }
            if i>=10 && flags.iter().any(|a|gb.mmu.read_byte(*a)&1!=0) {
                active=true;
                silent=0;
            } else if active {
                silent+=1;
                if silent==5 {break;}
            }
        }
        assert!(active && silent==5,"{name} failed to finish");
        println!("{id:02x} {name} {} samples",pcm.len()/2);
        fs::write(output.join(format!("{name}.raw")),pcm).unwrap();
    }
}
