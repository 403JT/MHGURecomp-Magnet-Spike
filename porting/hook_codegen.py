"""Preserve interrupted ARM state around the weapon's injected C callbacks.

The upstream helper still emits and validates the displaced instructions and
main-module return addresses. This adapter replaces only its callback wrapper.
"""


import forge_codegen

# Forge plugin build (build_module.py --forge, forge_codegen.py): the hooks whose trampoline jumps to Forge's original
# in place of replaying its two words, and the ones that end their function themselves. Empty in the normal build.
FORGE_ORIGINAL = set()
FORGE_INLINE = set()
# hooks whose whole trampoline is written below without the upstream replay: neither applies to them
FORGE_WHOLE = {'L2_E_CATEGORY_LITERAL', 'tf_icon_type', 'L2_D_LIST_LEVEL_TYPE25', 'L2_LIVE2_BOX_SORT_TYPE25',
               'UI1_PAGE5_TYPE_LABEL'}


def restore(target='recomp'):
    if target not in ('recomp', 'ryujinx'):
        raise ValueError('Unknown hook runtime target')
    flags = ['    msr     APSR_nzcvqg, r12']
    if target == 'ryujinx':
        # Ryujinx 1.3.3 throws NotImplementedException("APSR_g") for the
        # combined MSR. UADD8 sets GE[i] from each byte's carry without touching
        # NZCVQ. Spread the saved GE nibble into four 0/0x80 bytes, add each
        # byte to itself, then restore NZCVQ with the supported MSR form.
        # r0/r1 remain saved in the integer frame until the final pop.
        flags = [
            '    ubfx    r0, r12, #16, #4',
            '    orr     r0, r0, r0, lsl #14',
            '    movw    r1, #3', '    movt    r1, #3',
            '    and     r0, r0, r1',
            '    orr     r0, r0, r0, lsl #7',
            '    movw    r1, #0x0101', '    movt    r1, #0x0101',
            '    and     r0, r0, r1', '    lsl     r0, r0, #7',
            '    uadd8   r0, r0, r0', '    msr     APSR_nzcvq, r12',
        ]
    return [
        '    vpop    {d16-d31}', '    vpop    {d0-d15}',
        '    pop     {r0, r12}', '    vmsr    fpscr, r0',
        *flags, '    pop     {r0-r5, r12, lr}',
    ]


EXTRA_REGS = {
    'ms_local_world_shape': ('r6', 'r9', 'r7'),
    'ms_local_cancel_range': ('r8',),
    'ms_local_icon_tex': ('r6', 'r10'),
    'ms_local_file_id': ('r10','original_sp'),
    'tf_part_type': ('r6',),
    'tf_icon_type': ('r7','r5'),
    'tf_request': ('original_sp',),
    'tf_arc_path': ('original_sp',),
    'tf_lobby_swap': ('r7', 'r9'),
}

# W8 BEGIN: full-frame, observer-only midpoints. Original SP is restored BEFORE
# displaced SP-relative loads; callbacks have no handled/bx-lr escape route.
W8_MIDPOINTS = {'tf_head_other':0x172028,'tf_head_kind2':0x173878,
               'tf_head_player':0x174730,'tf_head_kind4':0x17583c,
               'tf_head_nonhunter':0x177d0c,'tf_teammate_launch':0x1760b4}

def w8_observer(displaced, name, callback, target):
    if target != 'recomp':
        raise ValueError('W8 observers are Recomp-only')
    prefix = [f'    .global {name}_tramp',f'    .hidden {name}_tramp',f'    .hidden {callback}',
              '    .align 2',f'{name}_tramp:',
              '    push {r0-r12, lr}','    mrs r12, apsr','    vmrs r0, fpscr',
              '    push {r0, r12}','    vpush {d0-d15}','    vpush {d16-d31}',
              '    add r0, sp, #264','    add r1, sp, #320',f'    bl {callback}']
    restore_full = restore(target)[:-1] + ['    pop {r0-r12, lr}']
    return '\n'.join(prefix+restore_full)+'\n'+displaced+'\n'
# W8 END


# W22 callbacks return a named continuation selector, never bx LR from a
# midpoint. Full interrupted integer/VFP/APSR/FPSCR state survives each exit.
W22_GUARD = {'tf_guard_stamina':(0x2f2d54,[0x2f2d68]),
             'tf_guard_angle':(0x2f2d84,[0x2f2e7c,0x2f2cc8]),
             'tf_guard_response':(0x2f0790,[0x2f0770]),
             # L2-D BEGIN: smithy list +0xd0 level branch for type 25.
             'L2_D_LIST_LEVEL_TYPE25':(0x6f95ec,[0x6f95f4,0x6f9604])}
             # L2-D END (handled before generic trampoline; displaced bhi not replayed)
def w22_guard(build, displaced, name, callback, target):
    if target != 'recomp': raise ValueError('W22 is Recomp-only')
    targets=W22_GUARD[name][1]
    prefix=[f'    .global {name}_tramp',f'    .hidden {name}_tramp',f'    .hidden {callback}',
            '    .align 2',f'{name}_tramp:',
            '    push {r0-r12,lr}','    mrs r12,apsr','    vmrs r0,fpscr',
            '    push {r0,r12}','    vpush {d0-d15}','    vpush {d16-d31}',
            '    add r0,sp,#264','    add r1,sp,#320',f'    bl {callback}']
    restore_full=restore(target)[:-1]+['    pop {r0-r12,lr}']
    for i in range(len(targets)):
        prefix += [f'    cmp r0,#{i+1}',f'    beq .L{name}_exit{i}']
    out='\n'.join(prefix+restore_full)+'\n'+displaced+'\n'
    data=[]
    for i,addr in enumerate(targets):
        jump,words=build.jump_main(name,f'w22exit{i}',addr)
        out+='\n'.join([f'.L{name}_exit{i}:',*restore_full,*jump])+'\n'
        data+=words
    out+='    .pushsection .data.hookret, "aw"\n    .align 2\n'
    out+='\n'.join(data)+'\n'
    return out+'    .popsection\n'

W11B_MIDPOINTS = {'tf_icon_box': 7256080, 'tf_icon_forge': 7309416, 'tf_icon_equipped': 7332832, 'tf_icon_upgrade': 7341588, 'tf_icon_upgrade_alt': 7346080, 'tf_icon_detail': 7350764}
W26_MIDPOINTS = {'tf_evade_contact': 0x16b3c8}

# L2-E-A BEGIN: category ordinal -> type at 0x6f2cec (add r1,pc,r1; ldrb r0,[r1,r0]).
L2E_CATEGORY_SITE = (0x6f2cec, (0xE08F1001, 0xE7D10000))
# L2-E-A END


# L1-B BEGIN: exact eight-byte guards for all ten reserved sites.
L1B_SITES = {
    'L1_B_SLOT_HELPER': (0xdae68, (0xe59f1008, 0xe08f1001)),
    'L1_B_CLASS_HELPER': (0xdaea4, (0xe59f1008, 0xe08f1001)),
    'L1_B_SLOT_INLINE': (0xdb604, (0xe7922103, 0xe3520000)),
    'L1_B_FREE_SLOTS_INLINE': (0xdb6ac, (0xe7922103, 0xe3520000)),
    'L1_B_WEAPON_ENTRY': (0xdaee8, (0xe1d000b4, 0xe200001f)),
    'L1_B_WEAPON_SCALAR': (0xdaf04, (0xe2401007, 0xe3a00000)),
    'L1_B_BASE_WRAPPER': (0x13f03c, (0xe1d120b4, 0xe202301f)),
    'L1_B_APPEARANCE_WRAPPER': (0x13f060, (0xe92d4830, 0xe1a04000)),
    'L1_B_BOX_CLASS': (0x145b58, (0xe92d4830, 0xe3a0202c)),
    'L1_B_BM_SELECTOR': (0x26ee78, (0xe2400007, 0xe350000e)),
}
L1B_HELPERS = {'L1_B_SLOT_HELPER': 22674728, 'L1_B_CLASS_HELPER': 22674892}
L1B_MIDPOINTS = {'L1_B_SLOT_INLINE':0xdb604,'L1_B_FREE_SLOTS_INLINE':0xdb6ac,'L1_B_BM_SELECTOR':0x26ee78}
def l1b_helper(build,img,name,site):
    # Both displaced helpers materialize different PC-relative native tables.
    # Validate the literal target too; even a normally handled type must have
    # a correct native fallthrough at arbitrary main-module load bases.
    import struct
    table=(struct.unpack_from('<I',img,site+16)[0]+site+12)&0xffffffff
    if table!=L1B_HELPERS[name]:raise ValueError('L1-B helper table target changed')
    modified=bytearray(img);struct.pack_into('<2I',modified,site,0xe1a00000,0xe1a00000)
    original=build.trampoline(modified,name,site)
    pair='    .word   0xe1a00000\n    .word   0xe1a00000'
    replacement='\n'.join([f'    ldr r1, .L{name}_addroff',f'.L{name}_addrpc:',
                           '    add r1, pc, r1','    ldr r1, [r1]'])
    if original.count(pair)!=1:raise ValueError('L1-B relocation template changed')
    original=original.replace(pair,replacement)
    original+=f'\n.L{name}_addroff: .word {name}_table - (.L{name}_addrpc + 8)\n'
    original+='    .pushsection .data.hookret, "aw"\n    .align 2\n'
    original+=f'{name}_table: .word '+build.main_ref(table)+'\n    .popsection\n'
    return original
# L1-B END


# L2-C2 BEGIN: full-frame entry wrappers for six accepted non-PC-relative pairs.
L2C2_SITES = {
    'L2_C2_COLOR': (0xdb3e0, (3912058928, 3796750344)),
    'L2_C2_RAW': (0xdb7e0, (3912058928, 3785379840)),
    'L2_C2_AFFINITY': (0xdb88c, (3912058928, 3785379840)),
    'L2_C2_SHARPNESS': (0xdb900, (3912058928, 3785379840)),
    'L2_C2_ELEMENT_TYPES': (0xdb984, (3912058928, 3785379841)),
    'L2_C2_ELEMENT_VALUES': (0xdba5c, (3912058928, 3785379840)),
}
def l2c2_entry(displaced,name,callback,target):
    if target!='recomp':raise ValueError('C2 entry wrappers are Recomp-only')
    prefix=[f'    .global {name}_tramp',f'    .hidden {name}_tramp',f'    .hidden {callback}',
            '    .align 2',f'{name}_tramp:',
            '    push {r0-r12,lr}','    mrs r12,apsr','    vmrs r0,fpscr',
            '    push {r0,r12}','    vpush {d0-d15}','    vpush {d16-d31}',
            '    add r0,sp,#264','    add r1,sp,#320',f'    bl {callback}',
            '    cmp r0,#0',f'    bne .L{name}_handled']
    full=restore(target)[:-1]+['    pop {r0-r12,lr}']
    return '\n'.join(prefix+full)+'\n'+displaced+'\n'+'\n'.join([f'.L{name}_handled:',*full,'    bx lr'])+'\n'
# L2-C2 END


# L2-G1 BEGIN: immutable accepted pairs, full-frame entry/midpoint wrappers.
L2G1_SITES = {'L2_G1_QUEST_COUNTER': (5403076, (3788505268, 3791654943)), 'L2_G1_RECEIVE_HUNTER': (2107540, (3912056944, 3785375746)), 'L2_G1_RECEIVE_PROWLER': (2111184, (3912059120, 3785375746)), 'L2_G1_FORGE_TRANSACTION': (7319536, (3912058928, 3796750408)), 'L2_G1_UPGRADE_TRANSACTION': (7352348, (3912059888, 3796750384)), 'L2_G1_SELL_TRANSACTION': (1323920, (3912060912, 3796750340)), 'L2_G1_FORGE_EQUIP_GATE': (7323492, (3788768700, 3813670933))}
L2G1_SITES['L2_G1_UPGRADE_MILESTONE']=(0x7033b4,(0xe59f0244,0xe1a01006))
L2G1_ENTRIES = set(L2G1_SITES)-{'L2_G1_QUEST_COUNTER','L2_G1_FORGE_EQUIP_GATE','L2_G1_UPGRADE_MILESTONE'}
W22_GUARD.update({'L2_G1_QUEST_COUNTER':(0x5271c4,[0x527310]),
                 'L2_G1_FORGE_EQUIP_GATE':(0x6fbf64,[0x6fbf70,0x6fc1c8]),
                 'L2_G1_UPGRADE_MILESTONE':(0x7033b4,[0x7035a4])})
# L2-G1 END

# L2-H BEGIN: accepted full-frame function-entry pairs; no PC relocation.
L2H_SITES={'L2_H_EQUIP_DIRECT_ENTRY':(0x26e964,(0xe92d4bf0,0xe24dd030)),
           'L2_H_EQUIP_BOX_INDEX':(0x26eaa8,(0xe92d4ff0,0xe24dd02c))}
# L2-H END

# L2-LIVE2 BEGIN: seven mid-function type-25 sites (exact 8-byte guards; never bx lr).
L2LIVE2_SITES = {
    'L2_LIVE2_MODEL_SYNC_TYPE25':    (0x2874cc, (0xe2400007, 0xe3a06000)),
    'L2_LIVE2_PREVIEW_MODE_TYPE25':  (0x4add38, (0xe3510016, 0xe3a02003)),
    'L2_LIVE2_PREVIEW_XFORM_TYPE25': (0x4adc54, (0xe0810300, 0xe3a01007)),
    'L2_LIVE2_PREVIEW_PART1_TYPE25': (0x4adc9c, (0xe5940048, 0xe2400008)),
    'L2_LIVE2_PREVIEW_CAM_TYPE25':   (0x4adf5c, (0xe3510015, 0x92411006)),
    'L2_LIVE2_FORGE_HEADER_TYPE25':  (0x6f8678, (0xe2861002, 0xe3023d5d)),
    'L2_LIVE2_BOX_SORT_TYPE25':      (0x1422ec, (0xe3500015, 0x8a000041)),
}
L2LIVE2_OBSERVERS = {
    'L2_LIVE2_PREVIEW_MODE_TYPE25':  0x4add38,
    'L2_LIVE2_PREVIEW_XFORM_TYPE25': 0x4adc54,
    'L2_LIVE2_PREVIEW_CAM_TYPE25':   0x4adf5c,
}
W22_GUARD.update({
    'L2_LIVE2_MODEL_SYNC_TYPE25':    (0x2874cc, [0x2874dc]),
    'L2_LIVE2_PREVIEW_PART1_TYPE25': (0x4adc9c, [0x4adca4]),
    'L2_LIVE2_FORGE_HEADER_TYPE25':  (0x6f8678, [0x6f8680]),
    'L2_LIVE2_BOX_SORT_TYPE25':      (0x1422ec, [0x1422f4, 0x1423fc]),
})
# L2-LIVE2 END
# L2-UI1 BEGIN: five accepted gen43 sites (exact 8-byte guards; midpoints use jump_main).
UI1_SITES = {
    'UI1_PANEL_PAGE_COUNT':   (0x57edac, (0xe92d4070, 0xe1a06000)),
    'UI1_PANEL_PAGE_BUILD':   (0x57ee34, (0xe92d4ff0, 0xe24dd02c)),
    'UI1_PAGE5_TYPE_LABEL':   (0x58000c, (0xe3500015, 0xca000036)),
    'UI1_HEADER_LEVEL_BADGE': (0x585888, (0xe2412007, 0xe352000f)),
    'UI1_WEAPON_DEFENSE':     (0x0dbe74, (0xe92d4830, 0xe1a05000)),
}
UI1_ENTRIES = {'UI1_PANEL_PAGE_COUNT', 'UI1_PANEL_PAGE_BUILD', 'UI1_WEAPON_DEFENSE'}
UI1_OBSERVERS = {'UI1_HEADER_LEVEL_BADGE': 0x585888}
W22_GUARD['UI1_PAGE5_TYPE_LABEL'] = (0x58000c, [0x580014, 0x5800f0])
# L2-UI1 END
def trampoline(build, img, name, site, target='recomp', callback=None, extra_regs=None):
    # L2-UI1 BEGIN: fail closed if site or displaced bytes ever drift.
    if name in UI1_SITES:
        import struct
        if target != 'recomp' or (site, struct.unpack_from('<2I', img, site)) != UI1_SITES[name]:
            raise ValueError('L2-UI1 native site/original words changed')
    # L2-UI1 END
    # L2-LIVE2 BEGIN: fail closed if site or displaced bytes ever drift.
    if name in L2LIVE2_SITES:
        import struct
        if target != 'recomp' or (site, struct.unpack_from('<2I', img, site)) != L2LIVE2_SITES[name]:
            raise ValueError('L2-LIVE2 native site/original words changed')
    # L2-LIVE2 END
    # L2-H BEGIN: preserve every original word and fail on changed targets.
    if name in L2H_SITES:
        import struct
        if target!='recomp' or (site,struct.unpack_from('<2I',img,site))!=L2H_SITES[name]:
            raise ValueError('H native site/original words changed')
    # L2-H END
    # L2-G1 BEGIN: no instruction relocation is assumed without exact bytes.
    if name in L2G1_SITES:
        import struct
        if target!='recomp' or (site,struct.unpack_from('<2I',img,site))!=L2G1_SITES[name]:
            raise ValueError('G1 native site/original words changed')
    # L2-G1 END
    # L2-C2 BEGIN: immutable accepted pairs, including COLOR's SP subtraction.
    if name in L2C2_SITES:
        import struct
        if target!='recomp' or (site,struct.unpack_from('<2I',img,site))!=L2C2_SITES[name]:
            raise ValueError('C2 native site/original words changed')
    # L2-C2 END
    # L1-B BEGIN: reject changed originals/targets before emitting any code.
    if name in L1B_SITES:
        import struct
        if target!='recomp' or (site,struct.unpack_from('<2I',img,site))!=L1B_SITES[name]:
            raise ValueError('L1-B native site/original words changed')
    # L1-B END
    if name == 'L2_E_CATEGORY_LITERAL':
        import struct
        if target != 'recomp' or (site, struct.unpack_from('<2I', img, site)) != L2E_CATEGORY_SITE:
            raise ValueError('L2-E category site/original words changed')
        cb = callback or 'wp_L2_E_CATEGORY_LITERAL_c'
        # L2-LIVE1 BEGIN: this is a midpoint, not a function-return hook.
        # Materialize the displaced ADD's original PC in the saved r1, then
        # resume after the pair with the caller's native frame still active.
        jump, words = build.jump_main(name, 'continue', site + 8)
        prefix = [f'    .global {name}_tramp', f'    .hidden {name}_tramp', f'    .hidden {cb}',
                  '    .align 2', f'{name}_tramp:',
                  '    push {r0-r5,r12,lr}', '    mrs r12,apsr', '    vmrs r0,fpscr',
                  '    push {r0,r12}', '    vpush {d0-d15}', '    vpush {d16-d31}',
                  '    ldr r1,.Ll2e_native_pc_off', '.Ll2e_native_pc_load:',
                  '    add r1,pc,r1', '    ldr r1,[r1]', '    ldr r2,[sp,#268]',
                  '    add r1,r1,r2', '    str r1,[sp,#268]',
                  '    add r0,sp,#264', f'    bl {cb}',
                  '    cmp r0,#0', '    bne .Ll2e_cat_done']
        return '\n'.join(prefix + restore(target) + ['    ldrb r0,[r1,r0]',
                  '    b .Ll2e_cat_continue', '.Ll2e_cat_done:'] + restore(target) +
                  ['.Ll2e_cat_continue:', *jump,
                   '.Ll2e_native_pc_off: .word L2_E_CATEGORY_LITERAL_native_pc - (.Ll2e_native_pc_load + 8)',
                   '    .pushsection .data.hookret, "aw"', '    .align 2',
                   'L2_E_CATEGORY_LITERAL_native_pc: .word ' + build.main_ref(site + 8),
                   *words, '    .popsection']) + '\n'
        # L2-LIVE1 END
    if name == 'tf_icon_type':
        import struct
        if site != 0x560c64 or struct.unpack_from('<2I', img, site) != (0xe7d00001,0xe12fff1e):
            raise ValueError('Tonfa icon getter tail changed')
        cb = callback or name + '_c'
        prefix = [f'    .global {name}_tramp',f'    .hidden {name}_tramp',f'    .hidden {cb}',
            '    .align 2',f'{name}_tramp:',
            '    push {r0-r5,r12,lr}','    mrs r12,apsr','    vmrs r0,fpscr',
            '    push {r0,r12}','    vpush {d0-d15}','    vpush {d16-d31}',
            '    add r0,sp,#264','    mov r1,r7','    mov r2,r5',f'    bl {cb}',
            '    cmp r0,#0','    bne .Ltf_icon_tail_done']
        return '\n'.join(prefix + restore(target) + ['    ldrb r0,[r0,r1]','    bx lr',
            '.Ltf_icon_tail_done:'] + restore(target) + ['    bx lr']) + '\n'
    if name in build.REPLACE_HOOKS or name in build.MID_EXIT:
        raise ValueError('This wrapper supports only the standalone weapon hooks')
    if name == 'L2_D_LIST_LEVEL_TYPE25':
        import struct
        if site != 0x6f95ec or struct.unpack_from('<2I', img, site) != (0xE352000E, 0x8A000003):
            raise ValueError('L2-D list level site/original words changed')
        modified = bytearray(img)
        struct.pack_into('<2I', modified, site, 0xE1A00000, 0xE1A00000)
        original = build.trampoline(modified, name, site)
        _, separator, displaced = original.partition('    bxne    lr\n')
        if not separator:
            raise ValueError('Upstream trampoline layout changed')
        callback = callback or 'wp_' + name + '_c'
        return w22_guard(build, displaced, name, callback, target)
    # L2-LIVE2 BEGIN: displaced bhi at 0x1422f0 is PC-relative; never replay raw branch.
    if name in ('L2_LIVE2_BOX_SORT_TYPE25', 'UI1_PAGE5_TYPE_LABEL'):
        import struct
        modified = bytearray(img)
        struct.pack_into('<2I', modified, site, 0xE1A00000, 0xE1A00000)
        original = build.trampoline(modified, name, site)
        _, separator, displaced = original.partition('    bxne    lr\n')
        if not separator:
            raise ValueError('Upstream trampoline layout changed')
        callback = callback or 'wp_' + name + '_c'
        return w22_guard(build, displaced, name, callback, target)
    # L2-LIVE2 END
    if name in L1B_HELPERS:
        original=l1b_helper(build,img,name,site)
    elif name=='tf_part_type':
        # Exact two-word PC-relative table address materialization. Upstream
        # cannot relocate ADD Rd,PC,Rd; replace the pair as a single relocated
        # data-word load. Other instructions/addresses are still rejected.
        import struct
        if site!=0x277830 or struct.unpack_from('<2I',img,site)!=(0xe59f000c,0xe08f0000):
            raise ValueError('tf_part_type original table prologue changed')
        table=(struct.unpack_from('<I',img,site+0x14)[0]+site+12)&0xffffffff
        modified=bytearray(img);struct.pack_into('<2I',modified,site,0xe1a00000,0xe1a00000)
        original=build.trampoline(modified,name,site)
        pair='    .word   0xe1a00000\n    .word   0xe1a00000'
        replacement='\n'.join(['    ldr r0, .Ltf_part_addroff','.Ltf_part_addrpc:',
            '    add r0, pc, r0','    ldr r0, [r0]'])
        if pair not in original: raise ValueError('part relocation template changed')
        original=original.replace(pair,replacement)
        original+='\n.Ltf_part_addroff: .word tf_part_table - (.Ltf_part_addrpc + 8)\n'
        original+='    .pushsection .data.hookret, "aw"\n    .align 2\ntf_part_table: .word '+build.main_ref(table)+'\n    .popsection\n'
    else:
        original = build.trampoline(img, name, site)
    _, separator, displaced = original.partition('    bxne    lr\n')
    if not separator:
        raise ValueError('Upstream trampoline layout changed')
    replay = displaced   # (the tail that replays the two words: the Forge build swaps `displaced` for another)
    if name in FORGE_ORIGINAL:
        displaced = forge_codegen.original_tail(build, displaced, name, site)
    elif name in FORGE_INLINE:
        displaced = forge_codegen.inline_tail(build, img, displaced, name, site)
    callback = callback or name + '_c'
    # L2-H BEGIN: same full integer/flags/FPSCR/VFP frame as accepted C2/G1.
    if name in L2H_SITES:return l2c2_entry(displaced,name,callback,target)
    # L2-H END
    if name in L2C2_SITES:return l2c2_entry(displaced,name,callback,target)
    # L2-G1 BEGIN: five function entries have a handled-return route.
    if name in L2G1_ENTRIES:
        body=l2c2_entry(displaced,name,callback,target)
        if name=='L2_G1_UPGRADE_TRANSACTION':
            body=body.replace(displaced,'    .global tf_g1_upgrade_native\n    .hidden tf_g1_upgrade_native\ntf_g1_upgrade_native:\n'+displaced,1)
        if name=='L2_G1_FORGE_TRANSACTION':
            helper=replay.replace(name,name+'_UI')
            old=build.main_ref(site+8);assert helper.count(old)==1
            helper=helper.replace(old,build.main_ref(0x6fb000))
            lines=helper.splitlines(keepends=True)
            assert '0xe92d4830' in lines[0] and '0xe24dd048' in lines[1]
            lines.insert(2,'    mov r4,r0\n')
            body+='    .global tf_g1_forge_ui\n    .hidden tf_g1_forge_ui\ntf_g1_forge_ui:\n'+''.join(lines)
        return body
    # L2-G1 END
    # L2-UI1 BEGIN: full-frame entry wrappers + native continuations for page count/build.
    if name in UI1_ENTRIES:
        body = l2c2_entry(displaced, name, callback, target)
        if name == 'UI1_PANEL_PAGE_COUNT':
            body = body.replace(displaced, '    .global ui1_page_count_native\n    .hidden ui1_page_count_native\nui1_page_count_native:\n' + displaced, 1)
        elif name == 'UI1_PANEL_PAGE_BUILD':
            body = body.replace(displaced, '    .global ui1_page_build_native\n    .hidden ui1_page_build_native\nui1_page_build_native:\n' + displaced, 1)
        return body
    # L2-UI1 END
    # W8 BEGIN: explicit full r0-r12/LR + native-SP capture at accepted sites.
    if name in W8_MIDPOINTS or name in W11B_MIDPOINTS or name in W26_MIDPOINTS or name in L1B_MIDPOINTS or name in L2LIVE2_OBSERVERS or name in UI1_OBSERVERS:
        if site != {**W8_MIDPOINTS,**W11B_MIDPOINTS,**W26_MIDPOINTS,**L1B_MIDPOINTS,**L2LIVE2_OBSERVERS,**UI1_OBSERVERS}[name]:
            raise ValueError('W8 midpoint/address mismatch')
        return w8_observer(displaced, name, callback, target)
    # W8 END
    if name in W22_GUARD:
        if site != W22_GUARD[name][0]: raise ValueError('W22 midpoint changed')
        return w22_guard(build,displaced,name,callback,target)
    registers = (EXTRA_REGS if extra_regs is None else extra_regs).get(name, ())
    prefix = [
        f'    .global {name}_tramp', f'    .hidden {name}_tramp', f'    .hidden {callback}',
        '    .align 2', f'{name}_tramp:',
        '    push    {r0-r5, r12, lr}', '    mrs     r12, apsr', '    vmrs    r0, fpscr',
        '    push    {r0, r12}', '    vpush   {d0-d15}', '    vpush   {d16-d31}',
        # The C callback receives the same register array as upstream. The
        # stack remains aligned to 8 bytes at the call boundary (296 bytes).
        '    add     r0, sp, #264',
        *[(f'    add     r{i+1}, sp, #296' if reg=='original_sp' else f'    mov     r{i+1}, {reg}') for i, reg in enumerate(registers)],
        f'    bl      {callback}',
        '    cmp     r0, #0', f'    bne     .L{name}_handled',
    ]
    return '\n'.join(prefix + restore(target)) + '\n' + displaced + '\n' + '\n'.join(
        [f'.L{name}_handled:'] + restore(target) + ['    bx      lr']) + '\n'
