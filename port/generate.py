from pathlib import Path
from hashlib import sha1
import struct, subprocess
from ndspy.rom import NintendoDSRom
from particles import brush_guards, compile_particles
import argparse
from shutil import copytree

parser = argparse.ArgumentParser(description="Generate Spectrobes and FreeBIOS banks")
for arg in ("rom", "engine", "recompiler", "output"):
    parser.add_argument(arg, type=Path)
args = parser.parse_args()
rom, repo, rc, w = (p.resolve() for p in (args.rom, args.engine, args.recompiler, args.output))
if sha1(rom.read_bytes()).hexdigest() != "114121829efdb64d4cc8cb178f0af1a32cdfe30a":
    parser.error("expected the Spectrobes USA cartridge")
w.mkdir(parents=True, exist_ok=True)
if (w / "banks").exists() and any((w / "banks").iterdir()):
    parser.error("choose a fresh output directory so stale bank shards cannot be linked")

copytree(Path(__file__).resolve().parents[1] / "game", repo / "runner/src/game",
         dirs_exist_ok=True)

r=NintendoDSRom.fromFile(rom)
for d in ['banks','images','bios']:
    (w/d).mkdir(exist_ok=True)
for n in [9,7]:
    subprocess.run([rc,'--config',repo/f'bios/freebios{n}.toml','--bin',repo/f'third_party/freebios/drastic_bios_arm{n}.bin','--out',w/'bios','--bank',f'freebios_arm{n}'],check=True,stdout=subprocess.DEVNULL)
def bank(n,id,base,data,seeds):
    name=f'spectrobes_arm{n}_{id}'
    f=w/'images'/name
    if not seeds: return
    entry=seeds[0]&~1
    cfg=f'''[program]
name = "{name}"
id = "{name}"
cpu = "arm{n}"
isa = "armv{5 if n==9 else 4}{'te' if n==9 else 't'}"
load_address = {base}
size = {len(data)}
entry_pc = {entry}
[identity]
sha1 = "{sha1(data).hexdigest()}"
'''
    for addr in sorted(set(seeds)):
        cfg+=f'\n[[entry_point]]\naddr = {addr&~1}\nmode = "{ "thumb" if addr&1 else "arm" }"\nname = "fn_{addr:x}"\n'
    f.with_suffix('.toml').write_text(cfg)
    f.with_suffix('.bin').write_bytes(data)
    with f.with_suffix('.log').open('w') as log:
        subprocess.run([rc,'--config',f.with_suffix('.toml'),'--bin',f.with_suffix('.bin'),'--out',w/'banks','--bank',name,'--shards',str(min(64,max(2,len(data)//6000))),'--validate-live-bytes'],check=True,stdout=log,stderr=subprocess.STDOUT)
for n,main,entry in [(9,r.loadArm9(),r.arm9EntryAddress),(7,r.loadArm7(),r.arm7EntryAddress)]:
    for i,s in enumerate(main.sections):
        seeds=[entry] if i==0 else []
        for j in range(0,len(s.data)-3,4):
            word=struct.unpack_from('<I',s.data,j)[0]
            if word>>16==0xe92d and word&0x4000: seeds.append(s.ramAddress+j)
        # ARM software floating-point helpers used for the animated mesh.
        if n == 9 and i == 0:
            seeds.extend((0x0205E728, 0x0205E81C, 0x0205E864, 0x0205EA50, 0x0205EC48))
        bank(n,f'section{i}',s.ramAddress,s.data,seeds)
for idx,o in r.loadArm9Overlays().items():
    seeds=[struct.unpack_from('<I',o.data,p-o.ramAddress)[0] for p in range(o.staticInitStart,o.staticInitEnd,4)]
    seeds=[p for p in seeds if o.ramAddress <= p < o.ramAddress+len(o.data)]
    for j in range(0,len(o.data)-3,4):
        word=struct.unpack_from('<I',o.data,j)[0]
        if word>>16==0xe92d and word&0x4000:
            seeds.append(o.ramAddress+j)
            break
    if idx == 6:
        # Title transition mesh loop, its draw routines and three leaf
        # functions without stack prologues. The default overlay scan misses
        # these, leaving thousands of geometry submissions per frame in Tier 3.
        seeds.extend((0x02095C54, 0x02097D68, 0x02096768, 0x02096840, 0x02096A28, 0x02096CD4,
                      0x02096D80, 0x02096E5C, 0x0209718C, 0x020971AC, 0x020971C8))
    bank(9,f'ov{idx}',o.ramAddress,o.data,seeds)
    if idx == 5:
        compile_particles(rc, w/'images'/'spectrobes_arm9_ov5', repo/'runner/src/web_particles.c')
        brush_guards(w/'images'/'spectrobes_arm9_ov5', repo/'runner/src/web_brush_guards.h')
