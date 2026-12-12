"""Build only the Magnet Spike code, without the upstream monster expansion.

The output stays in porting/output. This script never installs or launches it.
"""
import argparse
import importlib.util
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys

from prepare_frontier import CONVERTER, HERE, ROOT
from prepare_frontier import sha
from audit_inputs import audit
import hook_codegen
import forge_codegen

OUT = HERE / "output"
MOD = HERE / "module"
UPMOD = CONVERTER / "module"
MS = CONVERTER / "weapons/magnet_spike"
TOOLCHAIN = ROOT / "MHGURecomp-master/obj/toolchain/ucrt64/bin"


def symbols(elf):
    shoff = struct.unpack_from('<I', elf, 0x20)[0]
    shsize, count = struct.unpack_from('<HH', elf, 0x2e)
    sections = [struct.unpack_from('<10I', elf, shoff + shsize * i) for i in range(count)]
    out = {}
    for sec in sections:
        if sec[1] != 2:
            continue
        names = sections[sec[6]]
        names = elf[names[4]:names[4] + names[5]]
        for off in range(sec[4], sec[4] + sec[5], sec[9]):
            name, value, _, _, _, _ = struct.unpack_from('<IIIBBH', elf, off)
            end = names.find(b'\0', name)
            out[names[name:end].decode()] = value
    return out


def run(exe, *args):
    cmd = [str(TOOLCHAIN / (exe + '.exe')), *map(str, args)]
    result = subprocess.run(cmd, text=True, capture_output=True)
    if result.stderr:
        print(result.stderr, end='', file=sys.stderr)
    if result.returncode:
        raise RuntimeError(f'{exe} failed: exit {result.returncode}')
    return result.stdout


def target_settings(target):
    """Keep emulator output separate from the published Recomp payload."""
    defines = ['MS_SLICE', 'MS_GS_TREE', 'WP_MULTI', 'WP_TF_RESOURCES']
    if target == 'recomp':
        defines.append('WP_TF_ENGINE')  # W6 separate interpreter; Recomp only.
    if target == 'recomp':
        defines.append('MS_RECOMP')
        out = OUT
    elif target == 'ryujinx':
        out = OUT / 'ryujinx'
    else:
        raise ValueError(f'Unsupported target: {target}')
    defines.append('MS_BALANCE')
    return out, defines


def literal_patches(build, img):
    """(literal, user, module table symbol, delta, old literal) for each pc-relative literal of main that is moved to
    one of the module's tables: the user then addresses table + delta"""
    # L2-E-A BEGIN: relocated forge + icon tables (replaces MS_LIT_PATCHES targets).
    l2e_lit = [
        (0x6F2DA8, 0x6F2CEC, 'l2e_forge_order'),
        (0x6F2B1C, 0x6F2A94, 'l2e_forge_label'),
        (0x6F29AC, 0x6F1D2C, 'l2e_forge_label'),
        (0x5933F8, 0x5930B8, 'l2e_shop_icons'),
        (0x560C6C, 0x560C60, 'l2e_icon_a'),
        (0x560CA0, 0x560C94, 'l2e_icon_a'),
        (0x6EB9E4, 0x6EB714, 'l2e_icon_b'),
        (0x6F89F0, 0x6F875C, 'l2e_icon_c'),
        (0x6FE434, 0x6FE3D4, 'l2e_icon_c'),
        (0x7014E4, 0x7005FC, 'l2e_icon_c'),
        (0x701810, 0x701798, 'l2e_icon_c'),
        (0x702D80, 0x7029E4, 'l2e_icon_c'),
        (0x70B3E0, 0x70AED8, 'l2e_icon_c'),
    ]
    l2e_native = {
        'l2e_forge_order': build.MS_TABLES['ms_forge_order'],
        'l2e_forge_label': build.MS_TABLES['ms_forge_label'],
        'l2e_shop_icons': build.MS_TABLES['ms_shop_icons'],
        'l2e_icon_a': 0x162e7dc,
        'l2e_icon_b': 0x164ff08,
        'l2e_icon_c': 0x165000c,
    }
    out = []
    for lit, use, name in l2e_lit:
        old = struct.unpack_from('<I', img, lit)[0]
        delta = (use + 8 + old - l2e_native[name]) & 0xffffffff
        if delta > 0x10:
            raise RuntimeError(f'Unexpected original table reference at {lit:x} ({name})')
        out.append((lit, use, name, delta, old))
    # L2-E-A END
    # L2-LIVE2 BEGIN: 37-entry forge list-header table literal relocation (0x58c3e4).
    hdr_lit, hdr_use, hdr_native = 0x58c3e4, 0x58b9bc, 0x16306e0
    hdr_old = struct.unpack_from('<I', img, hdr_lit)[0]
    if hdr_old != 0x010a4d1c or ((hdr_use + 8 + hdr_old) & 0xffffffff) != hdr_native:
        raise RuntimeError(f'Unexpected original header table literal at {hdr_lit:x}')
    out.append((hdr_lit, hdr_use, 'l2_live2_header_table', 0, hdr_old))
    # L2-LIVE2 END
    return out


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--target', choices=('recomp', 'ryujinx'), default='recomp')
    parser.add_argument('--freeze-diagnostics', action='store_true',
                        help='Separate Recomp-only logging build; leaves the release output unchanged')
    parser.add_argument('--tonfa-smoke-test', action='store_true',
                        help='Separate Recomp-only Tonfa smoke-test build carrying the 13 Tonfa ARCs; leaves the MS release output unchanged')
    parser.add_argument('--tonfa-combat-test', action='store_true',
                        help='Separate Recomp-only Tonfa ground combat bring-up build (WP_TF_COMBAT_TEST); excludes --tonfa-smoke-test')
    parser.add_argument('--tonfa-ryuki-observe', action='store_true',
                        help='Internal solo Ryuki observation; native burst delivery remains OFF')
    parser.add_argument('--tonfa-ryuki-delivery', action='store_true',
                        help='Internal W30/W31: observe + delivery prototype (not a player build)')
    parser.add_argument('--tonfa-ryuki-delivery-test-ready', action='store_true',
                        help='Delivery + TEST_READY bucket priming on first contact (Recomp test only)')
    parser.add_argument('--tonfa-model-root', default=None,
                        help='Offline catalog closure root (arc/ and model-map.json); does not enable exposure')
    parser.add_argument('--tonfa-arc-root', default=None,
                        help='Directory containing nativeNX/arc/... Tonfa ARCs for --tonfa-smoke-test / --tonfa-combat-test (defaults to T/gen/tonfa/arc)')
    # L2-C1 BEGIN: explicit offline schema build, no exposure flag.
    parser.add_argument('--tonfa-catalog-offline', action='store_true',
                        help='Offline catalog schema; all final families remain unready')
    # L2-C1 END
    # L2-H BEGIN: no TEST readiness or free-resource affordance in either cohort.
    parser.add_argument('--tonfa-catalog-cohort',choices=('schema','first','full'),default='schema',
                        help='Explicit catalog exposure: first families1..6 or full124; schema stays OFF')
    # L2-H END
    # L2-REL BEGIN: full release build mode (separate output folder release/Magnet-Spike).
    parser.add_argument('--release', action='store_true',
                        help='Full Magnet Spike + Tonfa release build (124 families, production Ryuki, no dev logs)')
    # L2-REL END
    parser.add_argument('--forge', action='store_true',
                        help='The module as a Forge plugin (romfs/nativeNX/plugins) in place of exefs/subsdk1; '
                             'its own output folder (forge_codegen.py)')
    args = parser.parse_args(argv)
    out, defines = target_settings(args.target)
    modes = (
        args.freeze_diagnostics,
        args.tonfa_smoke_test,
        args.tonfa_combat_test,
        args.tonfa_ryuki_observe,
        args.tonfa_ryuki_delivery,
        args.tonfa_ryuki_delivery_test_ready,
    )
    if sum(bool(x) for x in modes) > 1:
        raise ValueError('Recomp special builds are mutually exclusive')
    # L2-REL BEGIN: full release inherits cohort-full feature set without test/dev logs.
    if args.release:
        if args.target != 'recomp' or any(modes) or args.tonfa_catalog_offline or args.tonfa_catalog_cohort != 'schema':
            raise ValueError('Release mode is a separate Recomp build')
        args.tonfa_catalog_cohort = 'full'
    # L2-REL END
    # L2-H BEGIN: reuse the parent's combat profile, including its source choices.
    if args.tonfa_catalog_cohort!='schema':
        if args.target!='recomp' or any(modes):raise ValueError('Cohort is a separate Recomp mode')
        args.tonfa_combat_test=True
        args.tonfa_catalog_offline=True
    # L2-H END
    if args.freeze_diagnostics:
        if args.target != 'recomp':
            raise ValueError('Freeze diagnostics target the public Recomp build only')
        out = OUT / 'freeze-diagnostics'
        defines.append('MS_FREEZE_DIAGNOSTICS')
    if args.tonfa_smoke_test:
        if args.target != 'recomp':
            raise ValueError('Tonfa smoke test targets the Recomp build only')
        out = OUT / 'tonfa-smoke-test'
        defines.append('WP_TF_SMOKE_TEST')
    if args.tonfa_combat_test:
        if args.target != 'recomp':
            raise ValueError('Tonfa combat test targets the Recomp build only')
        out = OUT / 'tonfa-combat-test'
        defines.extend(['WP_TF_COMBAT_TEST', 'WP_TF_RYUKI_DELIVERY', 'WP_TF_RYUKI_PRODUCTION'])
    if args.tonfa_ryuki_observe:
        if args.target != 'recomp':
            raise ValueError('Ryuki observation is Recomp-only')
        out = OUT / 'tonfa-ryuki-observe'
        defines.extend(['WP_TF_COMBAT_TEST', 'WP_TF_RYUKI_OBSERVE'])
    if args.tonfa_ryuki_delivery:
        if args.target != 'recomp':
            raise ValueError('Ryuki delivery prototype is Recomp-only')
        out = OUT / 'tonfa-ryuki-delivery'
        defines.extend(['WP_TF_COMBAT_TEST', 'WP_TF_RYUKI_OBSERVE', 'WP_TF_RYUKI_DELIVERY'])
    if args.tonfa_ryuki_delivery_test_ready:
        if args.target != 'recomp':
            raise ValueError('Ryuki delivery test-ready is Recomp-only')
        out = OUT / 'tonfa-ryuki-delivery-test-ready'
        defines.extend(
            ['WP_TF_COMBAT_TEST', 'WP_TF_RYUKI_OBSERVE', 'WP_TF_RYUKI_DELIVERY', 'WP_TF_RYUKI_TEST_READY']
        )
    # L2-C1 BEGIN: no tables or new code in existing shipping modes.
    if args.tonfa_catalog_offline:
        if args.target != 'recomp' or any(modes):
            raise ValueError('Catalog offline mode is a separate Recomp-only schema build')
        out = OUT / 'tonfa-catalog-offline'
        defines.append('WP_TF_CATALOG')
    # L2-C1 END
    # L2-H BEGIN: cohort identity only; combat defines come from the parent above.
    if args.tonfa_catalog_cohort!='schema':
        out=OUT/('tonfa-catalog-'+args.tonfa_catalog_cohort)
        defines.append('WP_TF_H_COHORT='+('1' if args.tonfa_catalog_cohort=='first' else '2'))
    # L2-H END
    # L2-REL BEGIN: separate output folder and WP_TF_RELEASE dev-log suppression.
    if args.release:
        out = OUT / 'release'
        defines.append('WP_TF_RELEASE')
    # L2-REL END
    if args.forge:
        if args.target != 'recomp':
            raise ValueError('The Forge plugin output is built from the Recomp target')
        out = out.with_name(out.name + '-forge') if out != OUT else OUT / 'forge'
    audit()
    if not (MS / 'gen/ms_data.inc').is_file():
        raise RuntimeError('Run build_assets.py --native-reticle first')
    hud = [MS / 'gen/ms_hud.inc', *(MS / 'romfs/nativeNX/mhgu_de' / n for n in ('ms_hud.gui', 'ms_hud.tex'))]
    stale_hud = MS / 'romfs/nativeNX/mhgu_de/ms_hud00.tex'
    if not all(p.is_file() for p in hud) or stale_hud.exists():
        from rebuild_hud import main as rebuild_hud_main
        rebuild_hud_main()
    if not all(p.is_file() for p in hud):
        raise RuntimeError('Run rebuild_hud.py (or build_assets.py): the Magnet Spike HUD is missing')
    cmd_status_path = HERE / 'command-build.json'
    cmd_fmt = json.loads(cmd_status_path.read_text(encoding='utf-8')).get('format', '') if cmd_status_path.is_file() else ''
    if 'beta.7' not in cmd_fmt:
        from rebuild_commands import main as rebuild_commands_main
        rebuild_commands_main()
    sound_status = json.loads((HERE / 'sound-build.json').read_text(encoding='utf-8'))
    if sound_status.get('player_arc_sha256') != sha(MS / 'romfs/nativeNX/arc/player/quest/w05.arc'):
        raise RuntimeError('Run build_sounds.py after the asset build; sound resources are missing or stale')
    out.mkdir(parents=True, exist_ok=True)
    from build_hitstats import generate
    generate()
    from build_cancel_windows import generate as generate_windows
    generate_windows()
    from build_smithy_tree import generate as generate_tree
    tree = generate_tree()
    from build_balance import generate as generate_balance
    balance = generate_balance()
    os.environ['GOG_DEFINES'] = ' '.join(defines)
    os.environ['GU_CODE'] = str(HERE / 'work/gu_main')
    os.environ['GU_EXEFS'] = str(ROOT / 'MHGURecomp.0.14.0/Windows-MHGURecomp/data/exefs')
    sys.path.insert(0, str(CONVERTER / 'tools'))
    spec = importlib.util.spec_from_file_location('upstream_module_build', UPMOD / 'build.py')
    build = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(build)
    img = (HERE / 'work/gu_main/mem.bin').read_bytes()
    hooks = [(name, site) for name, site in build.HOOKS
             if name.startswith('ms_') and name != 'ms_scope']
    hooks.append(('ms_local_text', 0xb83c48))
    hooks.append(('ms_local_file_id', 0x152960))
    hooks.append(('ms_local_hit_sound', 0x1802cc))
    hooks.extend([('ms_local_pin_ai',0xa5c40),('ms_local_pin_action',0x76154),('ms_local_pin_update',0xadb3c)])
    hooks.append(('ms_local_world_shape',0x169828))
    hooks.append(('ms_local_cancel_range',0x281388))
    hooks.append(('ms_tree_model_file',0x286ac0))
    hooks.append(('ms_tree_forge_count',0x162e0c))
    hooks.append(('ms_local_icon_tex',0xb518a0))
    # W11b: audited equipment icon producers, reserved before implementation.
    hooks.extend([('tf_icon_type', 5639268), ('tf_icon_box', 7256080), ('tf_icon_forge', 7309416), ('tf_icon_equipped', 7332832), ('tf_icon_upgrade', 7341588), ('tf_icon_upgrade_alt', 7346080), ('tf_icon_detail', 7350764)])

    if args.target == 'recomp':
        # L1-B BEGIN: ten reserved type25 native classification gates.
        hooks.extend([('L1_B_SLOT_HELPER',0xdae68),('L1_B_CLASS_HELPER',0xdaea4),('L1_B_SLOT_INLINE',0xdb604),('L1_B_FREE_SLOTS_INLINE',0xdb6ac),('L1_B_WEAPON_ENTRY',0xdaee8),('L1_B_WEAPON_SCALAR',0xdaf04),('L1_B_BASE_WRAPPER',0x13f03c),('L1_B_APPEARANCE_WRAPPER',0x13f060),('L1_B_BOX_CLASS',0x145b58),('L1_B_BM_SELECTOR',0x26ee78)])
        # L1-B END
        # L2-C2 BEGIN: six accepted native stat entries, D74 neutral innates.
        hooks.extend([('L2_C2_COLOR',0xdb3e0),('L2_C2_RAW',0xdb7e0),
                      ('L2_C2_AFFINITY',0xdb88c),('L2_C2_SHARPNESS',0xdb900),
                      ('L2_C2_ELEMENT_TYPES',0xdb984),('L2_C2_ELEMENT_VALUES',0xdba5c)])
        # L2-C2 END
        # L2-G1 BEGIN: gen33 amendment; no listed/save-store hooks.
        hooks.extend([('L2_G1_QUEST_COUNTER',0x5271c4),
                      ('L2_G1_RECEIVE_HUNTER',0x202894),('L2_G1_RECEIVE_PROWLER',0x2036d0),
                      ('L2_G1_FORGE_TRANSACTION',0x6faff0),('L2_G1_UPGRADE_TRANSACTION',0x70301c),
                      ('L2_G1_SELL_TRANSACTION',0x143390),('L2_G1_FORGE_EQUIP_GATE',0x6fbf64),
                      ('L2_G1_UPGRADE_MILESTONE',0x7033b4)])
        # L2-G1 END
        # L2-H BEGIN: two accepted entry guards; all other routes tail-original.
        hooks.extend([('L2_H_EQUIP_DIRECT_ENTRY',0x26e964),('L2_H_EQUIP_BOX_INDEX',0x26eaa8)])
        # L2-H END
        # L2-D BEGIN: list entry +0xd0 level store for weapon type 25 (accepted gen30).
        hooks.append(('L2_D_LIST_LEVEL_TYPE25',0x6f95ec))
        # L2-D END
        # L2-E-A BEGIN: sixteenth forge category ordinal map.
        hooks.append(('L2_E_CATEGORY_LITERAL', 0x6f2cec))
        # L2-E-A END
        # L2-LIVE2 BEGIN: model sync, smithy preview, forge header, and box sort.
        hooks.extend([
            ('L2_LIVE2_MODEL_SYNC_TYPE25', 0x2874cc),
            ('L2_LIVE2_PREVIEW_MODE_TYPE25', 0x4add38),
            ('L2_LIVE2_PREVIEW_XFORM_TYPE25', 0x4adc54),
            ('L2_LIVE2_PREVIEW_PART1_TYPE25', 0x4adc9c),
            ('L2_LIVE2_PREVIEW_CAM_TYPE25', 0x4adf5c),
            ('L2_LIVE2_FORGE_HEADER_TYPE25', 0x6f8678),
            ('L2_LIVE2_BOX_SORT_TYPE25', 0x1422ec),
        ])
        # L2-LIVE2 END
        # L2-UI1 BEGIN: Tonfa equipment info panel stats/sharpness/defense (D97/D110/D111).
        hooks.extend([
            ('UI1_PANEL_PAGE_COUNT', 0x57edac),
            ('UI1_PANEL_PAGE_BUILD', 0x57ee34),
            ('UI1_PAGE5_TYPE_LABEL', 0x58000c),
            ('UI1_HEADER_LEVEL_BADGE', 0x585888),
            ('UI1_WEAPON_DEFENSE', 0xdbe74),
        ])
        # L2-UI1 END
        hooks.append(('ms_local_quick_message',0x65f920))
        hooks.append(('ms_local_attack_live',0x169328))
        # W7a accepted raw dispatcher; one kind-agnostic native site.
        hooks.append(('tf_raw_dispatch',0x169548))
        # W26 S3c: Tonfa EX-evade contact observer midpoint (reserved in W26/reservations.json).
        hooks.append(('tf_evade_contact',0x16b3c8))
        # W22c: gen23 reservation-check.json, full-frame guard midpoints.
        hooks.extend([('tf_guard_stamina',0x2f2d54),('tf_guard_angle',0x2f2d84),
                      ('tf_guard_response',0x2f0790)])
    hooks.extend([('tf_request',0x27b34c),('tf_arc_path',0x15339c),
                  ('tf_weapon_motion',0x286c2c),('tf_art_motion',0x286e28),
                  ('tf_pwl_file',0x287024),('tf_part_type',0x277830)])
    # W3r BEGIN: Tonfa-only cWeapon::syncMotion (0x308b3c) and same-class
    # village/preview swap rebuild gate (0x286274).
    hooks.append(('tf_weapon_sync',0x308b3c))
    hooks.append(('tf_lobby_swap',0x286274))
    # W3r END
    # W12 BEGIN: exact Frontier sharpness; no native kireajiData allocation.
    hooks.append(('tf_equipment_kire_slash',0xf4724))
    # W12 END
    # W8 BEGIN: monster lifetime hook; accepted separately per generation.
    hooks.append(('tf_enemy_destroy',0x6ed40))
    hooks.extend([('tf_head_other',0x172028),('tf_head_kind2',0x173878),
                  ('tf_head_player',0x174730),('tf_head_kind4',0x17583c),
                  ('tf_head_nonhunter',0x177d0c),('tf_teammate_launch',0x1760b4)])
    # 97ddc is reserved only; never emitted before its whole-path gate passes.
    # W8 END
    lits = literal_patches(build, img)
    if args.forge:
        build.main_ref = forge_codegen.main_ref
        hook_codegen.FORGE_ORIGINAL, hook_codegen.FORGE_INLINE, forge_anchored = forge_codegen.classify(
            build, img, hooks, hook_codegen.FORGE_WHOLE)
    trampolines = []
    for name, site in hooks:
        if build.plugin_checked(site,8):
            raise RuntimeError(f'Protected plugin hook {name}')
        if build.branch_into(img, site) is not None:
            raise RuntimeError(f'Branch targets the displaced word of {name}')
        callback = name + '_c' if name == 'ms_factory' else 'wp_' + name + '_c'
        trampolines.append(hook_codegen.trampoline(build, img, name, site, args.target, callback=callback))
    (out / 'hooks.inc').write_text('\n'.join(trampolines), encoding='utf-8')
    (out / 'layout.inc').write_text(f'    .equ MAIN_GAP, 0x{build.MAIN_GAP:x}\n', encoding='utf-8')
    includes = ['-I', str(out), '-I', str(OUT), '-I', str(UPMOD),
                '-I', str(MS / 'module'), '-I', str(MS / 'gen')]
    flags = build.CFLAGS + ['-D' + name for name in defines] + includes
    if args.forge:
        flags += [f'-DFORGE_MAIN_MARK=0x{forge_codegen.MAIN_MARK:x}', f'-DFORGE_MAIN_END=0x{forge_codegen.MAIN_IMAGE_END:x}']
    sources = [MOD / 'forge_crt0.S' if args.forge else UPMOD / 'crt0.S', UPMOD / 'util.c', MOD / 'local.c', MOD / 'sound.c', MOD / 'pin.c', MOD / 'hitstats.c', MOD / 'worldhits.c', MOD / 'cancel_windows.c', MOD / 'smithy.c', MOD / 'feedback.c', MOD / 'icon_tex.c', MS / 'module/ms_class.c', MS / 'module/ms_act.c', MS / 'module/ms_hud.c']
    sources.append(MOD / 'wp_core.c')
    sources.append(MOD / 'wp_dispatch.c')
    sources.append(MOD / 'wp_equipment.c')
    # L2-C1 BEGIN: no new hooks; compile schema only when explicitly requested.
    if args.tonfa_catalog_offline:
        sources.append(MOD / 'tf_catalog.c')
    # L2-C1 END
    # L2-E-A BEGIN
    sources.extend([MOD / 'l2e_category.c', MOD / 'l2e_icon_tables.c'])
    # L2-E-A END
    # L2-LIVE2 BEGIN
    sources.append(MOD / 'l2_live2.c')
    # L2-LIVE2 END
    # L2-UI1 BEGIN
    if args.target == 'recomp':
        sources.append(MOD / 'l2_ui1.c')
    # L2-UI1 END
    sources.append(MOD / 'tf_icon.c')
    sources.append(MOD / 'tf_resources.c')
    # L2-F1M: immutable appearance table, shared across modes.
    sources.append(MOD / 'tf_catalog_models.c')
    sources.append(MOD / 'tf_hand.c')
    # W8 BEGIN: independent monster/proc state; no MS engine changes.
    sources.extend([MOD / 'tf_enemy.c', MOD / 'tf_enemy_native.c', MOD / 'tf_procs.c', MOD / 'tf_enemy_observers.c'])
    # W8 END
    if args.target == 'recomp':
        # L1-B BEGIN: no catalog or save/network implementation.
        sources.append(MOD / 'wp_type25.c')
        # L2-H BEGIN: keep final-type equip fail-closed in every Recomp mode.
        sources.append(MOD / 'tf_catalog_exposure.c')
        # L2-H END
        # L2-C2 BEGIN: native/MS/alias fallthrough, catalog-only type25 data.
        sources.append(MOD / 'wp_type25_stats.c')
        # L2-G1 BEGIN: validated transaction backend; family exposure stays unchanged.
        sources.extend(MOD / n for n in ('tf_catalog_guard.c','tf_catalog_transaction.c'))
        # L2-G1 END
        # L2-C2 END
        # L2-D BEGIN: smithy list level hook callback.
        sources.append(MOD / 'ms_forge_list_level.c')
        # L2-D END
        # L1-B END
        # W6 continuation: separate source-common controllers; no new hooks.
        sources.extend(MOD / n for n in ('tf_data.c', 'tf_act.c', 'tf_commands.c', 'tf_clock.c', 'tf_native.c',
                                        'tf_common.c', 'tf_direction.c', 'tf_reaction.c', 'tf_reaction_native.c', 'tf_common_native.c'))
        sources.extend(MOD / n for n in ('tf_gauges.c','tf_hits.c','tf_skills.c','tf_charge.c','tf_raw.c','tf_mechanics.c','tf_shapes.c'))
        sources.extend(MOD / n for n in ('tf_air.c','tf_evade.c','tf_guard.c','tf_guard_controller.c','tf_guard_native.c','tf_physics.c','tf_combat.c'))
        sources.extend(MOD / n for n in ('tf_hud.c','tf_hud_plan.c'))
        if args.tonfa_combat_test or args.tonfa_ryuki_observe or args.tonfa_ryuki_delivery or args.tonfa_ryuki_delivery_test_ready:
            sources.append(MOD / 'tf_fx_sound.c')
    ryuki_core = (
        args.tonfa_combat_test
        or args.tonfa_ryuki_observe
        or args.tonfa_ryuki_delivery
        or args.tonfa_ryuki_delivery_test_ready
    )
    ryuki_delivery = (
        args.tonfa_combat_test
        or args.tonfa_ryuki_delivery
        or args.tonfa_ryuki_delivery_test_ready
    )
    if ryuki_core:
        sources.append(MOD / 'tf_ryuki_observe.c')
    if ryuki_delivery:
        sources.append(MOD / 'tf_ryuki_delivery.c')
        sources.append(MOD / 'tf_kaihou_delivery.c')
    if args.forge:
        # MHGU Recomp interprets a function once a Forge hook sits inside it: the entry hooks that jump back to
        # site + 8, the forge transaction's UI helper (0x6fb000, hook_codegen) and every literal's user need one.
        places = [(name, site, True) for name, site in forge_anchored]
        places.append(('L2_G1_FORGE_TRANSACTION helper', dict(hooks)['L2_G1_FORGE_TRANSACTION'], True))
        places += [(f'literal {lit:x}', use, False) for lit, use, _, _, _ in lits]
        anchors = forge_codegen.find_anchors(build, img, places, hooks)
        (out / 'forge_tables.S').write_text(forge_codegen.tables_asm(
            build, img, hooks, hook_codegen.FORGE_ORIGINAL, lits, anchors), encoding='utf-8')
        sources += [MOD / 'forge_plugin.c', out / 'forge_tables.S']
    objects = []
    for source in sources:
        obj = out / (source.name + '.o')
        run('clang', *flags, '-c', source, '-o', obj)
        objects.append(obj)
    elf = out / 'magnet-spike.elf'
    win_source, win_obj = out / 'hookwin.S', out / 'hookwin.o'

    def link(entries, windows):
        win_source.write_text(build.hookwin_asm(entries, windows), encoding='utf-8')
        run('clang', *flags, '-c', win_source, '-o', win_obj)
        run('ld.lld', '-m', 'armelf_linux_eabi', '-shared', '-T', UPMOD / 'link.ld', '--hash-style=sysv', '-z', 'norelro',
            '-z', 'max-page-size=0x1000', '-init=module_init', '--no-undefined', '-o', elf, *objects, win_obj)
        return symbols(elf.read_bytes())

    def link_plugin():
        """Forge plugin: no hook entry window and no DT_INIT (forge_plugin.c forge_onInit runs module_init)"""
        run('ld.lld', '-m', 'armelf_linux_eabi', '-shared', '-T', MOD / 'forge_link.ld', '--hash-style=sysv', '-z', 'norelro',
            '-z', 'max-page-size=0x1000', '-o', elf, *objects)
        undefined = {line.split()[-1] for line in run('llvm-nm', '-u', elf).splitlines() if line.strip()}
        if not undefined <= forge_codegen.IMPORTS:
            raise RuntimeError(f'Imports Forge does not provide: {sorted(undefined - forge_codegen.IMPORTS)}')
        exported = {line.split()[-1] for line in run('llvm-nm', '-D', '--defined-only', elf).splitlines() if line.strip()}
        if not {'forge_onLoad', 'forge_onInit'} <= exported:
            raise RuntimeError('forge_onLoad / forge_onInit are not exported')
        return symbols(elf.read_bytes())

    windows = 1
    while not args.forge:
        syms = link([], windows)
        win = syms['__hookwin']
        entries, used = [], set()
        for name, site in hooks:
            offset = (site + 8 - build.MAIN_GAP - win) % build.HOOKWIN_SPAN
            while offset in used:
                offset += build.HOOKWIN_SPAN
            used.add(offset)
            entries.append((offset, name, site))
        if max(e[0] for e in entries) < windows * build.HOOKWIN_SPAN:
            break
        windows += 1
    if args.forge:
        final, entries = link_plugin(), []
    else:
        final = link([(off, name) for off, name, _ in entries], windows)
        for name in ['__hookwin', *[n + '_tramp' for n, _ in hooks]]:
            if syms[name] != final[name]:
                raise RuntimeError('Hook layout moved during final link')
    # L2-REL BEGIN: release uses player-facing Magnet-Spike mod folder.
    moddir = out / ('Magnet-Spike' if args.release else 'magnet-spike-experimental')
    # L2-REL END
    (moddir / 'exefs').mkdir(parents=True, exist_ok=True)
    if args.forge:
        (moddir / 'romfs/nativeNX/plugins').mkdir(parents=True, exist_ok=True)
        (moddir / 'romfs/nativeNX/plugins' / forge_codegen.NRO_NAME).write_bytes(forge_codegen.elf2nro(elf.read_bytes()))
    else:
        (moddir / 'exefs/subsdk1').write_bytes(build.nso.elf2nso(elf.read_bytes()))
    records, touched = [], set()

    def record(site, data):
        if build.plugin_checked(site,len(data)):
            raise RuntimeError(f'Protected plugin entry at {site:x}')
        if touched.intersection(range(site, site + len(data))):
            raise RuntimeError(f'Overlapping patch at {site:x}')
        touched.update(range(site, site + len(data)))
        records.append(struct.pack('>IH', site + 0x100, len(data)) + data)

    for offset, name, site in entries:
        delta = build.MAIN_GAP + win + offset - (site + 8)
        if delta % build.HOOKWIN_SPAN or not 0 < delta // build.HOOKWIN_SPAN < 256:
            raise RuntimeError(f'Unencodable hook {name}')
        record(site, struct.pack('<I', 0xe28ff700 | delta // build.HOOKWIN_SPAN))
    # The literals that address the module's tables (literal_patches): relocated here for subsdk1. The Forge plugin
    # writes them itself (module/forge_plugin.c), as its base is only known at run time.
    for lit, use, name, delta, old in lits:
        if name not in final:
            raise RuntimeError(f'Missing table symbol {name}')
        if not args.forge:
            record(lit, struct.pack('<I', (build.MAIN_GAP + final[name] + delta - (use + 8)) & 0xffffffff))
    # Weapon icon cells are painted dynamically into HD_cmn_icon_GSM_NOMIP by
    # ms_local_icon_tex (icon_tex.c) for all languages and resolutions.
    for site, old, new in build.ms_patches(img):
        if struct.unpack_from('<I', img, site)[0] != old:
            raise RuntimeError(f'Unexpected original instruction at {site:x}')
        # L2-E-A BEGIN: sixteen weapon forge categories (MS patch stops at 15).
        if site == 0x1650080:
            new = 0x05090010
        # L2-E-A END
        record(site, struct.pack('<I', new))
    # cEquipBoxData's sharpness-level getter (0xdb900) accepts only the native
    # melee equipment types. Type 12 otherwise returns zero before reading its
    # level row, capping every Magnet Spike at 150 points in hunter stat 0xe.
    # Add only bit 12, as the existing element getters do for the same new type.
    sharpness_site = 0xdb91c
    old = struct.unpack_from('<I', img, sharpness_site)[0]
    if old != 0xe30c2780:
        raise RuntimeError('Unexpected sharpness equipment-type mask')
    record(sharpness_site, struct.pack('<I', build.movw_imm(old, 0xd780)))
    if 'WP_TF_RESOURCES' in defines:
        # W14b/C: 0x289a00 slot-8 weapon-load gate tests bit (class-1) of
        # movw r2,#0x3745 at 0x289a40. Add bit 4 (class 5) so Tonfa part 1
        # loads; Magnet Spike never allocates hunter+0x23a4 (0x28850c) and
        # exits early at 0x289a64.
        slot8_site = 0x289a40
        old = struct.unpack_from('<I', img, slot8_site)[0]
        if old != 0xe3032745:
            raise RuntimeError('Unexpected slot-8 weapon-class mask')
        record(slot8_site, struct.pack('<I', build.movw_imm(old, 0x3755)))
        # W14b/C: 0x4ad8cc equip/smithy preview part-1 visibility gate tests
        # bit (eq_type-8) of movw r1,#0x2745 at 0x4adcb0. Add bit 4 (type 12)
        # so Tonfa part 1 is shown in weapon preview; Magnet Spike exits early
        # on NULL part 1 at 0x4adc94.
        preview_p1_site = 0x4adcb0
        old = struct.unpack_from('<I', img, preview_p1_site)[0]
        if old != 0xe3021745:
            raise RuntimeError('Unexpected preview part-1 equipment-type mask')
        record(preview_p1_site, struct.pack('<I', build.movw_imm(old, 0x2755)))
    (moddir / 'exefs' / (build.MAIN_BUILD_ID + '.ips')).write_bytes(b'IPS32' + b''.join(records) + b'EEOF')
    (moddir / 'romfs/nativeNX/mhgu_de/ms_hud00.tex').unlink(missing_ok=True)
    shutil.copytree(MS / 'romfs', moddir / 'romfs', dirs_exist_ok=True)
    if 'WP_TF_ENGINE' in defines:
        hud_src = HERE / 'tonfa_hud'
        hud_dst = moddir / 'romfs/nativeNX/mhgu_de'
        hud_dst.mkdir(parents=True, exist_ok=True)
        for name in ('tf_hud.gui','tf_hud.tex','tf_timer.tex','tf_glow.tex'):
            shutil.copyfile(hud_src / name, hud_dst / name)
    if args.tonfa_ryuki_observe:
        status_observe = True
    tonfa_arcs = {}
    if args.tonfa_smoke_test or args.tonfa_combat_test or args.tonfa_ryuki_observe or args.tonfa_ryuki_delivery or args.tonfa_ryuki_delivery_test_ready:
        mode_flag = '--tonfa-combat-test' if args.tonfa_combat_test else '--tonfa-smoke-test'
        arc_root = Path(args.tonfa_arc_root) if args.tonfa_arc_root else (HERE.parent.parent.parent / 'gen/tonfa/arc')
        if not arc_root.is_dir():
            raise RuntimeError(f'Missing Tonfa ARC root for {mode_flag}: {arc_root}')
        found = sorted(p for p in arc_root.rglob('*.arc') if p.is_file())
        if len(found) != 13:
            raise RuntimeError(f'Expected 13 Tonfa ARCs under {arc_root}, found {len(found)}')
        for src_arc in found:
            rel = src_arc.relative_to(arc_root)
            if (MS / 'romfs' / rel).exists():
                raise RuntimeError(f'Tonfa ARC collides with Magnet Spike RomFS file: {rel.as_posix()}')
            dst_arc = moddir / 'romfs' / rel
            dst_arc.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(src_arc, dst_arc)
            tonfa_arcs[rel.as_posix()] = sha(dst_arc)
    # L2-F1M BEGIN: catalog-offline closure only; exposure is still OFF.
    if args.tonfa_catalog_offline:
        f1m_root = Path(args.tonfa_model_root) if args.tonfa_model_root else (HERE.parent.parent.parent / 'gen/tonfa/catalog_models')
        shared_root = Path(args.tonfa_arc_root) if args.tonfa_arc_root else (HERE.parent.parent.parent / 'gen/tonfa/arc')
        mapping = json.loads((f1m_root / 'model-map.json').read_text(encoding='utf-8'))
        enabled = {f'nativeNX/arc/weapon/tf01/{r["appearance_ordinal"]:03d}.arc': r['arc_sha256'] for r in mapping['rows'] if r['enabled']}
        model_files = {p.relative_to(f1m_root / 'arc').as_posix(): p for p in (f1m_root / 'arc').rglob('*.arc')}
        if set(model_files) != set(enabled) or any(sha(model_files[r]) != h for r,h in enabled.items()):
            raise RuntimeError('F1M enabled model closure/hash mismatch')
        shared = [p for p in shared_root.rglob('*.arc') if p.relative_to(shared_root).as_posix() != 'nativeNX/arc/weapon/tf01/001.arc']
        if len(shared) != 12:
            raise RuntimeError('F1M requires exactly the original12 shared ARCs')
        for rel,arc in list(model_files.items()) + [(p.relative_to(shared_root).as_posix(),p) for p in shared]:
            if (MS / 'romfs' / rel).exists():raise RuntimeError('F1M model collides with MS RomFS: '+rel)
            dest=moddir / 'romfs' / rel;dest.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(arc,dest);tonfa_arcs[rel]=sha(dest)
        if len(tonfa_arcs)!=136:raise RuntimeError('F1M expected124 models+12 shared ARCs')
    # L2-F1M END
    (out / 'symbols.json').write_text(json.dumps(final, indent=2) + '\n', encoding='utf-8')
    status_doc = {
        'status': 'experimental build; gameplay verification is recorded separately', 'hooks': len(hooks),
        'target': args.target, 'defines': defines,
        'module_sha256': sha(moddir / 'exefs/subsdk1'),
        'ips_sha256': sha(moddir / 'exefs' / (build.MAIN_BUILD_ID + '.ips')),
        'patch_records': len(records), 'weapon_count': tree['counts']['base']-1,
        'smithy_tree': True, 'balance_revision': balance['policy']['revision'],
        'sharpness_revision': 'sharpness-1',
        'balance_policy_sha256':balance['policy_sha256'],
        'full_port_complete': False}
    if args.tonfa_smoke_test:
        status_doc['tonfa_smoke_test'] = True
        status_doc['tonfa_arc_count'] = len(tonfa_arcs)
        status_doc['tonfa_arcs'] = tonfa_arcs
    if args.tonfa_combat_test:
        status_doc.update(
            tonfa_combat_test=True,
            tonfa_ryuki_production=True,
            native_ryuki_delivery='production',
            tonfa_arc_count=len(tonfa_arcs),
            tonfa_arcs=tonfa_arcs,
        )
    if args.tonfa_ryuki_observe:
        status_doc.update(tonfa_ryuki_observe=True, native_ryuki_delivery=False, tonfa_arc_count=len(tonfa_arcs), tonfa_arcs=tonfa_arcs)
    if args.tonfa_ryuki_delivery:
        status_doc.update(tonfa_ryuki_delivery=True, tonfa_ryuki_observe=True, native_ryuki_delivery='prototype', tonfa_arc_count=len(tonfa_arcs), tonfa_arcs=tonfa_arcs)
    if args.tonfa_ryuki_delivery_test_ready:
        status_doc.update(tonfa_ryuki_delivery_test_ready=True, tonfa_ryuki_delivery=True, tonfa_ryuki_observe=True, native_ryuki_delivery='prototype-test-ready', tonfa_arc_count=len(tonfa_arcs), tonfa_arcs=tonfa_arcs)
    if args.tonfa_catalog_offline:
        status_doc.update(tonfa_catalog_offline=True, catalog_exposure=False, tonfa_arc_count=len(tonfa_arcs), tonfa_arcs=tonfa_arcs)
    # L2-H BEGIN: visible build identity; no data/price or TEST flag ambiguity.
    if args.tonfa_catalog_cohort!='schema':
        status_doc.update(catalog_exposure=True,tonfa_catalog_cohort=args.tonfa_catalog_cohort,
                          tonfa_enabled_family_count=6 if args.tonfa_catalog_cohort=='first' else 124)
    # L2-H END
    # L2-REL BEGIN: explicit release build metadata.
    if args.release:
        status_doc.update(release_build=True, mod_folder='Magnet-Spike',
                          status='Magnet Spike + Tonfa release build (offline + orchestrator live verified)')
    # L2-REL END
    (out / 'module-status.json').write_text(json.dumps(status_doc, indent=2) + '\n', encoding='utf-8')
    print(f'Built experimental {args.target} smithy-tree module: {len(hooks)} hooks, {len(records)} verified patch sites.')


if __name__ == '__main__':
    main()
