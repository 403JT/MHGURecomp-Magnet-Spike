"""Compiled ARM Unicorn regression test for Issue #4B (runtime HD_cmn_icon_GSM_NOMIP icon patcher).

Compiles porting/module/icon_tex.c as ARM and runs ms_local_icon_tex_c under Unicorn against:
1. Real vanilla HD_cmn_icon_GSM_NOMIP textures from ALL 7 MHGU languages (chS, chT, eng, fre, ger, ita, spa).
2. A synthetic 4x (1024x2048) HD UI RGBA8 atlas.
3. An atlas whose icon cell is already occupied (must preserve user's custom icon).
4. A non-icon texture path and a non-RGBA8 texture format (must remain untouched).
"""
import json
import struct
import sys
from pathlib import Path
import numpy as np
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_PROT_ALL, arm_const as A

from build_module import HERE, MOD, MS, UPMOD, OUT, ROOT, run, symbols

sys.path[:0] = [str(MS.parent.parent / 'tools')]
import arcpack, tex

ROM_NX = ROOT / 'MHGURecomp.0.14.0/Windows-MHGURecomp/data/romfs/nativeNX'
LANGS = ('chS', 'chT', 'eng', 'fre', 'ger', 'ita', 'spa')
SPOTS = ((184, 48, 16), (208, 32, 24))


def compile_test():
    folder = OUT / 'regression'
    folder.mkdir(parents=True, exist_ok=True)
    flags = ['--target=armv7a-none-eabihf', '-mcpu=cortex-a57', '-marm', '-mfloat-abi=hard',
             '-ffreestanding', '-fno-builtin', '-nostdlib', '-O2', '-ffunction-sections', '-fdata-sections',
             '-fno-unwind-tables', '-fno-asynchronous-unwind-tables', '-DMS_RECOMP',
             '-I', MOD, '-I', MS / 'module', '-I', MS / 'gen', '-I', UPMOD, '-I', OUT]
    obj, elf = folder / 'icon-tex.o', folder / 'icon-tex.elf'
    run('clang', *flags, '-c', HERE / 'tests/icon_tex_harness.c', '-o', obj)
    run('ld.lld', '-m', 'armelf_linux_eabi', '-static', '--gc-sections', '--image-base=0x10000',
        '-e', 'test_icon_tex', '-u', 'test_icon_tex', '-o', elf, obj)
    data = elf.read_bytes()
    return data, symbols(data)


def run_hook(elf_bytes, syms, path_str, raw_tex_bytes, width, height, fmt=0x07, mips=1):
    # Parse ELF PT_LOAD segments
    phoff = struct.unpack_from('<I', elf_bytes, 0x1c)[0]
    phentsize, phnum = struct.unpack_from('<HH', elf_bytes, 0x2a)
    uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
    uc.mem_map(0x00010000, 0x00100000, UC_PROT_ALL)  # code + data
    uc.mem_map(0x10000000, 0x01000000, UC_PROT_ALL)  # 16 MB buffer + structs + stack
    for i in range(phnum):
        ptype, off, vaddr, paddr, filesz, memsz, flags, align = struct.unpack_from('<8I', elf_bytes, phoff + i * phentsize)
        if ptype == 1:
            uc.mem_write(vaddr, elf_bytes[off:off + filesz])
    # Enable VFP just in case
    STACK = 0x10010000
    REGS = 0x10020000   # caller sp = REGS + 32; tex ptr at caller sp + 0x2c = REGS + 0x4c
    TEX_OBJ = 0x10030000
    HDR = 0x10040000
    BUF = 0x10100000
    END = 0x000ffff0

    uc.mem_write(TEX_OBJ, bytes(0x100))
    pbytes = path_str.encode('ascii') + b'\x00'
    uc.mem_write(TEX_OBJ + 8, pbytes)
    uc.mem_write(TEX_OBJ + 0xdc, struct.pack('<II', width, height))

    t0 = 0xA0 | (2 << 14) | (2 << 28)
    t1 = mips | (width << 6) | (height << 19)
    w2 = 1 | (fmt << 8) | (1 << 16)
    uc.mem_write(HDR, struct.pack('<III', t0, t1, w2))

    uc.mem_write(REGS, bytes(0x80))
    uc.mem_write(REGS + 5 * 4, struct.pack('<I', BUF))        # regs[R5] = buf
    uc.mem_write(REGS + 32 + 0x2c, struct.pack('<I', TEX_OBJ))  # [caller_sp + 0x2c] = rTexture*
    uc.mem_write(BUF, raw_tex_bytes)

    uc.reg_write(A.UC_ARM_REG_SP, STACK)
    uc.reg_write(A.UC_ARM_REG_LR, END)
    uc.reg_write(A.UC_ARM_REG_R0, REGS)
    uc.reg_write(A.UC_ARM_REG_R1, len(raw_tex_bytes))
    uc.reg_write(A.UC_ARM_REG_R2, HDR)
    uc.emu_start(syms['test_icon_tex'], END)
    ret = uc.reg_read(A.UC_ARM_REG_R0)
    return ret, bytes(uc.mem_read(BUF, len(raw_tex_bytes)))


def main():
    elf_bytes, syms = compile_test()
    checks = {}
    ref_c0 = ref_c1 = None

    # 1. Test ALL 7 real vanilla language atlases!
    for lang in LANGS:
        arc_p = ROM_NX / lang / 'arc' / f'resident_{lang}.arc'
        _, ents = arcpack.read(arc_p.read_bytes())
        ep, _, tdata = next(e for e in ents if e[0].endswith('HD_cmn_icon_GSM_NOMIP'))
        h = tex.parse(tdata)
        orig_img = np.array(tex.decode(tdata))
        ret, new_pixels = run_hook(elf_bytes, syms, ep, h['data'], h['width'], h['height'], h['fmt'], h['mips'])
        # Re-wrap header + mutated pixels and decode with tex.decode!
        prefix = tdata[:len(tdata) - len(h['data'])]
        new_img = np.array(tex.decode(prefix + new_pixels))
        scale = h['width'] // 256
        mask = np.zeros(orig_img.shape[:2], bool)
        for x, y, n in SPOTS:
            mask[y * scale:(y + n) * scale, x * scale:(x + n) * scale] = True
        c0 = new_img[48 * scale:64 * scale, 184 * scale:200 * scale]
        c1 = new_img[32 * scale:56 * scale, 208 * scale:232 * scale]
        if ref_c0 is None:
            ref_c0, ref_c1 = c0, c1
        checks[f'{lang}_ret_0'] = (ret == 0)
        checks[f'{lang}_both_cells_painted'] = bool((c0[:, :, 3] > 0).sum() == 341 and (c1[:, :, 3] > 0).sum() == 715)
        checks[f'{lang}_matches_eng_icon'] = bool(np.array_equal(c0, ref_c0) and np.array_equal(c1, ref_c1))
        checks[f'{lang}_outside_pixels_unchanged'] = bool(np.array_equal(orig_img[~mask], new_img[~mask]))

    # 2. Test synthetic 4x (1024x2048) HD UI atlas!
    hd_blank = np.zeros((2048, 1024, 4), np.uint8)
    hd_blank[10, 10] = (12, 34, 56, 255)  # sentinel outside cells
    hd_tex = tex.encode_gu(hd_blank, 'rgba8', mips=1)
    hd_h = tex.parse(hd_tex)
    ret, hd_mut = run_hook(elf_bytes, syms, 'spa\\GUI\\99_texture\\HD_cmn_icon_GSM_NOMIP',
                           hd_h['data'], 1024, 2048, 0x07, 1)
    hd_out = np.array(tex.decode(hd_tex[:len(hd_tex) - len(hd_h['data'])] + hd_mut))
    hd_c0 = hd_out[48 * 4:64 * 4, 184 * 4:200 * 4]
    hd_c1 = hd_out[32 * 4:56 * 4, 208 * 4:232 * 4]
    checks['hd_4x_painted'] = bool(ret == 0 and (hd_c0[:, :, 3] > 0).sum() == 341 * 4 and (hd_c1[:, :, 3] > 0).sum() == 715 * 4)
    checks['hd_4x_outside_sentinel_intact'] = bool(tuple(hd_out[10, 10]) == (12, 34, 56, 255))

    # 3. Test occupied cell preservation (custom user icon must NOT be overwritten!)
    custom = np.zeros((1024, 512, 4), np.uint8)
    custom[48 * 2 + 5, 184 * 2 + 5] = (200, 100, 50, 255)  # custom pixel in cell 0
    custom_tex = tex.encode_gu(custom, 'rgba8', mips=1)
    ch = tex.parse(custom_tex)
    _, cmut = run_hook(elf_bytes, syms, 'eng\\GUI\\99_texture\\HD_cmn_icon_GSM_NOMIP',
                       ch['data'], 512, 1024, 0x07, 1)
    cout = np.array(tex.decode(custom_tex[:len(custom_tex) - len(ch['data'])] + cmut))
    checks['custom_cell0_preserved'] = bool(tuple(cout[48 * 2 + 5, 184 * 2 + 5]) == (200, 100, 50, 255) and
                                            (cout[48 * 2:64 * 2, 184 * 2:200 * 2, 3] > 0).sum() == 1)
    checks['empty_cell1_still_painted'] = bool((cout[32 * 2:56 * 2, 208 * 2:232 * 2, 3] > 0).sum() == 715)

    # 4. Non-matching path & non-RGBA8 format remain untouched
    _, mut_other = run_hook(elf_bytes, syms, 'eng\\GUI\\99_texture\\HD_hud_icon_BM_MQ_NOMIP',
                            ch['data'], 512, 1024, 0x07, 1)
    checks['other_texture_untouched'] = (mut_other == ch['data'])
    _, mut_bc3 = run_hook(elf_bytes, syms, 'eng\\GUI\\99_texture\\HD_cmn_icon_GSM_NOMIP',
                          ch['data'], 512, 1024, 0x17, 1)
    checks['non_rgba8_untouched'] = (mut_bc3 == ch['data'])

    report = {'checks': checks, 'all_passed': all(checks.values())}
    (HERE / 'reports').mkdir(exist_ok=True)
    (HERE / 'reports/icon-tex-regression.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
    print(json.dumps({'checks': len(checks), 'failed': [k for k, v in checks.items() if not v],
                      'all_passed': report['all_passed']}))
    assert report['all_passed'], checks


if __name__ == '__main__':
    main()
