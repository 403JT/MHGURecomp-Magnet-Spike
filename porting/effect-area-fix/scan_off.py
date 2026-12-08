"""Find ARM load/store instructions using a given immediate offset within a text range (read-only).
usage: scan_off.py OFFSET LO_HEX HI_HEX   (decodes word by word so data islands do not stop the scan)"""
import sys, re
from pathlib import Path
import capstone
sys.dont_write_bytecode = True
IMG = Path(__file__).resolve().parents[3] / 'porting/work/gu_main/mem.bin'
off = sys.argv[1]; lo = int(sys.argv[2], 16); hi = int(sys.argv[3], 16)
data = IMG.read_bytes()
md = capstone.Cs(capstone.CS_ARCH_ARM, capstone.CS_MODE_ARM)
pat = re.compile(r'\[r\w+, #' + re.escape(off) + r'\]')
n = 0
for a in range(lo, hi, 4):
    for i in md.disasm(data[a:a + 4], a):
        if i.mnemonic.startswith(('ldr', 'str')) and pat.search(i.op_str):
            print(f'{i.address:x}  {i.mnemonic} {i.op_str}'); n += 1
print('matches', n)
