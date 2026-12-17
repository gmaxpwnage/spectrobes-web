"""List ASUE overlay labels and their literal references without extracting assets."""
import argparse
from hashlib import sha1
from pathlib import Path
import re
from struct import iter_unpack, pack

from ndspy.rom import NintendoDSRom


def pointers(image, base, address):
    word = re.escape(pack("<I", address))
    return [base + m.start() for m in re.finditer(word, image) if m.start() % 4 == 0]


def literal_loads(image, base, targets):
    # ARM LDR Rd, [pc, +/-imm12]. These are candidates until the surrounding
    # control flow is checked. Data and instructions occupy the same image.
    for index, (word,) in enumerate(iter_unpack("<I", image)):
        if word & 0x0F7F0000 != 0x051F0000:
            continue
        pc = base + 4 * index
        delta = word & 0xfff
        literal = pc + 8 + (delta if word & 0x00800000 else -delta)
        if literal in targets:
            yield pc, literal


def inspect(overlay):
    image = bytes(overlay.data)
    base = overlay.ramAddress
    for label in re.finditer(rb"Seq_\w+(?=\()", image):
        address = base + label.start()
        refs = pointers(image, base, address)
        yield label.group().decode("ascii"), address, refs


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path)
    parser.add_argument("--overlay", type=int, help="show label and pointer addresses for one overlay")
    args = parser.parse_args()
    data = args.rom.read_bytes()
    if sha1(data).hexdigest() != "114121829efdb64d4cc8cb178f0af1a32cdfe30a":
        parser.error("expected Spectrobes USA (ASUE)")
    overlays = NintendoDSRom(data).loadArm9Overlays()
    if args.overlay is not None and args.overlay not in overlays:
        parser.error("unknown overlay")
    for number, overlay in sorted(overlays.items()):
        if args.overlay is None:
            labels = dict.fromkeys(name for name, _, _ in inspect(overlay))
            print(f"{number:2}  {len(overlay.data):6} bytes  {', '.join(labels)}")
        elif number == args.overlay:
            image = bytes(overlay.data)
            for name, address, refs in inspect(overlay):
                print(f"{name} at {address:08X}")
                targets = {ref: address for ref in refs}
                for ref in refs:
                    for indirect in pointers(image, overlay.ramAddress, ref):
                        targets[indirect] = ref
                for pc, literal in literal_loads(image, overlay.ramAddress, targets):
                    print(f"  candidate LDR {pc:08X} via {literal:08X} -> {targets[literal]:08X}")


if __name__ == "__main__":
    main()
