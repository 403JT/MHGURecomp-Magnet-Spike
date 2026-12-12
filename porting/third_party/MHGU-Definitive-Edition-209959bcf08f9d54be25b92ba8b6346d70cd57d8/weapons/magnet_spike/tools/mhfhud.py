"""mhfhud.py: MHF-Z's HUD sprite bank (dat/mhf_90c.bin.xbox entry 20) read and drawn as MHF draws it.

Used by mshud.py to render the Magnet Spike's HUD animations into texture frames at build time. Code addresses are
mhfo-hd.dll (ZZ), confirmed there:
  bank header relocation 0x113f12f0: u16 chunk count at +0xc, chunk offsets (from the bank's start) at +0x10;
  chunk 0 sprites (0x113ed9c0 / 0x113ed380 / 0x113ecc60): at +8 u32 offset of a u16 offset table, +0xc u32 count;
    a sprite = u16 frame count, u16, then 28-byte cells: u16 flags, u16 texture index, u32 ARGB, u16 u v w h,
    s16 origin x y, s16 drawn w h, u16 rotation (65536 = a turn), u8 blend, u8;
  chunk 2 animations (0x113f0650 / 0x113f0c10 / 0x113f0fa0 / 0x113f0d40): at +8 / +0xc / +0x10 u32 offsets of the
    animation -> root node table, the 36-byte keyframes and the 20-byte nodes, then u16 counts. Nodes are stored
    depth first (s16 subtree size, s16 child count, s16 sprite (-1 = a group), s16 frame (-1 = all), u16 first key,
    u16 key count, u32 duration, u16, u16); keyframes: u32 time, u32 ARGB, f32 x y sx sy ex ey, u16 rotation,
    u8 interpolate, u8.
Texture index 0 = mhf_90c entry 4 (dump/mhf/ui/mhf_90c_04.png).
"""
import math
import struct

import numpy as np

TURN = 65536.0
FLIP_U, FLIP_V = 0x0100, 0x0200


class Bank:
    def __init__(self, data):
        if len(data) < 0x20: raise ValueError('MHF HUD bank: truncated')
        n = struct.unpack_from('<H', data, 0xc)[0]
        chunks = struct.unpack_from('<%dI' % n, data, 0x10)
        if n < 3 or any(c >= len(data) for c in chunks[:3]): raise ValueError('MHF HUD bank: bad chunk table')
        self.sprites = self._sprites(data, chunks[0])
        self.roots, self.keys, self.nodes = self._anims(data, chunks[2])

    @staticmethod
    def _sprites(data, base):
        table, count = struct.unpack_from('<II', data, base + 8)
        out = []
        for i in range(count):
            off = struct.unpack_from('<H', data, base + table + 2 * i)[0]
            cells = []
            if off:
                at = base + off
                for k in range(struct.unpack_from('<H', data, at)[0]):
                    f = struct.unpack_from('<HHIHHHHhhhhHBB', data, at + 4 + 28 * k)
                    cells.append(dict(zip(('flags', 'tex', 'argb', 'u', 'v', 'uw', 'uh', 'ox', 'oy', 'dw', 'dh', 'rot',
                                           'blend', 'pad'), f)))
            out.append(cells)
        return out

    @staticmethod
    def _anims(data, base):
        h = struct.unpack_from('<IIIIIHHH', data, base)
        rmap, kfs, nds, na, nk, nn = base + h[2], base + h[3], base + h[4], h[5], h[6], h[7]
        roots = list(struct.unpack_from('<%dH' % na, data, rmap))
        keys = []
        for i in range(nk):
            t, argb, x, y, sx, sy, ex, ey, rot, interp, _ = struct.unpack_from('<IIffffffHBB', data, kfs + 36 * i)
            keys.append({'time': t, 'argb': argb, 'x': x, 'y': y, 'sx': sx, 'sy': sy, 'ex': ex, 'ey': ey, 'rot': rot,
                         'interp': interp})
        nodes = []
        for i in range(nn):
            sub, kids, spr, frame, first, count, dur, cb, _ = struct.unpack_from('<hhhhHhIHH', data, nds + 20 * i)
            nodes.append({'sub': sub, 'kids': kids, 'sprite': spr, 'frame': frame, 'first': first, 'count': count,
                          'dur': dur, 'callback': cb})
        return roots, keys, nodes

    def children(self, index):
        at = index + 1
        for _ in range(self.nodes[index]['kids']):
            yield at
            at += self.nodes[at]['sub']

    def duration(self, anim):
        return self.nodes[self.roots[anim]]['dur']

    def key_at(self, node, frame):
        """the node's pose at frame (0x113f0fa0): None = not drawn"""
        n = self.nodes[node]
        if n['count'] <= 0: return None
        k = self.keys[n['first']:n['first'] + n['count']]
        if frame < k[0]['time']: return None
        if len(k) == 1:
            return dict(k[0]) if int(frame) == k[0]['time'] else None
        for a, b in zip(k, k[1:]):
            if b['time'] >= frame and a['interp']:
                f = 0.0 if b['time'] == a['time'] else (frame - a['time']) / float(b['time'] - a['time'])
                return _mix(a, b, f)
        return None


def _mix(a, b, f):
    """0x113f0d40: eased position (every Magnet Spike key eases 0.5 = linear), linear scale / colour, short-arc turn"""
    if f <= 0: return dict(a)
    if f >= 1: return dict(b)
    ux = 2 * f * (1 - f) * a['ex'] + f * f
    uy = 2 * f * (1 - f) * a['ey'] + f * f
    turn = (b['rot'] - a['rot']) & 0xffff
    rot = a['rot'] + int(turn * f) if turn < 0x8000 else a['rot'] - int((0x10000 - turn) * f)
    argb = 0
    for s in (0, 8, 16, 24):
        c0, c1 = a['argb'] >> s & 255, b['argb'] >> s & 255
        argb |= max(0, min(255, int(c0 + (c1 - c0) * f))) << s
    return {'x': a['x'] + (b['x'] - a['x']) * ux, 'y': a['y'] + (b['y'] - a['y']) * uy,
            'sx': a['sx'] + (b['sx'] - a['sx']) * f, 'sy': a['sy'] + (b['sy'] - a['sy']) * f,
            'rot': rot & 0xffff, 'argb': argb}


def mul_argb(a, b):
    return sum((((a >> s & 255) * (b >> s & 255)) // 255) << s for s in (0, 8, 16, 24))


def _round(v):
    """MHF rounds each corner half away from zero in screen space (0x113ecf38); every HUD corner is on screen
    (positive), so this is floor(v + 0.5), which stays right when drawn at an anchor (0, 0) and moved there later"""
    return float(math.floor(v + 0.5))


class Canvas:
    """premultiplied RGBA over a screen rectangle [x0, x0 + w) x [y0, y0 + h), `scale` texels per screen pixel; drawing
    with MHF's normal blend composites exactly as drawing the same cells onto the screen one after another"""

    def __init__(self, atlas, x0, y0, w, h, scale):
        self.atlas = atlas.astype(np.float32) / 255.0          # MHF's texture, h x w x RGBA
        self.x0, self.y0, self.scale = x0, y0, scale
        self.rgba = np.zeros((h * scale, w * scale, 4), np.float32)

    def cell(self, c, x, y, sx=1.0, sy=1.0, rot=0, argb=0xffffffff):
        if c['tex'] != 0: raise ValueError('MHF HUD cell uses another texture (%d)' % c['tex'])
        if c['blend'] != 0: raise ValueError('MHF HUD cell with blend %d' % c['blend'])
        colour = mul_argb(c['argb'], argb)
        if not colour >> 24: return
        pts = [(0.0, 0.0), (float(c['dw']), 0.0), (0.0, float(c['dh']))]
        if c['rot']:
            a = c['rot'] * 2 * math.pi / TURN
            pts = [(px * math.cos(a) - py * math.sin(a), px * math.sin(a) + py * math.cos(a)) for px, py in pts]
        a = (rot & 0xffff) * 2 * math.pi / TURN
        quad = []
        for px, py in pts:                                      # origin, scale, turn, place, round (0x113ecc60)
            px, py = (px + c['ox']) * sx, (py + c['oy']) * sy
            quad.append((_round(px * math.cos(a) - py * math.sin(a) + x),
                         _round(px * math.sin(a) + py * math.cos(a) + y)))
        (ax, ay), (bx, by), (cx, cy) = quad
        e1, e2 = (bx - ax, by - ay), (cx - ax, cy - ay)
        det = e1[0] * e2[1] - e2[0] * e1[1]
        if abs(det) < 1e-6: return
        H, W = self.rgba.shape[:2]
        corners = quad + [(bx + cx - ax, by + cy - ay)]
        xs, ys = [p[0] for p in corners], [p[1] for p in corners]
        if (min(xs) < self.x0 or min(ys) < self.y0 or max(xs) > self.x0 + W / self.scale or
                max(ys) > self.y0 + H / self.scale):
            raise ValueError('MHF HUD cell outside the canvas: %r' % corners)
        left, top = int((min(xs) - self.x0) * self.scale), int((min(ys) - self.y0) * self.scale)
        right = int(math.ceil((max(xs) - self.x0) * self.scale))
        bottom = int(math.ceil((max(ys) - self.y0) * self.scale))
        X = (np.arange(left, right) + 0.5) / self.scale + self.x0 - ax
        Y = (np.arange(top, bottom) + 0.5) / self.scale + self.y0 - ay
        X, Y = np.meshgrid(X, Y)
        s = (X * e2[1] - Y * e2[0]) / det
        t = (Y * e1[0] - X * e1[1]) / det
        inside = (s >= 0) & (s < 1) & (t >= 0) & (t < 1)
        if not inside.any(): return
        s, t = s[inside], t[inside]
        if c['flags'] & FLIP_U: s = 1 - s
        if c['flags'] & FLIP_V: t = 1 - t
        u = c['u'] + s * c['uw']
        v = c['v'] + t * c['uh']
        crisp = (abs(sx - 1) < 1e-3 and abs(sy - 1) < 1e-3 and not c['rot'] and not rot & 0xffff and
                 c['dw'] == c['uw'] and c['dh'] == c['uh'])
        lo_u, hi_u, lo_v, hi_v = c['u'], c['u'] + c['uw'] - 1, c['v'], c['v'] + c['uh'] - 1
        if crisp:
            src = self.atlas[np.clip(np.floor(v).astype(int), lo_v, hi_v),
                             np.clip(np.floor(u).astype(int), lo_u, hi_u)]
        else:                                                   # bilinear inside the cell, premultiplied
            fu, fv = u - 0.5, v - 0.5
            iu, iv = np.floor(fu).astype(int), np.floor(fv).astype(int)
            wu, wv = (fu - iu)[:, None], (fv - iv)[:, None]
            pm = self.atlas.copy()
            pm[..., :3] *= pm[..., 3:4]
            def at(i, j): return pm[np.clip(j, lo_v, hi_v), np.clip(i, lo_u, hi_u)]
            mix = (at(iu, iv) * (1 - wu) * (1 - wv) + at(iu + 1, iv) * wu * (1 - wv) +
                   at(iu, iv + 1) * (1 - wu) * wv + at(iu + 1, iv + 1) * wu * wv)
            alpha = mix[:, 3:4]
            src = np.concatenate([np.divide(mix[:, :3], alpha, out=np.zeros_like(mix[:, :3]), where=alpha > 0), alpha],
                                 1)
        mod = np.array([colour >> 16 & 255, colour >> 8 & 255, colour & 255, colour >> 24], np.float32) / 255.0
        src = src * mod
        sa = src[:, 3:4]
        view = self.rgba[top:bottom, left:right]
        dst = view[inside]
        view[inside] = np.concatenate([src[:, :3] * sa, sa], 1) + dst * (1 - sa)

    def sprite(self, bank, sprite, frame, x, y, sx=1.0, sy=1.0, rot=0, argb=0xffffffff):
        cells = bank.sprites[sprite]
        for c in (cells if frame < 0 else cells[frame:frame + 1]):
            self.cell(c, x, y, sx, sy, rot, argb)

    def anim(self, bank, anim, frame, x, y, only=None):
        """MHF's animation draw at screen (x, y): the root group's one key places its children (0x113f09af), which
        draw in order; nested groups compose the same way. `only` = just that child of the root"""
        root = bank.roots[anim]
        n = bank.nodes[root]
        if n['sprite'] >= 0 or n['count'] < 1: raise ValueError('animation %#x: root is no group' % anim)
        self._node(bank, root, bank.keys[n['first']], frame, x, y, 1.0, 1.0, 0, 0xffffffff, only)

    def _node(self, bank, index, key, frame, x, y, sx, sy, rot, argb, only=None):
        if rot & 0xffff and (key['x'] or key['y']): raise ValueError('turned parent with an offset child: not handled')
        x, y = x + key['x'] * sx, y + key['y'] * sy
        sx, sy = sx * key['sx'], sy * key['sy']
        rot, argb = (rot + key['rot']) & 0xffff, mul_argb(argb, key['argb'])
        node = bank.nodes[index]
        if node['sprite'] >= 0:
            self.sprite(bank, node['sprite'], node['frame'], x, y, sx, sy, rot, argb)
        for k, child in enumerate(bank.children(index)):
            if only is not None and k != only: continue
            pose = bank.key_at(child, frame)
            if pose is not None: self._node(bank, child, pose, frame, x, y, sx, sy, rot, argb)

    def straight(self):
        """straight-alpha RGBA8"""
        a = self.rgba[..., 3:4]
        rgb = np.divide(self.rgba[..., :3], a, out=np.zeros_like(self.rgba[..., :3]), where=a > 1e-6)
        return np.round(np.clip(np.concatenate([rgb, a], 2), 0, 1) * 255).astype(np.uint8)
