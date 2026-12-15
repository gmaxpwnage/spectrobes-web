"""Compile the debris routines without adding bank tables to savestate memory."""
import re
import struct
import subprocess

# All ends are exclusive. Leave the final returns to the normal dispatcher.
REGIONS = [(0x0209BE00, 0x0209BFE0), (0x0209CD24, 0x0209CF14)]


def compile_particles(rc, image, destination):
    temp = image.parent / "particles"
    temp.mkdir(exist_ok=True)
    config = image.with_suffix(".toml").read_text()
    for start, _ in REGIONS:
        config += f'\n[[entry_point]]\naddr = {start}\nmode = "arm"\nname = "fn_{start}"\n'
    conf = temp / "particles.toml"
    conf.write_text(config)
    binary = image.with_suffix(".bin")
    subprocess.run([rc, "--config", conf, "--bin", binary, "--out", temp,
                    "--bank", "particle", "--shards", "2", "--validate-live-bytes"],
                   check=True, stdout=subprocess.DEVNULL)
    source = "\n".join((temp / f"particle_{i:02}.c").read_text() for i in range(2))
    # Reuse the pinned recompiler's instruction bodies, including runtime_tick,
    # IRQ, yield and call-stack handling. Fuse internal edges into local jumps.
    labels = list(re.finditer(r"^L_([0-9A-F]{8}):", source, re.M))
    blocks = {}
    rom = binary.read_bytes()
    base = int(re.search(r"load_address = (\d+)", config)[1])
    for i, label in enumerate(labels):
        pc = int(label[1], 16)
        if not any(lo <= pc < hi for lo, hi in REGIONS):
            continue
        end = labels[i+1].start()
        body = source[label.start():end].split("\n}")[0]
        blocks[pc] = (body, struct.unpack_from("<I", rom, pc-base)[0])
    expected = {pc for lo, hi in REGIONS for pc in range(lo, hi, 4)}
    if blocks.keys() != expected:
        raise ValueError("Incomplete excavation particle code")

    def edge(match):
        target = int(match[1], 16)
        if target in expected and match[2] != "call":
            return f"goto L_{target:08X};"
        return f"runtime_dispatch(0x{target:08X}u);"

    # Guard each live instruction, since overlays share the same executable
    # addresses. A mismatch resumes at the first unexecuted instruction.
    with destination.open("w") as out:
        print("""
#define NDS_STATIC_CPU 0
#include "runtime_arm.h"
extern void web_particle_fallback(uint32_t pc);
static inline int web_matches(uint32_t pc, uint32_t opcode) {
    uint32_t off, word;
    if (nds_busf_classify(pc, &off) != &g_busf_main || !g_busf_main.data) return 0;
    __builtin_memcpy(&word, g_busf_main.data + off, 4);
    return word == opcode;
}
void web_particles(uint32_t pc) {
    switch (pc) {""", file=out)
        for pc in sorted(blocks):
            print(f"case 0x{pc:08X}u: goto L_{pc:08X};", file=out)
        print("default: web_particle_fallback(pc); return; }", file=out)
        for pc in sorted(blocks):
            body, word = blocks[pc]
            body = re.sub(r"\{ static NdsLinkSlot \w+ = \{0, 0u, 0x(\w+)u, 0\};\s+"
                          r"runtime_link_(\w+)\(&\w+\); \}", edge, body)
            if "static " in body or "runtime_link_" in body or "particle_" in body:
                raise ValueError(f"Unexpected generated link at {pc:x}")
            print(f"L_{pc:08X}: if (!web_matches(0x{pc:X}u, 0x{word:X}u)) "
                  f"{{ web_particle_fallback(0x{pc:X}u); return; }}", file=out)
            print(body.split("\n", 1)[1], file=out)
            if pc + 4 not in expected:
                print(f"runtime_dispatch(0x{pc+4:X}u); return;", file=out)
        print("}", file=out)

def brush_guards(image, destination):
    """Verify skipped ARM words directly, without a table in snapshot memory."""
    rom = image.with_suffix(".bin").read_bytes()
    base = int(re.search(r"load_address = (\d+)", image.with_suffix(".toml").read_text())[1])
    regions = {
        "slots": [(0xCF48, 0xCF58), (0xCFA4, 0xCFB4)],
        "upload": [(0x6AB0, 0x6AE0)],
        "depth": [(0x9D28, 0x9E84)],
        "stamp": [(0x9A78, 0x9BB0), (0x9C60, 0x9CA0), (0x9CD0, 0x9CDC),
                  (0xD178, 0xD34C)],
    }
    with destination.open("w") as out:
        for name, spans in regions.items():
            print(f"static bool web_{name}_matches(const uint8_t* code) {{", file=out)
            for lo, hi in spans:
                for offset in range(lo, hi, 8):
                    size = min(8, hi-offset)
                    pos = 0x02090000 + offset - base
                    value = int.from_bytes(rom[pos:pos+size], "little")
                    print(f"    {{ uint{size*8}_t v; memcpy(&v, code + {offset}, {size}); "
                          f"if (v != 0x{value:X}ull) return false; }}", file=out)
            print("    return true;\n}", file=out)

