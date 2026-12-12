"""Forge plugin output of build_module.py (--forge): the module as romfs/nativeNX/plugins/magnet_spike.nro in place
of exefs/subsdk1, so the mod can run beside another mod that ships a subsdk1 (MHGU Definitive Edition).

Forge (github.com/Fexty12573/forge, or MHGU Recomp's own) loads a plugin wherever it has room, so there is no fixed
gap to main: a main address is linked as the module's base + MAIN_MARK + offset, an R_ARM_RELATIVE word like any
other, which module/forge_plugin.c turns into main's address at start. The hooks go through forge_hook_create, where
a second hook on one function is chained. Three kinds of trampoline tail:
  original  the two words are plain: Forge's original runs them (at a function's entry it runs the function, and an
            earlier hook of another mod on it first), so the trampoline jumps to it in place of replaying them
  inline    the words read pc and the function ends a few words later: the rest of it is copied into the trampoline
  own       anything else keeps its replay and its jump back to site + 8
MHGU Recomp runs main compiled ahead of time. It interprets a function once a Forge hook sits inside it, so a jump
back into one, and a literal the plugin rewrites, each need such a hook in their function: an anchor, a hook that
only runs Forge's original.

Ported from the Forge plugin output of MHGU Definitive Edition's build.py
(github.com/cerroverb/MHGU-Definitive-Edition, commit c494ef7), which this mod's build is derived from."""
import hashlib
import re
import struct

MAIN_MARK = 0x40000000       # past any module offset, so a relocated word tells a main address from one of ours
MAIN_IMAGE_END = 0x2147000   # main's text + ro + data + bss
MAIN_TEXT_END = 0x13F1DEC
IMPORTS = {'forge_hook_create', 'forge_mem_getMainTextAddr'}
NRO_NAME = 'magnet_spike.nro'
INLINE_REACH = 4             # words after the hook's two in which an inlined function must return
REPLAY_WORD = re.compile(r'    \.word   0x[0-9a-f]{8}$')


def main_ref(off):
    return '(__module_start + 0x%x)' % (MAIN_MARK + off)


def word_at(img, a):
    return struct.unpack_from('<I', img, a)[0]


def plain(build, w):
    """a word a trampoline replays as it is (build.trampoline's .word case)"""
    return build.displaced_ok(w) and not build.is_ldr_pc_lit(w) and (w & 0xFF000000) != 0xEB000000


def is_return(w):
    """bx rN, pop {.., pc}, ldr pc, [sp], #4 (AL): where a function may end"""
    return (w & 0xFFFFFFF0) == 0xE12FFF10 or (w & 0xFFFF8000) == 0xE8BD8000 or w == 0xE49DF004


def bl_targets(img):
    """every b / bl target in main's text: function entries as far as direct calls tell"""
    out = set()
    for a in range(0, MAIN_TEXT_END, 4):
        w = word_at(img, a)
        if (w >> 24) & 0xF == 0xB and w >> 28 != 0xF:
            off = w & 0xFFFFFF
            if off & 0x800000: off -= 0x1000000
            out.add(a + 8 + 4 * off)
    return out


def pc_loaded(build, img, a):
    """a word that an ldr / vldr reads pc-relative (literal pool data, not code)"""
    for u in range(max(0, a - 0x1000), a, 4):
        w = word_at(img, u)
        if build.is_ldr_pc_lit(w):
            imm = w & 0xFFF
            if u + 8 + (imm if w & (1 << 23) else -imm) == a: return True
        elif (w & 0xFF3F0E00) == 0xED1F0A00 and u + 8 + (4 * (w & 0xFF) if w & (1 << 23) else -4 * (w & 0xFF)) in (a, a - 4):
            return True
    return False


def inline_words(build, img, site):
    """the words from site + 8 up to and with a `bx lr`, if the function ends that soon and they are plain; else None"""
    words = []
    for a in range(site + 8, site + 8 + 4 * INLINE_REACH, 4):
        w = word_at(img, a)
        words.append(w)
        if w == 0xE12FFF1E: return words
        if not plain(build, w): return None
    return None


def original_tail(build, displaced, name, site):
    """the tail of a trampoline with Forge's original in place of the replay: forge_plugin.c writes it to name_ret"""
    lines = displaced.split('\n')
    if not (REPLAY_WORD.match(lines[0]) and REPLAY_WORD.match(lines[1])):
        raise ValueError('hook %s: its two words are not replayed as plain words' % name)
    tail = '\n'.join(lines[2:])
    data = '%s_ret: .word %s' % (name, build.main_ref(site + 8))
    if tail.count(data) != 1: raise ValueError('hook %s: no return word in its trampoline' % name)
    return tail.replace(data, '    .global %s_ret\n    .hidden %s_ret\n%s_ret: .word 0' % (name, name, name))


def inline_tail(build, img, displaced, name, site):
    """the tail of a trampoline that ends the function itself: the words up to its `bx lr` in place of the jump back"""
    block = '\n'.join(build.jump_main(name, 'ret', site + 8)[0])
    if displaced.count(block) != 1: raise ValueError('hook %s: no jump back in its trampoline' % name)
    return displaced.replace(block, '\n'.join('    .word   0x%08x' % w for w in inline_words(build, img, site)))


def classify(build, img, hooks, special):
    """-> (original, inline, anchored): the hook names of each tail kind, and the own-tail hooks at a function's
    entry, whose function MHGU Recomp has to interpret. special: names whose trampoline hook_codegen builds whole."""
    entries = bl_targets(img)
    original, inline, anchored = set(), set(), []
    for name, site in hooks:
        w0, w1 = word_at(img, site), word_at(img, site + 4)
        if name in special:
            continue
        if plain(build, w0) and plain(build, w1):
            original.add(name)
        elif inline_words(build, img, site):
            inline.add(name)
        elif site in entries or (w0 & 0xFFFF4000) == 0xE92D4000:
            anchored.append((name, site))
    return original, inline, anchored


def find_anchors(build, img, places, hooks):
    """A pass-through hook for each place (name, address, forward): two plain words in the same function that no
    branch lands in, no literal load reads and no other hook holds. forward: search after the address only (a
    function's entry). A function that already holds one of the hooks past its entry needs none. -> [anchor address],
    one per function as far as the rules tell."""
    entries = bl_targets(img)
    windows = [(site, site + 8) for _, site in hooks]
    inside = [site for _, site in hooks if site not in entries and (word_at(img, site) & 0xFFFF4000) != 0xE92D4000]
    anchors = []

    def same_fn(a, b):
        lo, hi = min(a, b), max(a, b)
        return not any(x in entries for x in range(lo + 4, hi + 4, 4)) and \
            not any(is_return(word_at(img, x)) for x in range(lo, hi, 4))

    for name, at, forward in places:
        if any(same_fn(h, at) and abs(h - at) < 0x400 for h in anchors + inside): continue
        steps = range(8, 0x100, 4) if forward else sorted(range(-64, 68, 4), key=lambda d: (abs(d), d > 0))
        for d in steps:
            h = at + d
            if h in entries or h + 4 in entries or is_return(word_at(img, h - 4)) or word_at(img, h - 4) == 0: continue
            if not (plain(build, word_at(img, h)) and plain(build, word_at(img, h + 4))): continue
            if build.branch_into(img, h) is not None or pc_loaded(build, img, h) or pc_loaded(build, img, h + 4): continue
            if any(h < e and s < h + 8 for s, e in windows) or not same_fn(h, at): continue
            if build.plugin_checked(h, 8) is not None: continue
            anchors.append(h)
            windows.append((h, h + 8))
            break
        else:
            raise RuntimeError('%s at %x: no place for an anchor hook in its function' % (name, at))
    return anchors


def tables_asm(build, img, hooks, original, lits, anchors):
    """forge_tables.S (module/forge_plugin.c): the hooks, the literal patches and the anchors with their stubs.
    lits: [(literal, user, table symbol, delta, old literal)]"""
    out = ['    .section .data.forge, "aw"', '    .align 2']

    def table(sym, rows):
        out.extend(['    .global %s' % sym, '    .hidden %s' % sym, '%s:' % sym] +
                   ['    .word %s' % ', '.join(r) for r in rows] +
                   ['    .global %s_n' % sym, '    .hidden %s_n' % sym, '%s_n: .word %d' % (sym, len(rows))])

    table('forge_hooks', [(build.main_ref(site), '%s_tramp' % name, '%s_ret' % name if name in original else '0')
                          for name, site in hooks])
    table('forge_lits', [(build.main_ref(lit), build.main_ref(use + 8), '%s + %d' % (sym, delta), '0x%08x' % old)
                         for lit, use, sym, delta, old in lits])
    table('forge_anchors', [(build.main_ref(h), 'anchor_%x' % h, 'anchor_%x_orig' % h) for h in anchors])
    for h in anchors:   # Forge's original of the anchor: its two words, then h + 8
        out += ['    .text', '    .align 2', 'anchor_%x:' % h, '    sub     sp, sp, #4', '    push    {r0}',
                '    ldr     r0, .Lanchor_%x_off' % h, '.Lanchor_%x_pc:' % h, '    add     r0, pc, r0',
                '    ldr     r0, [r0]', '    str     r0, [sp, #4]', '    pop     {r0, pc}',
                '.Lanchor_%x_off: .word anchor_%x_orig - (.Lanchor_%x_pc + 8)' % (h, h, h),
                '    .data', '    .align 2', 'anchor_%x_orig: .word 0' % h]
    return '\n'.join(out) + '\n'


def elf2nro(elf):
    """NRO (flat: file offset = memory offset) from a linked ELF whose first 0x80 bytes of text are free for the header
    (module/forge_crt0.S): u32 at 4 = MOD0 offset (kept from crt0), "NRO0" at 0x10, file size at 0x18, the text / ro /
    data segments (offset, size) at 0x20, bss size at 0x38, build id at 0x40. Layout as switchbrew's NRO page
    describes it."""
    assert elf[:4] == b'\x7fELF' and elf[4] == 1, 'need ELF32'
    phoff, = struct.unpack_from('<I', elf, 0x1C)
    phentsize, phnum = struct.unpack_from('<HH', elf, 0x2A)
    loads = []
    for i in range(phnum):
        p_type, off, vaddr, paddr, filesz, memsz, flags, align = struct.unpack_from('<8I', elf, phoff + i * phentsize)
        if p_type == 1: loads.append((vaddr, off, filesz, memsz, flags))
    loads.sort()
    assert len(loads) == 3 and [l[4] & 7 for l in loads] == [5, 4, 6], 'need R-X, R--, RW- PT_LOADs: %r' % loads
    assert loads[0][0] == 0 and all(l[0] % 0x1000 == 0 for l in loads)
    page = lambda n: (n + 0xFFF) & ~0xFFF
    data_size = page(loads[2][2])
    img = bytearray(loads[2][0] + data_size)
    for vaddr, off, filesz, _, _ in loads:
        img[vaddr:vaddr + filesz] = elf[off:off + filesz]
    assert not any(img[8:0x80]), 'the first 0x80 bytes of text are not free for the NRO header'
    struct.pack_into('<4s3I', img, 0x10, b'NRO0', 0, len(img), 0)
    struct.pack_into('<6I', img, 0x20, 0, loads[1][0], loads[1][0], loads[2][0] - loads[1][0], loads[2][0], data_size)
    struct.pack_into('<I', img, 0x38, page(loads[2][3]) - data_size)
    img[0x40:0x60] = hashlib.sha256(bytes(img[0x80:])).digest()
    return bytes(img)
