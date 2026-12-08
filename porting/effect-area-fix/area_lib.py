"""Helpers for the beta.1 effect-area investigation (claude-stall-fix/beta1-fix).

Runs the official 0.18.0 runtime (muted, disposable save) through claude-stall-fix/feedback_session_mine.Session and reads
the bytes that decide whether a hunter-posted effect is drawn:

  G        = u32 at 0x188ca48                       (GU's game-state object; the module already reads it for the aim option)
  G + 0x49 = the local player's current area        (0x4971c playerArea; the effect proxy's draw test compares with it)
  G + 0x4d = the second local player's area         (used when 0x3f8634(G) says so; split screen)
  p + 0x1054 = the hunter's own area byte
  p + 0x2550 + 0xc = p + 0x255c = the area byte of the hunter's reusable effect request (stamped in place by 0x53b500
                     when it still holds 0xfe, refreshed by SOME GU native posts only)
  proxy + 0x1a4 = the area a posted effect carries, + 0x1a0 flags (bit 0: area gated), + 0x18c = "visible" (0x43398)

Nothing here writes to the game except the optional poke helpers, which only touch a disposable session's memory.
"""
import re
import struct
import sys
import time
from pathlib import Path

sys.dont_write_bytecode = True
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from feedback_session_mine import Session            # noqa: E402

MAIN_BASE = 0x200000                   # "loaded main at 00200000" (log.txt); mem.bin offsets + this = guest addresses
GSLOT = MAIN_BASE + 0x188ca48
PROXY_VT = MAIN_BASE + 0x1731578


class Probe(Session):
    def absmem(self, addr, size):
        self.samples += 1
        path = self.folder / f'abs-{self.samples}.bin'
        self.send(f'memsave {addr:x} {size:x} {path.name}')
        self.wait(lambda: path.exists() and path.stat().st_size == size, 10)
        return path.read_bytes()

    def u32(self, addr):
        return struct.unpack('<I', self.absmem(addr, 4))[0]

    def g(self):
        return self.u32(GSLOT)

    def areas(self):
        g = self.g()
        glob = self.absmem(g + 0x48, 8)           # +0x48..+0x4f
        return {'G': g, 'global_area_0x49': glob[1], 'global_area_0x4d': glob[5],
                'hunter_0x1054': self.memory(0x1054, 1)[0], 'request_0x255c': self.memory(0x255c, 1)[0]}

    def poke_byte(self, addr, value):
        """poke writes a whole aligned word: read it, change one byte, write it back"""
        base = addr & ~3
        word = bytearray(self.absmem(base, 4))
        word[addr - base] = value
        self.send(f'poke {base:x} {struct.unpack("<I", bytes(word))[0]:x}')
        time.sleep(.3)

    def proxy(self, h):
        """the fields of an effect proxy that decide drawing (None when h is not a live proxy)"""
        raw = self.absmem(h, 0x1c8)
        if struct.unpack_from('<I', raw, 0)[0] != PROXY_VT:
            return None
        return {'unit_state': struct.unpack_from('<I', raw, 0xc)[0] & 7, 'step': raw[0x30],
                'flags_0x1a0': struct.unpack_from('<I', raw, 0x1a0)[0], 'area_0x1a4': struct.unpack_from('<I', raw, 0x1a4)[0],
                'visible_0x18c': raw[0x18c]}

    def handles(self, text, ids=None):
        """handles the module logged: 'fxwatch ID tN proxy HANDLE' lines (first post of each PEL id)"""
        out = {}
        for m in re.finditer(r'msport: fxwatch (\d+) t(\d+) proxy ([0-9a-f]+) unit', text):
            pid = int(m.group(1))
            if ids is None or pid in ids:
                out.setdefault(pid, int(m.group(3), 16))
        return out
