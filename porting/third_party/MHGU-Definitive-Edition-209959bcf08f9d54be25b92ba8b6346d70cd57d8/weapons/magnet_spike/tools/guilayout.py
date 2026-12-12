"""guilayout.py: append sprites to a MHGU GUI layout file (version 0x22715), for the Magnet Spike's HUD (mshud.py).

Layout, from the files and the loader / cGUI code (notes/mechanics.md "The HUD"):
  72 x u32 header H: H[2] file size, H[12] instances, H[13] track sets, H[14] params, H[17] objects, H[28] textures;
  H[41..70] section offsets (0 = absent): H[41] animations 24 B (id, u16 instances, u16 sequences, .., first instance,
  .., first sequence), H[43] instances 36 B (+0 id, +4 u8 param count / u8 animated, +8 next, +0xc child, +0x10 name,
  +0x14 class, +0x18 first param, +0x1c first track set), H[44] track sets 16 B (one per instance and sequence; the
  first word 0 = nothing animated), H[45] params 20 B (+4 type, +0xc name, +0x10 value), H[47] objects 36 B (+0x1c
  first param, +0x10 param count), H[58] textures 64 B (+0 id, +0xc u16 size, +0x20 f32 1 / size, +0x2c path,
  +0x30 short name), H[65] strings, H[67] byte values, H[68] 32-bit values, H[69] 4-float values;
  the u32 at 0x120 = the vertex buffer's offset.
  Param types: 1 int / 2 float / 7 texture id (value = offset into H[68]), 3 bool (H[67]), 4 vec4 (H[69]),
  0x11 / 0x12 enum (the value itself).
Sprites are appended to the last animation's instance tree (its instances and track sets end the tables), copying a
static texture instance of that tree, so nothing existing moves or changes meaning.
"""
import struct

NONE = 0xffffffff
CLASS_TEXTURE = 0x1b6313a3                       # cGUIObjTexture
CLASSES_NOT_DRAWN = (0x1c403258, 0x2f7f374c)     # cGUIObjRoot, cGUIObjNull: the two never counted as drawable
                                                 # (all 343 animations of GU's quest / resident layouts)


class Layout:
    def __init__(self, data):
        if data[:4] != b'GUI\0' or struct.unpack_from('<I', data, 4)[0] != 0x22715:
            raise ValueError('not a GUI 0x22715 file')
        self.H = list(struct.unpack_from('<72I', data, 0))
        vertex = struct.unpack_from('<I', data, 0x120)[0]
        if self.H[2] != len(data) or vertex != len(data) or self.H[36]:
            raise ValueError('GUI file with a vertex buffer or an unexpected size')
        words = [i for i in range(41, 71) if self.H[i]]
        starts = sorted({self.H[i] for i in words})
        if starts[0] < 0x130 or starts[-1] > len(data) or any(s % 16 for s in starts):
            raise ValueError('GUI section offsets out of range')
        self.words = {i: starts.index(self.H[i]) for i in words}
        self.head = bytearray(data[:starts[0]])
        ends = starts[1:] + [len(data)]
        self.parts = [bytearray(data[a:b]) for a, b in zip(starts, ends)]

    def part(self, word):
        return self.parts[self.words[word]]

    def name(self, off):
        s = self.part(65)
        return bytes(s[off:s.index(0, off)]).decode('latin1')

    def u32(self, word, off):
        return struct.unpack_from('<I', self.part(word), off)[0]

    def put(self, word, off, value):
        struct.pack_into('<I', self.part(word), off, value)

    def add_bytes(self, word, blob):
        """append to a value pool or the strings; -> the offset from the section's start"""
        p = self.part(word)
        at = len(p)
        p += blob
        return at

    def add_record(self, word, count_index, size, blob):
        """append one record to a table whose count is H[count_index]; -> its index"""
        p, n = self.part(word), self.H[count_index]
        if len(blob) != size or len(p) < n * size: raise ValueError('GUI table %d: bad size' % word)
        del p[n * size:]
        p += blob
        self.H[count_index] = n + 1
        return n

    def string(self, text):
        return self.add_bytes(65, text.encode('latin1') + b'\0')

    def value(self, kind, v):
        if kind == 2: return self.add_bytes(68, struct.pack('<f', v))
        if kind in (1, 7): return self.add_bytes(68, struct.pack('<i', v))
        if kind == 3: return self.add_bytes(67, struct.pack('<B', v))
        if kind == 4: return self.add_bytes(69, struct.pack('<4f', *v))
        if kind in (0x11, 0x12): return v
        raise ValueError('param type %#x' % kind)

    def params(self, first, count):
        out = {}
        for k in range(first, first + count):
            w = struct.unpack_from('<5I', self.part(45), 20 * k)
            out[self.name(w[3])] = (k, w)
        return out

    def instance(self, i):
        return list(struct.unpack_from('<9I', self.part(43), 36 * i))

    def object_params(self, i):
        o = struct.unpack_from('<9I', self.part(47), 36 * i)
        return self.params(o[7], o[4])

    def set_param(self, k, kind, v):
        """give param k its own new value (pool entries may be shared)"""
        self.put(45, 20 * k + 0x10, self.value(kind, v))

    def instance_params(self, i):
        w = self.instance(i)
        return self.params(w[6], w[1] & 0xff)

    def animation(self, i):
        return list(struct.unpack_from('<6I', self.part(41), 24 * i))

    def add_sprites(self, anim, template, sprites):
        """append static texture instances to animation `anim` (the last in both tables), as later siblings of its
        instance `template`; sprites = [(name, {param: value})]. -> their instance indices"""
        a = self.animation(anim)
        count, sequences = a[1] & 0xffff, a[1] >> 16
        first = a[3]
        t = self.instance(template)
        if first + count != self.H[12] or not first <= template < first + count:
            raise ValueError('the animation does not end the instance table')
        if t[5] != CLASS_TEXTURE or t[2] != NONE or t[1] >> 8:
            raise ValueError('template: not a static last texture instance')
        if t[7] + sequences > self.H[13]: raise ValueError('template: track sets out of range')
        tracks = bytes(self.part(44)[16 * t[7]:16 * t[7] + 16])
        # a track set of this animation that animates nothing
        empty = None
        for k in range(self.instance(first)[7], self.H[13]):
            rec = bytes(self.part(44)[16 * k:16 * k + 16])
            if struct.unpack_from('<I', rec)[0] == 0:
                empty = rec
                break
        if empty is None: raise ValueError('no empty track set (template has %r)' % tracks)
        ids = {self.instance(i)[0] for i in range(first, first + count)}
        template_params = [struct.unpack_from('<5I', self.part(45), 20 * k) for k in range(t[6], t[6] + (t[1] & 0xff))]
        names = [self.name(w[3]) for w in template_params]
        made = []
        previous = template
        for n, (label, values) in enumerate(sprites):
            unknown = set(values) - set(names)
            if unknown: raise ValueError('%s: no param %r' % (label, sorted(unknown)))
            start = self.H[14]
            for w, pname in zip(template_params, names):
                rec = list(w)
                rec[1] &= 0xff                                 # no animated params: our track sets animate nothing
                if pname in values: rec[4] = self.value(w[1] & 0xff, values[pname])
                self.add_record(45, 14, 20, struct.pack('<5I', *rec))
            track = self.H[13]
            for _ in range(sequences): self.add_record(44, 13, 16, empty)
            new_id = max(ids) + 1
            ids.add(new_id)
            rec = [new_id, t[1], NONE, NONE, self.string(label), t[5], start, track, NONE]
            index = self.add_record(43, 12, 36, struct.pack('<9I', *rec))
            self.put(43, 36 * previous + 8, index)
            previous = index
            made.append(index)
        self.put(41, 24 * anim + 4, (count + len(sprites)) | sequences << 16)
        # +8: u16 drawable instances, u16 animated params. The tree's root object allocates 8 + 16 x drawables +
        # 12 x animated bytes for its draw list from these (cGUIObjRoot 0xa49b28): a count left at the original's
        # overflowed it and the game froze at quest end (first in-game test)
        drawn = self.u32(41, 24 * anim + 8)
        self.put(41, 24 * anim + 8, drawn + len(sprites))
        self.check_draw_counts()
        return made

    def check_draw_counts(self):
        """every animation's counts at +8 match its instances (drawable ones; animated params)"""
        for i in range(self.H[10]):                            # the loader's animation count (0xb800fc)
            a = self.animation(i)
            first, count = a[3], a[1] & 0xffff
            if not count or first + count > self.H[12]: continue
            instances = [self.instance(k) for k in range(first, first + count)]
            drawn = sum(w[5] not in CLASSES_NOT_DRAWN for w in instances)
            animated = sum(w[1] >> 8 & 0xff for w in instances)
            if (a[2] & 0xffff, a[2] >> 16) != (drawn, animated):
                raise ValueError('animation %d: counts %d / %d, instances have %d drawable, %d animated params' % (
                    a[0], a[2] & 0xffff, a[2] >> 16, drawn, animated))

    def retarget_texture(self, texture_id, path, short, width, height):
        """point the texture entry `texture_id` at another texture, `width` x `height` in layout units"""
        for i in range(self.H[28]):
            if self.u32(58, 64 * i) != texture_id: continue
            p = self.part(58)
            struct.pack_into('<HH', p, 64 * i + 0xc, width, height)
            struct.pack_into('<2f', p, 64 * i + 0x20, 1.0 / width, 1.0 / height)
            self.put(58, 64 * i + 0x2c, self.string(path))
            self.put(58, 64 * i + 0x30, self.string(short))
            return
        raise ValueError('no texture entry %d' % texture_id)

    def set_texture_path(self, texture_id, path):
        for i in range(self.H[28]):
            if self.u32(58, 64 * i) == texture_id:
                self.put(58, 64 * i + 0x2c, self.string(path))
                return
        raise ValueError('no texture entry %d' % texture_id)

    def texture_users(self, texture_id):
        users = []
        for i in range(self.H[12]):
            ps = self.instance_params(i)
            if 'Texture' in ps:
                w = ps['Texture'][1]
                if struct.unpack_from('<i', self.part(68), w[4])[0] == texture_id: users.append(i)
        return users

    def build(self):
        out = bytearray(self.head)
        offsets = []
        for p in self.parts:
            offsets.append(len(out))
            out += p
            out += bytes(-len(out) % 16)
        for word, k in self.words.items():
            self.H[word] = offsets[k]
        self.H[2] = len(out)
        struct.pack_into('<72I', out, 0, *self.H)
        struct.pack_into('<I', out, 0x120, len(out))
        return bytes(out)
