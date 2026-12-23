// Record the supplied IslandWalker CGB sound driver via the local VibeEmu core.
// Resolve the assembled music table by label. Constants in a worktree can be
// ahead of the last compiled cartridge. No save data is loaded or modified.
// tools/ensemble_gbc.py passes a source directory and a verified track list.
use std::{collections::HashMap, env, fs, path::Path};
use vibe_emu_core::{cartridge::Cartridge, gameboy::GameBoy, hardware::Model};

fn call(gb: &mut GameBoy, pc: u16, mut drain: impl FnMut()) {
    // A two-byte JR loop in scratch WRAM serves as the return address.
    gb.cpu.sp = 0xcff0;
    gb.mmu.write_byte(0xcff0, 0x00);
    gb.mmu.write_byte(0xcff1, 0xc8);
    gb.cpu.pc = pc;
    // Bound a failed call without cutting off legitimate pitch-slide math.
    let end = gb.cpu.cycles + 2_800_000;
    let mut next = gb.cpu.cycles + 70224;
    while gb.cpu.pc != 0xc800 && gb.cpu.cycles < end {
        gb.cpu.step(&mut gb.mmu);
        if gb.cpu.cycles >= next {
            drain();
            next += 70224;
        }
    }
    assert_eq!(gb.cpu.pc, 0xc800, "routine at {pc:04x}");
}

fn main() {
    let args: Vec<String> = env::args().collect();
    assert_eq!(args.len(), 4);
    let root = Path::new(&args[1]);
    let output = Path::new(&args[2]);
    fs::create_dir_all(output).unwrap();
    let rom = fs::read(root.join("pokeiw.gbc")).unwrap();
    let sym = fs::read_to_string(root.join("pokeiw.sym")).unwrap();
    let symbols: HashMap<_, _> = sym
        .lines()
        .filter_map(|line| {
            let mut words = line.split_whitespace();
            let value = u16::from_str_radix(words.next()?.split(':').nth(1)?, 16).ok()?;
            Some((words.next()?, value))
        })
        .collect();
    let jobs = fs::read_to_string(&args[3]).unwrap();
    let fields = [
        "MusicAddress",
        "Frequency",
        "Pitch",
        "NoteDuration",
        "Flags1",
    ];
    let keys: Vec<_> = (1..5)
        .flat_map(|n| fields.iter().map(move |f| format!("wChannel{n}{f}")))
        .map(|k| symbols[k.as_str()])
        .collect();
    // Keep the first 22 columns stable for comparing earlier captures.
    let extra = [
        "DutyCycle",
        "VolumeEnvelope",
        "VibratoExtent",
        "VibratoDelay",
        "Flags2",
        "PitchSlideAmount",
    ];
    let detail: Vec<_> = (1..5)
        .flat_map(|n| extra.iter().map(move |f| format!("wChannel{n}{f}")))
        .map(|k| symbols[k.as_str()])
        .collect();
    for row in jobs.lines() {
        let args: Vec<_> = row.split_whitespace().collect();
        assert_eq!(args.len(), 3);
        let name = args[0];
        let title = args[1];
        let seconds = args[2].parse::<u64>().unwrap();
        assert!(title.chars().all(|c| c.is_ascii_alphanumeric() || c == '-'));
        assert!(seconds > 0 && seconds < 300);
        let resolved = |label: &str| {
            let value = sym
                .lines()
                .find(|s| s.split_whitespace().nth(1) == Some(label))
                .unwrap()
                .split_whitespace()
                .next()
                .unwrap();
            let (a, b) = value.split_once(':').unwrap();
            (
                u8::from_str_radix(a, 16).unwrap(),
                u16::from_str_radix(b, 16).unwrap(),
            )
        };
        // Target Practice uses PlaySFX and the second set of four channels.
        let sfx = name.starts_with("Sfx_");
        let channel_offset = if sfx {
            symbols["wChannel5MusicAddress"] - symbols["wChannel1MusicAddress"]
        } else { 0 };
        let (bank, addr) = resolved(if sfx { "SFX" } else { "Music" });
        let table = (bank as usize) * 16384 + ((addr as usize) % 16384);
        let (b, a) = resolved(name);
        let k = (0..256)
            .find(|i| rom[table + 3 * i..table + 3 * i + 3] == [b, a as u8, (a >> 8) as u8])
            .expect(name) as u16;
        let mut gb = GameBoy::new(Model::Cgb(Default::default()));
        gb.load_cart(Cartridge::from_bytes(rom.clone()));
        let out = gb.mmu.apu.enable_output(44100);
        gb.cpu.ime = false;
        gb.mmu.write_byte(0xffff, 0);
        gb.mmu.write_byte(symbols["hROMBank"], 1);
        gb.mmu.write_byte(0xc800, 0x18);
        gb.mmu.write_byte(0xc801, 0xfe);
        // home/init.asm enters CGB double speed. VibeEmu tracks PPU
        // dots in cpu.cycles in both modes. A frame stays 70224 dots.
        gb.mmu.write_byte(symbols["hCGB"], 1);
        call(&mut gb, symbols["DoubleSpeed"], || {});
        assert!(gb.cpu.double_speed);
        call(&mut gb, symbols["InitSound"], || {});
        while out.pop_stereo().is_some() {}
        let start = gb.cpu.cycles;
        let mut pcm = Vec::new();
        let mut log = String::new();
        gb.cpu.d = (k >> 8) as u8;
        gb.cpu.e = k as u8;
        let drain = |pcm: &mut Vec<u8>| {
            while let Some((l, r)) = out.pop_stereo() {
                pcm.extend_from_slice(&l.to_le_bytes());
                pcm.extend_from_slice(&r.to_le_bytes());
            }
        };
        call(&mut gb, symbols[if sfx { "PlaySFX" } else { "PlayMusic" }], || drain(&mut pcm));
        assert_eq!(gb.mmu.read_byte(symbols[if sfx { "wCurSFX" } else { "wMusicID" }]), k as u8);
        for i in 0..seconds * 60 {
            let offset = pcm.len() / 4;
            call(&mut gb, symbols["UpdateSound"], || drain(&mut pcm));
            log.push_str(&format!("{} {}", i, offset));
            for (j, key) in keys.iter().enumerate() {
                let a = *key + channel_offset;
                let v = gb.mmu.read_byte(a) as u16;
                let w = if j % 5 < 2 {
                    (gb.mmu.read_byte(a + 1) as u16) * 256
                } else {
                    0
                };
                log.push_str(&format!(" {}", v + w));
            }
            for a in &detail {
                log.push_str(&format!(" {}", gb.mmu.read_byte(*a + channel_offset)));
            }
            log.push_str(&format!(" {}", gb.mmu.read_byte(0xff10)));
            log.push('\n');
            while gb.cpu.cycles < start + (i + 1) * 70224 {
                gb.cpu.step(&mut gb.mmu);
            }
            drain(&mut pcm);
            let expected = ((gb.cpu.cycles - start) as f64 * 44100. / 4194304.).round() as i64;
            assert!(
                (expected - (pcm.len() / 4) as i64).abs() <= 1,
                "{title} dropped samples"
            );
        }
        println!(
            "{title} {k} {name} {b:x}:{a:x} {} stereo frames",
            pcm.len() / 4
        );
        fs::write(output.join(format!("{title}.raw")), pcm).unwrap();
        fs::write(output.join(format!("{title}.log")), log).unwrap();
    }
}
