"""Find ARM instructions whose operand text contains a given immediate (movw/add/cmp...), word by word (read-only).
usage: scan_imm.py "#0x2550" LO HI [mnemonic-prefix]"""
import sys
from pathlib import Path
import capstone
sys.dont_write_bytecode = True
IMG = Path(__file__).resolve().parents[3] / 'porting/work/gu_main/mem.bin'
needle = sys.argv[1]; lo = int(sys.argv[2], 16); hi = int(sys.argv[3], 16); pre = sys.argv[4] if len(sys.argv) > 4 else ''
data = IMG.read_bytes()
md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM)
n = 0
for a in range(lo, hi, 4):
    for i in md.disasm(data[a:a + 4], a):
        if i.mnemonic.startswith(pre) and (i.op_str.endswith(needle) or (needle + ']') in i.op_str or (needle + ',') in i.op_str):
            print(f'{i.address:x}  {i.mnemonic} {i.op_str}'); n += 1
print('matches', n)
