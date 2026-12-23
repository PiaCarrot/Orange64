// Offline authoring tool for the user's IslandWalker checkout. Run its
// animation interpreter to the end of each logical video frame. Export
// only sprite art, positions, palette values, sound cues and BG movement.
// The cartridge running on the N64 never executes Game Boy code.
use std::{collections::HashMap, env,fs,path::Path};
use vibe_emu_core::{cartridge::Cartridge,gameboy::GameBoy,hardware::Model};

struct Symbol {bank:u16,addr:u16}
type Table<'a>=HashMap<&'a str,Symbol>;

fn ret(g:&mut GameBoy) {
    let sp=g.cpu.sp;
    let lo=g.mmu.read_byte(sp);
    let hi=g.mmu.read_byte(sp+1);
    g.cpu.sp=sp+2;
    g.cpu.pc=u16::from_le_bytes([lo,hi]);
}
fn word(g:&mut GameBoy,addr:u16,v:u16) {
    g.mmu.write_byte(addr,v as u8);
    g.mmu.write_byte(addr+1,(v>>8) as u8);
}
fn export(root:&[u8],s:&Table, output:&Path,id:u16,param:u8) {
    let mut gb=GameBoy::new(Model::Cgb(Default::default()));
    gb.load_cart(Cartridge::from_bytes(root.to_vec()));
    gb.cpu.ime=false;
    gb.mmu.write_byte(0xffff,0);
    gb.mmu.write_byte(0xff40,0); // transfer graphics outside LCD emulation
    gb.mmu.write_byte(s["hCGB"].addr,1);
    gb.mmu.write_byte(0xff70,1);
    gb.mmu.write_byte(s["wBattleMode"].addr,1);
    gb.mmu.write_byte(s["wEnemyMonSpecies"].addr,16);
    gb.mmu.write_byte(s["wEnemyMonLevel"].addr,50);
    gb.mmu.write_byte(s["wBattleMonSpecies"].addr,4);
    gb.mmu.write_byte(s["wBattleMonLevel"].addr,50);
    gb.mmu.write_byte(0xff70,5);
    let pal=&s["BattleObjectPals"];
    let off=pal.bank as usize*0x4000+(pal.addr as usize&0x3fff);
    // CopyBattleObjectPalettes reserves OB 0/1 for battler portraits.
    // BattleObjectPals starts at GRAY (2), not the start of palette RAM.
    for i in 0..48 {
        gb.mmu.write_byte(s["wOBPals1"].addr+16+i,root[off+i as usize]);
        gb.mmu.write_byte(s["wOBPals2"].addr+16+i,root[off+i as usize]);
    }
    let start=&s["RunBattleAnimScript"];
    gb.mmu.write_byte(0x2000,start.bank as u8);
    gb.mmu.write_byte(s["hROMBank"].addr,start.bank as u8);
    gb.mmu.write_byte(s["wBattleAnimParam"].addr,param);
    word(&mut gb,s["wFXAnimID"].addr,id);
    gb.cpu.sp=0xcf30;
    word(&mut gb,0xcf30,0xc800);
    gb.cpu.pc=start.addr;
    let bank=s["hROMBank"].addr;
    let sprite=s["wShadowOAM"].addr;
    // Record the object's pivot as the interpreter traverses its OAM list.
    // Each entry has a separate position for drawing, but all entries in a
    // metasprite need the same camera translation on the N64.
    let emit=&s["BattleAnimOAMUpdate.loop"];
    let xc=s["wBattleAnimTempXCoord"].addr;
    let dx=s["wBattleAnimTempXOffset"].addr;
    let mut axis=[None;40];
    let mut anchors=Vec::new();
    let mut data=Vec::new();
    let mut sounds=Vec::new();
    let mut frames=0;
    let mut objects=0;
    let mut cues=0;
    let mut last=0;
    let finish=s["RunBattleAnimScript.done"].addr;
    let delays=["DelayFrame","DelayFrames","WaitForMarkedVBlank","WaitSFX","WaitTop","PlayCry","PlayMonCry","PlayStereoCry"]
        .map(|k|s[k].addr);
    let req=s["Request2bpp"].addr;
    let stereo=&s["PlayStereoSFX"];
    let fx=s["PlaySFX"].addr;
    let cry=&s["BattleAnimCmd_Cry"];
    let mut steps=0;
    while gb.cpu.pc!=0xc800 && steps<8000000 && frames<650 && gb.cpu.cycles<last+4_000_000 {
        let pc=gb.cpu.pc;
        steps+=1;
        if pc==emit.addr && gb.mmu.read_byte(bank)==emit.bank as u8 {
            let write=u16::from_be_bytes([gb.cpu.d,gb.cpu.e]);
            let slot=(write-sprite) as usize/4;
            let x=gb.mmu.read_byte(xc).wrapping_add(gb.mmu.read_byte(dx));
            axis[slot]=Some(x);
        }
        if pc==finish && gb.mmu.read_byte(bank)==start.bank as u8 {
            last=gb.cpu.cycles;
            frames+=1;
            data.push(sounds.len() as u8);
            cues+=sounds.len();
            data.append(&mut sounds);
            for key in ["hSCX","hSCY","wBGP","wOBP0","hLCDCPointer","wBattleAnimPicRasterReg"] {
                data.push(gb.mmu.read_byte(s[key].addr));
            }
            for i in 0..20 { data.push(gb.mmu.read_byte(s["wBGEffect1Function"].addr+i)); }
            for y in (0..112).step_by(8) {data.push(gb.mmu.read_byte(s["wLYOverrides"].addr+y));}
            let at=data.len();
            data.push(0);
            for i in 0..40 {
                let ptr=sprite+4*i;
                let y=gb.mmu.read_byte(ptr);
                let x=gb.mmu.read_byte(ptr+1);
                if x==0 || x>=168 || y<9 || y>=136 {continue;}
                let tile=gb.mmu.read_byte(ptr+2) as u16;
                let flags=gb.mmu.read_byte(ptr+3);
                data[at]+=1;
                objects+=1;
                anchors.push(axis[i as usize].unwrap_or(x+4));
                data.extend([x,y,tile as u8,flags]);
                for b in 0..16 {data.push(gb.mmu.read_byte(0x8000+tile*16+b));}
                // BattleAnimRequestPals has applied DMG rotations into
                // buffer 2. VBlank would stream this buffer to CGB RAM.
                let svbk=gb.mmu.read_byte(0xff70);
                gb.mmu.write_byte(0xff70,s["wOBPals2"].bank as u8);
                for b in 0..8 {data.push(gb.mmu.read_byte(s["wOBPals2"].addr+8*(flags&7) as u16+b));}
                gb.mmu.write_byte(0xff70,svbk);
            }
        }
        if pc==req {
            // The original decompressor already filled wDecompressScratch.
            // A normal VBlank would copy c tiles from b:de to VRAM at hl.
            let src=u16::from_be_bytes([gb.cpu.d,gb.cpu.e]);
            let dst=u16::from_be_bytes([gb.cpu.h,gb.cpu.l]);
            for i in 0..16*gb.cpu.c as u16 {
                let v=if (0x4000..0x8000).contains(&src) {
                    root[(gb.cpu.b as usize)*0x4000+(src as usize&0x3fff)+i as usize]
                } else { gb.mmu.read_byte(src+i) };
                gb.mmu.write_byte(dst+i,v);
            }
            ret(&mut gb);
            continue;
        }
        if pc==fx || (pc==stereo.addr && gb.mmu.read_byte(bank)==stereo.bank as u8) {
            sounds.push(gb.cpu.e);
            ret(&mut gb);
            continue;
        }
        if pc==cry.addr && gb.mmu.read_byte(bank)==cry.bank as u8 {sounds.push(0xff);}
        if pc<0x4000 && delays.contains(&pc) {
            gb.mmu.write_byte(s["hCGBPalUpdate"].addr,0);
            ret(&mut gb);
            continue;
        }
        if gb.cpu.stopped || gb.cpu.faulted || gb.cpu.halted {break;}
        gb.cpu.step(&mut gb.mmu);
    }
    if gb.cpu.pc!=0xc800 {
        println!("FAIL {id} {param}: {:02x}:{:04x} sp {:04x} after {frames} frames, {steps} steps, {objects} tiles",gb.mmu.read_byte(bank),gb.cpu.pc,gb.cpu.sp);
    } else {
        println!("OK {id} {param}: {frames} frames, {objects} tiles, {cues} sounds");
        fs::write(output.join(format!("{id:03}-{param}.oam")),data).unwrap();
        fs::write(output.join(format!("{id:03}-{param}.axis")),anchors).unwrap();
    }
}

fn main() {
    let args:Vec<String>=env::args().collect();
    let root=Path::new(&args[1]);
    let output=Path::new(&args[2]);
    fs::create_dir_all(output).unwrap();
    let rom=fs::read(root.join("pokeiw.gbc")).unwrap();
    let symbols=fs::read_to_string(root.join("pokeiw.sym")).unwrap();
    let s:Table=symbols.lines().filter_map(|line| {
        let mut words=line.split_whitespace();
        let mut loc=words.next()?.split(':');
        let bank=u16::from_str_radix(loc.next()?,16).ok()?;
        let addr=u16::from_str_radix(loc.next()?,16).ok()?;
        Some((words.next()?,Symbol{bank,addr}))
    }).collect();
    for arg in &args[3..] {
        let (range,param)=arg.split_once(':').unwrap_or((arg,"0"));
        let (first,last)=range.split_once('-').unwrap_or((range,range));
        for id in first.parse::<u16>().unwrap()..=last.parse::<u16>().unwrap() {
            export(&rom,&s,output,id,param.parse::<u8>().unwrap());
        }
    }
}
