"""Read-only ARM disassembly of the decoded GU main image (porting/work/gu_main/mem.bin, address = file offset).
Prints mnemonics only. Usage: dis.py ADDR [--size HEX] [--thumb] [--xrefs]  (xrefs = BL/B call sites of ADDR)
Never writes anywhere; reads the shared image."""
import argparse
import struct
import sys
from pathlib import Path

import capstone

sys.dont_write_bytecode = True
IMG = Path(__file__).resolve().parents[3] / 'porting/work/gu_main/mem.bin'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('address', type=lambda s: int(s, 16))
    ap.add_argument('--size', type=lambda s: int(s, 16), default=0x100)
    ap.add_argument('--xrefs', action='store_true')
    ap.add_argument('--limit', type=int, default=80)
    ap.add_argument('--words', action='store_true', help='print 32-bit words (data)')
    a = ap.parse_args()
    data = IMG.read_bytes()
    if a.words:
        for off in range(a.address, a.address + a.size, 4):
            print(f'{off:x}: {struct.unpack_from("<I", data, off)[0]:08x}')
        return
    if a.xrefs:
        found = []
        for off in range(0, min(len(data), 0x1400000) - 4, 4):
            w = struct.unpack_from('<I', data, off)[0]
            if (w >> 24) & 0xe != 0xa:      # B / BL, any condition
                continue
            imm = w & 0xffffff
            if imm & (1 << 23):
                imm -= 1 << 24
            if off + 8 + imm * 4 == a.address:
                found.append(f'{off:x}')
        print('xrefs:', ' '.join(found[:a.limit]), f'({len(found)})')
        return
    md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM)
    for i in md.disasm(data[a.address:a.address + a.size], a.address):
        print(f'{i.address:x}  {i.mnemonic} {i.op_str}')


if __name__ == '__main__':
    main()
