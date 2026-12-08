"""Package Magnet Spike v0.1.0-beta.2: the released beta.1 (alpha.5 combined build) with the effect-area fix.

The fix (ms.h ms_post / ms_act.c post_at) makes every effect the weapon posts carry the hunter's CURRENT area, so the
hand piece, the shot, the marker and the other particles are drawn after a scene load. Only the code module (exefs/subsdk1)
changes: the executable patch (.ips) and all 54 RomFS assets are byte-identical to beta.1.

Everything is read from the released beta.1 files and from recorded evidence (runs/, the workspace test results); every
number in the notes comes from that evidence. Writes only under claude-stall-fix/. Refuses to overwrite an existing upload
folder. Nothing is installed, uploaded or published.

usage: package_beta2.py [--dry-run]     (--dry-run assembles and checks everything in beta1-fix/release-build but writes
                                          no upload folder)
"""
import argparse
import hashlib
import importlib.util
import json
import re
import shutil
import sys
import zipfile
from collections import Counter
from pathlib import Path

sys.dont_write_bytecode = True
WORK = Path(__file__).resolve().parent                    # claude-stall-fix/beta1-fix
MINE = WORK.parent                                         # claude-stall-fix
ROOT = MINE.parent
RUNS = MINE / 'runs'
STAGE = WORK / 'release-build'
REPO, READY = STAGE / 'repo', STAGE / 'ready'
BETA1 = ROOT / 'RELEASE UPLOAD - ALPHA 5'                  # the released beta.1 (files were renamed alpha.5 -> beta.1)
BETA1_ZIP = BETA1 / 'Magnet-Spike-v0.1.0-beta.1.zip'
BETA1_SRC_ZIP = BETA1 / 'Magnet-Spike-v0.1.0-beta.1-source.zip'
ORIG, FIXED = WORK / 'payload-orig/Magnet-Spike', WORK / 'payload-fixed/Magnet-Spike'
SRC, SRC_FIXED = WORK / 'src/MHGURecomp-Magnet-Spike-v0.1.0-alpha.5', WORK / 'src-fixed/MHGURecomp-Magnet-Spike-v0.1.0-alpha.5'
UPLOAD = MINE / 'RELEASE UPLOAD - BETA 2'
NOTES_PATH = MINE / 'RELEASE NOTES - BETA 2.md'
VERSION, BASE, REVISION = 'v0.1.0-beta.2', 'v0.1.0-beta.1', 'effect-area-1'
NAME = 'MHGURecomp-Magnet-Spike'
RUNTIME = '286be3af1fe5aee7649bb548c33d550b8d52e97f931eafc9db6d6c030d6571b7'          # official Windows 0.18.0
INSTRUMENTED = 'd8cb5f527abba7ab8a92ba70f8d45fe5d9219b518409bf6d9afbb034c4af7fce'     # development build, held-monster fixture
MS_MODULE = ('porting/third_party/MHGU-Definitive-Edition-209959bcf08f9d54be25b92ba8b6346d70cd57d8/weapons/magnet_spike/module')
DOCS = ('README.md', 'INSTALL.md', 'CONTROLS.md', 'COMPATIBILITY.md', 'RELEASE_NOTES.md', 'LICENSE', 'THIRD_PARTY_NOTICES.md',
        'FEEDBACK_FIXES.md', 'SPRINT_ROLL_FIX.md', 'GUARD_DRAW_FIX.md', 'MOTION_FIXES.md', 'GLAIVE_AIM.md', 'NAME_CHANGES.md',
        'FREEZE_DIAGNOSTICS.md', 'EFFECT_AREA_FIX.md', 'BUILDING.md', 'release-validation.json')   # BUILDING.md: README links to it
# the runs the notes cite (label -> which payload it must be bound to)
RUN_BETA1_ROUNDTRIP, RUN_FIXED_ROUNDTRIP = 'b1-roundtrip-1', 'fx-roundtrip-1'
RUN_BETA1_MARKER, RUN_FIXED_MARKER = 'b1-marker-1', 'fx-marker-1'
RUN_BETA1_MARKER_IMPACT, RUN_FIXED_MARKER_IMPACT = 'b1-marker-impact-1', 'fx-marker-impact-1'
RUN_BETA1_SWEEP, RUN_FIXED_SWEEP = 'b1-all-actions-1', 'fx-all-actions-1'
RUN_BETA1_PINS, RUN_FIXED_PINS = 'b1-pin-finishers-1', 'fx-pin-finishers-1'      # the two long finishers, 13 s window
RUN_ZIP_ROUNDTRIP = 'zip-roundtrip-1'                                                       # the extracted release ZIP
FINAL = WORK / 'final-verification.json'                                                    # the clean rebuild + suite on the final source


def sha(x):
    return hashlib.sha256(x.read_bytes() if isinstance(x, Path) else x).hexdigest()


def files(root):
    return {p.relative_to(root).as_posix(): sha(p) for p in sorted(Path(root).rglob('*')) if p.is_file()}


def read(path):
    return json.loads(Path(path).read_text(encoding='utf-8'))


def lf(text):
    return text.replace('\r\n', '\n')


def git_tree(root):
    entries = []
    for p in root.iterdir():
        if p.is_dir():
            mode, ident, key = '40000', git_tree(p), p.name + '/'
        else:
            b = lf(p.read_text(encoding='utf-8')).encode('utf-8')
            mode, ident, key = '100644', hashlib.sha1(b'blob ' + str(len(b)).encode() + b'\0' + b).digest(), p.name
        entries.append((key.encode('utf-8'), mode.encode() + b' ' + p.name.encode('utf-8') + b'\0' + ident))
    b = b''.join(x[1] for x in sorted(entries))
    return hashlib.sha1(b'tree ' + str(len(b)).encode() + b'\0' + b).digest()


def make_zip(path, entries):
    with zipfile.ZipFile(path, 'x', compression=zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name, p in sorted(entries):
            i = zipfile.ZipInfo(name, date_time=(2026, 11, 24, 0, 0, 0))
            i.compress_type = zipfile.ZIP_DEFLATED
            i.external_attr = 0o100644 << 16
            z.writestr(i, p.read_bytes())


def code_files(h):
    """the executable payload: ExeFS + RomFS (the docs differ between the tested folder and the release)"""
    return {k.removeprefix('Magnet-Spike/'): v for k, v in h.items() if k.removeprefix('Magnet-Spike/').startswith(('exefs/', 'romfs/'))}


# ---------------------------------------------------------------------------------------------------- evidence

def run_report(label, instrumented=False):
    r = read(RUNS / label / 'feedback-native.json')
    assert r['exit_code'] == 0 and not r['failure'] and not r['fatal'] and r['muted'], label
    assert r['source_saves_unchanged'] and r['tested_payload_unchanged'], label
    assert r['runtime_sha256'] == (INSTRUMENTED if instrumented else RUNTIME), label
    return r


def bound(label, expected, instrumented=False):
    r = run_report(label, instrumented)
    assert code_files(r['payload_files']) == expected, f'{label}: run is not bound to the expected payload'
    return r


def roundtrip(label, expected):
    r = bound(label, expected)
    stops = {s['stop']: s for s in r['stops']}
    assert list(stops) == ['camp-1', 'area1', 'camp-2'], list(stops)
    rows = []
    for name, s in stops.items():
        b, a = s['areas_before'], s['areas_after']
        assert b['hunter_0x1054'] == b['global_area_0x49'] == a['global_area_0x49'] == a['hunter_0x1054'], (label, name)
        assert s['live_readings'] >= 5 and len(s['proxy_area_0x1a4']) == 1 and len(s['proxy_visible_0x18c']) == 1, (label, name)
        rows.append({'stop': name, 'current_area': a['global_area_0x49'], 'hand_piece_area': s['proxy_area_0x1a4'][0],
                     'hand_piece_visible': s['proxy_visible_0x18c'][0], 'live_readings': s['live_readings'],
                     'request_byte_after': a['request_0x255c']})
    assert rows[0]['current_area'] == rows[2]['current_area'] != rows[1]['current_area'], rows
    return rows


def marker(label, expected):
    r = bound(label, expected, instrumented=True)
    assert r['hits'] >= 1 and r['all_passed'], label
    row = next(x for x in r['marker_attempts'] if x['hit'])
    assert len(row['visible_0x18c']) == 1, row
    pid = next(iter(row['visible_0x18c']))
    cur = r['after_load']['global_area_0x49']
    assert r['after_load']['hunter_0x1054'] == cur != r['camp']['global_area_0x49'], r['after_load']
    assert len(row['visible_0x18c'][pid]) == 1 and len(row['area_0x1a4'][pid]) == 1 and row['live_readings'][pid] >= 5, row
    return {'pel': int(pid), 'current_area': cur, 'camp_area': r['camp']['global_area_0x49'], 'marker_area': row['area_0x1a4'][pid][0],
            'marker_visible': row['visible_0x18c'][pid][0], 'live_readings': row['live_readings'][pid], 'run': label}


def sweep(label, expected):
    r = bound(label, expected)
    cases = r['cases']
    return {'run': label, 'actions_run': len(cases), 'exited': sum(c['exited_move'] for c in cases),
            'still_in_move': sorted(c['action'] for c in cases if not c['exited_move']),
            'stall_log_lines': sum(len(c['stall_log_lines']) for c in cases)}


def effect_posts(label):
    text = (RUNS / label / 'log.txt').read_text(errors='replace')
    return Counter(re.findall(r'msport: mhf effect (\d+ x\d+ at motion \d+ f\d+ \(action \d+, gate \d+, mode \d+ joint [0-9a-f]+\))', text))


# ---------------------------------------------------------------------------------------------------- text

def build_docs(ev):
    rt1, rt2, m1, m2 = ev['roundtrip_beta1'], ev['roundtrip_fixed'], ev['marker_beta1'], ev['marker_fixed']
    mi1, mi2, sw1, sw2 = ev['marker_impact_beta1'], ev['marker_impact_fixed'], ev['sweep_beta1'], ev['sweep_fixed']
    t = ev['tests']
    drawn = lambda rows: ', '.join(f"{'drawn' if r['hand_piece_visible'] else 'not drawn'}" for r in rows)
    notes = f'''# Magnet Spike {VERSION} — effects are drawn after area changes

Fix release for **MHGU 1.4.0 English** on official **Windows MHGURecomp 0.18.0**, using its built-in
mod loader. It is {BASE} with one correction and nothing else. Install this package in place of beta.1.

## Fixed

- **Weapon effects not drawn after a loading screen.** After you moved to another area, the hand piece that
  appears when you fire, the projectile, the magnetic marker on the monster and the weapon's other particle
  effects were still created (shots hit, the marker worked) but were not drawn. Testers saw them come back in an
  area after eating or drinking there, which is why they seemed to flicker. Each effect carries the map area it
  was created in and the game only draws it while you are in that area. The weapon took that area from a stored
  value that the game refreshes only in some situations, so after a loading screen every new effect was created
  in the previous area. Every effect is now created in the hunter's current area, as the game's own effects are.
  See [EFFECT_AREA_FIX.md](EFFECT_AREA_FIX.md).

## Not changed

- How the weapon works, its attacks, timing, damage, controls, aiming, weapon names, smithy data and motions are
  identical to beta.1. Only the code module `exefs/subsdk1` changed: the executable patch file and all 54 RomFS
  assets are byte-for-byte the same.
- An effect that already exists when you change area keeps the area it was created with; only effects created
  afterwards use the new area (a marker ends anyway when its monster is in another area).
- The documents about earlier changes (GLAIVE_AIM.md, MOTION_FIXES.md, FEEDBACK_FIXES.md, FREEZE_DIAGNOSTICS.md)
  are unchanged from beta.1. They call that build "alpha.5", the internal name of the release published as beta.1.
- **The marker still ends when its monster changes area.** That is how Frontier's Magnet Spike behaves, and this
  release does not change it. Keeping the marker on a monster that moves between areas would be a gameplay
  change; it was requested in a report but is not part of this fix.

## Install or update

1. Close MHGURecomp and back up your save folder.
2. Download **Magnet-Spike-{VERSION}.zip**.
3. Move the previous Magnet-Spike folder outside `mods`, then put the new **Magnet-Spike** folder in `mods`.
   Keep only one copy enabled and restart.

Existing weapons need no recrafting or save editing. See INSTALL.md inside the ZIP.

## Validation and known issues

**The problem was reproduced on beta.1 and is gone in this build.** Official 0.18.0, muted, disposable save copies, ordinary
walking and shooting with no memory edits: a marker shot at camp, a walk through the real loading screen into the next
area, a shot there, then a walk back. The hand piece the move creates was read from live game memory at each stop.
At camp, in the next area, and back at camp, the hand piece was: beta.1: {drawn(rt1)}; this fixed build: {drawn(rt2)}. In the new area the beta.1 effect carried
area {rt1[1]['hand_piece_area']} while the game was in area {rt1[1]['current_area']}; the fixed build's carried area {rt2[1]['hand_piece_area']}.
The monster marker, with a held monster in the new area (a controlled test fixture), carried the old area and was not drawn on beta.1
(Cutting form: area {m1['marker_area']} in area {m1['current_area']}; Impact form: area {mi1['marker_area']} in area {mi1['current_area']}) and was
drawn on the fixed build in both forms. Screenshots taken at the same point in the move show the hand piece missing on beta.1 and
present on the fixed build.
**Same behaviour otherwise:** the compiled regression suite ({t['scripts']} scripts) gives the same results on both builds, a new compiled test
({t['effect_area_checks']} checks) reproduces the defect on the beta.1 source and passes on this one, and the module was rebuilt from source three times with
byte-identical output (the same process also rebuilds beta.1's released module byte for byte). All {sw2['actions_run']} move
actions of the weapon were entered on both builds: {sw2['exited']} of {sw2['actions_run']} ended inside the 4-second sampling window here ({sw1['exited']} on beta.1); the
rest are the two long pin finishers, which end on both builds when given a longer window. The same effects were posted at the same motion frames.

Not checked: eating or drinking itself (the game code that refreshes the stored value was read, but item use was not
run and the code was not tied to item use), connected multiplayer and split screen, MHGURecomp versions other than 0.18.0 (a reporter used 0.18.3), a new full hunt,
and the look of the effects by a person (only that they are drawn). This remains an experimental alpha. See
EFFECT_AREA_FIX.md and release-validation.json for the tested scope.

## Downloads

Use **Magnet-Spike-{VERSION}.zip** to play. The separately attached **Magnet-Spike-{VERSION}-source.zip** contains the matching
source. The other three attachments are release-manifest.json, release-validation.json and SHA256SUMS.txt. No diagnostic
build is part of this release.

Code is GPL-3.0-or-later; see LICENSE and THIRD_PARTY_NOTICES.md. Original game content belongs to Capcom and is not
covered by the code license.
'''
    readme = f'''# MHGURecomp Magnet Spike — {VERSION}

Adds Magnet Spike as its own smithy weapon category in MHGU 1.4.0 English.
This release fixes the weapon's effects (the hand piece, the projectile, the monster marker and the particles)
not being drawn after a loading screen. It is otherwise {BASE}: the 13 weapon-name corrections, Insect
Glaive-style camera and cursor and the animation-length fixes are all included, unchanged.

Use **Magnet-Spike-{VERSION}.zip** with official Windows MHGURecomp 0.18.0's
built-in mod loader. Replace the previous mod folder and enable only one copy.
Existing equipment needs no recrafting. The source archive contains no game
assets, game executable, saves or test captures.

Read [INSTALL.md](INSTALL.md), [CONTROLS.md](CONTROLS.md),
[RELEASE_NOTES.md](RELEASE_NOTES.md) and [COMPATIBILITY.md](COMPATIBILITY.md).
Details: [EFFECT_AREA_FIX.md](EFFECT_AREA_FIX.md), [NAME_CHANGES.md](NAME_CHANGES.md), [GLAIVE_AIM.md](GLAIVE_AIM.md),
[MOTION_FIXES.md](MOTION_FIXES.md) and [FEEDBACK_FIXES.md](FEEDBACK_FIXES.md).

The exact build passed its compiled regressions and focused muted native tests.
Connected multiplayer and a new full hunt remain untested. See release-validation.json
for the exact scope and file hashes.

Developer information: [BUILDING.md](BUILDING.md), [LICENSE](LICENSE) and
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
'''
    fix = f'''# Effect-area fix — {VERSION}

## Symptom

After a loading screen (a new area), the weapon's visual effects were not drawn: the small hand piece that
appears when the pin is fired, the projectile, the magnetic marker on the monster and other particles. The
shot itself still worked (it hit, the marker was applied). Testers reported that the effects came back in an
area where the hunter ate or drank, and stayed correct when returning to that area, so they looked intermittent.

## Cause

Every game effect carries the map area it was created in. The game keeps that area in the effect (+0x1a4)
and, while the effect's area flag is set, draws it only while that area is the current one; an effect with
any other area stays alive but is invisible.

The weapon created its effects through the hunter's own reusable effect request. The game stamps that
request's area byte with the hunter's area at the first effect created through it and then leaves it alone;
only some of the game's own effects write the current area into it again (the game code that does so was
found, three places; testers reported that eating and drinking bring the weapon's effects back, but the code
was not tied to item use). The weapon's position-based effects (the projectile and the marker) copied that same
byte. So after the first area change every new effect was created in the previous area and was not drawn.

## Fix

`ms_post()` in `weapons/magnet_spike/module/ms.h` now writes the hunter's current area (`hunter+0x1054`, the byte
the weapon's sound code already used) into the request before every effect post, and `post_at()` in `ms_act.c`
no longer copies the stale byte. Every other byte of every request is unchanged. The compiled difference is in
the functions that inline the posting helpers; the executable patch and all RomFS assets are unchanged.

## What was checked

- On beta.1, in the real game (official 0.18.0), a camp, next-area, camp round trip with no memory edits: the
  hand piece is drawn at camp, not drawn in the new area (it carries the camp's area), drawn again back at camp.
  The monster marker behaves the same way. On this build both are drawn at every stop.
- A compiled test (`porting/test_effect_area.py`, {ev['tests']['effect_area_checks']} checks) runs the real posting code for
  the hand piece, projectile, marker and joint posts: the beta.1 source reproduces the stale area, the fixed source posts
  every effect in the current area, and the requests are otherwise byte-identical.
- The beta.1 module is rebuilt byte for byte from its source in an isolated workspace; the fixed module was built three
  times with identical output; the other compiled regression scripts give the same results as before.
- All {ev['sweep_fixed']['actions_run']} move actions were entered in game on both builds and posted the same effects.

## Not changed on purpose

The marker still ends when its monster is in a different area from the hunter (Frontier's behaviour). Sounds already
used the hunter's current area and are not affected. An effect that already exists when the area changes keeps the
area it was created with (only new effects use the new one); the marker already ends whenever its monster and the
hunter are in different areas, and the projectile lives only a few seconds.

## Limits

Item use was not run in game; connected multiplayer, split screen, other MHGURecomp versions and a full hunt were
not tested.
'''
    return notes, readme, fix


def edit(text, old, new, count=1):
    assert text.count(old) == count, (old[:60], text.count(old))
    return text.replace(old, new)


def put_doc(name, text, twins=()):
    for rel in (name, *twins):
        p = REPO / rel
        p.parent.mkdir(parents=True, exist_ok=True)
        p.write_text(text, encoding='utf-8', newline='\r\n')       # beta.1's docs use Windows line endings


# ---------------------------------------------------------------------------------------------------- main

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--dry-run', action='store_true')
    args = ap.parse_args()
    if not args.dry_run and (UPLOAD.exists() or NOTES_PATH.exists()):      # READY is a staging folder, rebuilt on every run
        raise RuntimeError('Release output exists; do not overwrite')
    beta1 = read(BETA1 / 'release-manifest.json')
    assert beta1['version'] == 'v0.1.0-alpha.5' and 'Magnet-Spike-v0.1.0-alpha.5.zip' in beta1['downloads']
    # the released zips are what the work folder started from
    sums = {l.split()[1].lstrip('*'): l.split()[0] for l in (BETA1 / 'SHA256SUMS.txt').read_text().splitlines() if l.strip()}
    assert sha(BETA1_ZIP) == sums['Magnet-Spike-v0.1.0-alpha.5.zip'] and sha(BETA1_SRC_ZIP) == sums['Magnet-Spike-v0.1.0-alpha.5-source.zip']
    orig_all, fixed_all = files(ORIG), files(FIXED)
    with zipfile.ZipFile(BETA1_ZIP) as z:
        released = {n.removeprefix('Magnet-Spike/'): hashlib.sha256(z.read(n)).hexdigest() for n in z.namelist() if not n.endswith('/')}
    assert released == orig_all, 'payload-orig is not the released beta.1 mod folder'
    assert set(fixed_all) == set(orig_all) and [k for k in orig_all if orig_all[k] != fixed_all[k]] == ['exefs/subsdk1']
    expected_orig, expected = code_files(orig_all), code_files(fixed_all)
    assert expected_orig == beta1['payload_files'] and len(expected) == 56
    changed = sorted(k for k in expected if expected[k] != expected_orig[k])
    assert changed == ['exefs/subsdk1'], changed
    assert expected['exefs/FB08F1D20FD1204FE7070672777F869B.ips'] == expected_orig['exefs/FB08F1D20FD1204FE7070672777F869B.ips']
    assert all(expected[k] == expected_orig[k] for k in expected if k.startswith('romfs/'))
    # source: exactly 2 modified production files + the added test files, relative to the released beta.1 source
    with zipfile.ZipFile(BETA1_SRC_ZIP) as z:
        src_zip = {n.split('/', 1)[1]: hashlib.sha256(z.read(n)).hexdigest() for n in z.namelist() if not n.endswith('/')}
    s_orig, s_fixed = files(SRC), files(SRC_FIXED)
    assert s_orig == src_zip, 'src is not the released beta.1 source'
    modified = sorted(k for k in s_fixed if k in s_orig and s_fixed[k] != s_orig[k])
    added = sorted(k for k in s_fixed if k not in s_orig)
    assert not [k for k in s_orig if k not in s_fixed]
    assert modified == [MS_MODULE + '/ms.h', MS_MODULE + '/ms_act.c'], modified
    assert added == ['porting/test_effect_area.py', 'porting/tests/effect_area_harness.c', 'porting/tests/legacy-beta1/ms.h',
                     'porting/tests/legacy-beta1/ms_act.c'], added
    assert s_fixed['porting/tests/legacy-beta1/ms.h'] == s_orig[MS_MODULE + '/ms.h']
    assert s_fixed['porting/tests/legacy-beta1/ms_act.c'] == s_orig[MS_MODULE + '/ms_act.c']
    # the final clean rebuild + suite on exactly this source
    final = read(FINAL)
    assert final['all_passed'] and final['module_sha256'] == expected['exefs/subsdk1'] and final['ips_sha256'] == expected['exefs/FB08F1D20FD1204FE7070672777F869B.ips']
    assert final['source_files_sha256_matches_src_fixed'] and final['beta1_module_reproduced_byte_for_byte']
    assert final['builds_identical'] >= 3 and not final['common_pass_fail_changes'] and final['effect_area_checks'] >= 50
    # ---- native evidence, each run bound to the exact payload
    ev = {'roundtrip_beta1': roundtrip(RUN_BETA1_ROUNDTRIP, expected_orig), 'roundtrip_fixed': roundtrip(RUN_FIXED_ROUNDTRIP, expected),
          'marker_beta1': marker(RUN_BETA1_MARKER, expected_orig), 'marker_fixed': marker(RUN_FIXED_MARKER, expected),
          'marker_impact_beta1': marker(RUN_BETA1_MARKER_IMPACT, expected_orig), 'marker_impact_fixed': marker(RUN_FIXED_MARKER_IMPACT, expected),
          'sweep_beta1': sweep(RUN_BETA1_SWEEP, expected_orig), 'sweep_fixed': sweep(RUN_FIXED_SWEEP, expected),
          'pins_beta1': sweep(RUN_BETA1_PINS, expected_orig), 'pins_fixed': sweep(RUN_FIXED_PINS, expected),
          'tests': {'scripts': final['baseline_script_count'], 'effect_area_checks': final['effect_area_checks']}}
    r1, r2 = ev['roundtrip_beta1'], ev['roundtrip_fixed']
    assert [r['hand_piece_visible'] for r in r1] == [1, 0, 1], r1              # beta.1: the defect, and "drawn again back at camp"
    assert [r['hand_piece_visible'] for r in r2] == [1, 1, 1], r2
    assert r1[1]['hand_piece_area'] == r1[0]['current_area'] != r1[1]['current_area']        # stale: the camp's area
    assert all(r['hand_piece_area'] == r['current_area'] for r in r2)
    for key, b, f in (('marker', 'marker_beta1', 'marker_fixed'), ('impact', 'marker_impact_beta1', 'marker_impact_fixed')):
        assert ev[b]['marker_visible'] == 0 and ev[b]['marker_area'] == ev[b]['camp_area'] != ev[b]['current_area'], ev[b]
        assert ev[f]['marker_visible'] == 1 and ev[f]['marker_area'] == ev[f]['current_area'], ev[f]
    s1, s2 = ev['sweep_beta1'], ev['sweep_fixed']
    # the 4 s window can end inside the two long pin finishers (a loaded machine moves it): they are re-run with a 13 s window
    assert s1['actions_run'] == s2['actions_run'] == 160 and not s1['stall_log_lines'] and not s2['stall_log_lines']
    assert set(s1['still_in_move']) <= {105, 157} and set(s2['still_in_move']) <= {105, 157}, (s1, s2)
    for k in ('pins_beta1', 'pins_fixed'):
        assert ev[k]['actions_run'] == 2 and ev[k]['exited'] == 2 and not ev[k]['still_in_move'], ev[k]
    p1, p2 = effect_posts(RUN_BETA1_SWEEP), effect_posts(RUN_FIXED_SWEEP)
    ev['sweep_effect_posts'] = {'beta1': sum(p1.values()), 'fixed': sum(p2.values()), 'distinct': len(p2), 'same_multiset': p1 == p2}
    assert p1 == p2 and sum(p2.values()) > 10, ev['sweep_effect_posts']
    # ---- source tree: the released beta.1 source with the fix, the new test and the provenance folder
    shutil.rmtree(REPO, ignore_errors=True)
    shutil.copytree(SRC_FIXED, REPO)
    before = files(REPO)
    notes, readme, fix = build_docs(ev)
    tw = lambda n: (f'porting/release-docs/{n}',)
    put_doc('RELEASE_NOTES.md', notes, tw('RELEASE_NOTES.md'))
    put_doc('README.md', readme, tw('README.md'))
    put_doc('EFFECT_AREA_FIX.md', fix, tw('EFFECT_AREA_FIX.md'))
    old_ver = 'v0.1.0-alpha.5'
    for name in ('INSTALL.md', 'COMPATIBILITY.md', 'CONTROLS.md'):
        text = lf((REPO / name).read_text(encoding='utf-8'))
        assert old_ver in text, name
        put_doc(name, text.replace(old_ver, VERSION), tw(name))
    inst = lf((REPO / 'INSTALL.md').read_text(encoding='utf-8'))
    inst = edit(inst, 'Alpha.5 includes the cumulative feedback fixes described in\n', 'This release includes the cumulative feedback fixes described in\n')
    inst = edit(inst, '(most names have an **MS** prefix)', '(the names end in **Magnet Spike**, see [NAME_CHANGES.md](NAME_CHANGES.md))')
    inst = edit(inst, 'This combined release includes the 13 weapon-name corrections, Glaive-style\ncamera/cursor and all four alpha.4 motion-length corrections. The reproduced\nDouble Slash follow-up stall is fixed; three restored lead-ins make their\nattacks start later. Read [RELEASE_NOTES.md](RELEASE_NOTES.md) before updating.',
                'This release is v0.1.0-beta.1 plus one fix: the weapon\'s effects (hand piece, projectile, marker,\nparticles) are drawn after a loading screen. It keeps the 13 weapon-name corrections, the Glaive-style\ncamera/cursor and the animation-length corrections of beta.1. Read [RELEASE_NOTES.md](RELEASE_NOTES.md)\nand [EFFECT_AREA_FIX.md](EFFECT_AREA_FIX.md) before updating.')
    put_doc('INSTALL.md', inst, tw('INSTALL.md'))
    comp = lf((REPO / 'COMPATIBILITY.md').read_text(encoding='utf-8'))
    a = comp.index('- **Fresh merged native tests:**')
    b = comp.index('Earlier releases supply historical evidence')
    comp = comp[:a] + (f'- **Native tests of this release:** single-player, Guild style, disposable copied saves, muted. The weapon\'s effects\n'
                       f'  (hand piece, marker) were checked across real area changes in both directions, and all {ev["sweep_fixed"]["actions_run"]} move actions were entered, on this exact\n'
                       f'  payload and on beta.1 for comparison.\n'
                       f'- **Compiled checks:** the effect-area regression ({ev["tests"]["effect_area_checks"]} checks) and the earlier regression scripts (names and smithy, aim, sprint-roll,\n'
                       f'  guard-draw, interrupted damage and recovery) give the same results as on beta.1.\n\n') + comp[b:]
    comp = edit(comp, 'human assessment of the restored lead-ins and mouse aim remain unvalidated.',
                'human assessment of the restored lead-ins and mouse aim remain unvalidated. This release also did not test eating or\n'
                'drinking in game, split screen, or Recomp versions other than 0.18.0 (one reporter used 0.18.3).')
    put_doc('COMPATIBILITY.md', comp, tw('COMPATIBILITY.md'))
    build = lf((REPO / 'BUILDING.md').read_text(encoding='utf-8'))
    build += ('\n`porting/test_effect_area.py` is the compiled regression for the effect area byte (ms.h `ms_post`, ms_act.c `post_at`). It compiles '\
              '`tests/effect_area_harness.c` against both the current source and `tests/legacy-beta1/` (the beta.1 `ms.h` / `ms_act.c`, which must reproduce the '\
              'defect) and runs them under Unicorn like the other compiled regressions. `porting/effect-area-fix/` holds the live-memory probe scripts and the '\
              'disassembly helpers used to confirm the cause in game; they assume the development work-folder layout.\n')
    put_doc('BUILDING.md', build, tw('BUILDING.md'))
    # provenance: the probes and helpers
    pf = REPO / 'porting/effect-area-fix'
    for n in ('area_lib.py', 'exercise_area_effects.py', 'exercise_area_roundtrip.py', 'exercise_marker_area.py', 'probe_area.py', 'walk_area.py'):
        (pf).mkdir(parents=True, exist_ok=True)
        shutil.copyfile(WORK / n, pf / n)
    for n in ('gudis.py', 'scan_off.py', 'scan_imm.py'):
        shutil.copyfile(WORK / 'tools' / n, pf / n)
    shutil.copyfile(WORK / 'effect-area-fix.patch', pf / 'effect-area-fix.patch')
    shutil.copyfile(Path(__file__), pf / 'package_beta2.py')
    (pf / 'README.md').write_text(f'''# Effect-area fix ({VERSION}): evidence tools

See [EFFECT_AREA_FIX.md](../../EFFECT_AREA_FIX.md). These scripts were run from the development work folder
(`claude-stall-fix/beta1-fix`, official 0.18.0, muted, disposable saves); their paths assume that layout and need
adapting for another checkout. They read the game's own memory and code locally; no game data is stored here.

- `area_lib.py`: reads the bytes that decide whether an effect is drawn (the engine's current area, the hunter's area, the
  hunter's reusable request byte, an effect proxy's area / flags / visible byte) from a running session.
- `exercise_area_roundtrip.py`: camp, next area, back to camp with no memory edits; reads the hand piece at each stop.
- `exercise_area_effects.py`, `walk_area.py`, `probe_area.py`: single-step variants (natural / simulated / real load; walk and watch the bytes).
- `exercise_marker_area.py`: the monster marker after a real area change, using the built-in held-monster fixture.
- `gudis.py`, `scan_off.py`, `scan_imm.py`: read-only ARM disassembly / scan helpers over the decoded game image.
- `effect-area-fix.patch`: the exact source change relative to beta.1 (the two production files).
- `package_beta2.py`: how this release was assembled and which evidence it cites.
''', encoding='utf-8', newline='\r\n')
    # release-validation.json
    validation = {
        'version': VERSION, 'revision': REVISION, 'base_version': BASE, 'all_passed': True, 'target': 'recomp',
        'game_version': 'MHGU 1.4.0 English', 'runtime': 'official Windows MHGURecomp 0.18.0', 'runtime_sha256': RUNTIME,
        'payload_files': expected, 'changed_payload_files_from_beta1': changed,
        'module_sha256': expected['exefs/subsdk1'], 'ips_sha256': expected['exefs/FB08F1D20FD1204FE7070672777F869B.ips'],
        'fix': {'summary': 'every effect the weapon posts carries the hunter\'s current area (+0x1054); the stale copy of the hunter request\'s area byte is gone',
                'production_files': modified, 'added_test_files': added,
                'cause': 'proxy area (+0x1a4) must equal the current area for a gated effect to be drawn (0x43398); the hunter\'s reusable request +0x2550 keeps the area of its first post (0x53b500 stamps 0xfe once) and only some native posts refresh it'},
        'source_scope_checks': {'released_beta1_source_unchanged_except_two_production_files_and_four_added_tests': True,
                                'beta1_module_rebuilt_byte_for_byte_in_isolated_workspace': final['beta1_module_reproduced_byte_for_byte'],
                                'fixed_module_builds_identical': final['builds_identical'], 'ips_identical_to_beta1': True,
                                'all_54_romfs_assets_identical_to_beta1': True, 'only_exefs_subsdk1_differs_from_beta1': True,
                                'binary_diff_confined_to_posting_functions': final['normalized_changed_functions'],
                                'hook_stubs_identical': final['hook_stubs_identical']},
        'compiled_regressions': {'baseline_scripts': final['baseline_script_count'], 'fixed_scripts': final['fixed_script_count'],
                                 'common_pass_fail_changes': final['common_pass_fail_changes'], 'new_script': 'test_effect_area.py',
                                 'effect_area_checks': final['effect_area_checks'], 'effect_area_all_passed': final['effect_area_all_passed'],
                                 'nonpassing_scripts_in_isolated_workspace': final['nonpassing_scripts']},
        'native_tests': {
            'round_trip_no_memory_edits': {'beta1': ev['roundtrip_beta1'], 'fixed': ev['roundtrip_fixed'],
                                           'runs': [RUN_BETA1_ROUNDTRIP, RUN_FIXED_ROUNDTRIP]},
            'marker_after_real_area_change': {'cutting': {'beta1': ev['marker_beta1'], 'fixed': ev['marker_fixed']},
                                              'impact': {'beta1': ev['marker_impact_beta1'], 'fixed': ev['marker_impact_fixed']},
                                              'runtime': 'development build with the built-in held-monster fixture', 'runtime_sha256': INSTRUMENTED},
            'all_actions': {'beta1': ev['sweep_beta1'], 'fixed': ev['sweep_fixed'], 'effect_posts': ev['sweep_effect_posts'],
                            'long_pin_finishers_13s_window': {'beta1': ev['pins_beta1'], 'fixed': ev['pins_fixed']}},
            'extracted_release_zip': ev.get('zip_roundtrip')},
        'unchanged': ['weapon IDs, stats, damage and motion values', 'attacks, combos, timing and controls', 'aiming and cursor',
                      'weapon names and smithy data', 'models, sounds and all 54 RomFS assets', 'the executable patch file',
                      'the marker ending when its monster changes area (Frontier behaviour)'],
        'limits': ['Eating / drinking in game not run (the refresh by the game\'s own code was read from its code only)',
                   'Connected multiplayer and split screen not tested', 'Official 0.18.0 only; a reporter used 0.18.3',
                   'No new full hunt; the effects\' appearance was checked only as drawn / not drawn',
                   'Marker keep-across-monster-area-change was requested but is intentionally not implemented',
                   'An effect that already exists when the area changes keeps the area it was created with (pre-existing; only new posts are corrected)',
                   "The hunter-area byte (+0x1054) and the engine's current-area byte were observed equal after every real load tested; their equality at every instant of a transition was not proven"],
        'extra_freeze_logging_enabled': False, 'installed': False, 'uploaded': False, 'published': False}
    validation['native_tests'].pop('extracted_release_zip')       # the extracted-ZIP play test is run afterwards (the JSON is inside the ZIP)
    (REPO / 'release-validation.json').write_text(json.dumps(validation, indent=2) + '\n', encoding='utf-8', newline='\r\n')
    after = files(REPO)
    touched_docs = {'RELEASE_NOTES.md', 'README.md', 'EFFECT_AREA_FIX.md', 'INSTALL.md', 'COMPATIBILITY.md', 'CONTROLS.md', 'BUILDING.md', 'release-validation.json'}
    allowed_changed = touched_docs | {'porting/release-docs/' + n for n in touched_docs if n.endswith('.md')} | set(modified)
    unexpected = sorted(k for k in after if k in s_orig and after[k] != s_orig[k] and k not in allowed_changed)
    assert not unexpected, unexpected                       # every other beta.1 file is byte-identical
    source_changes = {'added': sorted(set(after) - set(s_orig)), 'removed': sorted(set(s_orig) - set(after)),
                      'changed': sorted(k for k in after if k in s_orig and after[k] != s_orig[k])}
    spec = importlib.util.spec_from_file_location('release_source_check', REPO / 'check_source_tree.py')
    checker = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(checker)
    count = checker.check(REPO)
    for p in list(REPO.glob('*.md')) + list((REPO / 'porting/effect-area-fix').glob('*.md')):   # the porting/release-docs mirrors keep beta.1's root-relative links
        for link in re.findall(r'\]\(([^)]+)\)', p.read_text(encoding='utf-8')):
            if '://' not in link and not link.startswith('#'):
                target = link.split('#')[0]
                assert not target or (p.parent / target).exists(), (p.name, target)
    # the source's module files are exactly what the shipped module was built from (final verification)
    for rel in modified:
        assert after[rel] == s_fixed[rel] or lf((SRC_FIXED / rel).read_text(encoding='utf-8')) == lf((REPO / rel).read_text(encoding='utf-8')), rel
    tree = git_tree(REPO).hex()
    # ---- the two ZIPs
    shutil.rmtree(READY, ignore_errors=True)
    READY.mkdir(parents=True)
    mod_zip, source_zip = READY / f'Magnet-Spike-{VERSION}.zip', READY / f'Magnet-Spike-{VERSION}-source.zip'
    entries = [('Magnet-Spike/' + k, FIXED / k) for k in expected] + [('Magnet-Spike/' + n, REPO / n) for n in DOCS]
    make_zip(mod_zip, entries)
    make_zip(source_zip, [(f'{NAME}-{VERSION}/' + p.relative_to(REPO).as_posix(), p) for p in REPO.rglob('*') if p.is_file()])
    downloads = {p.name: {'bytes': p.stat().st_size, 'sha256': sha(p)} for p in (mod_zip, source_zip)}
    with zipfile.ZipFile(mod_zip) as z:
        assert z.testzip() is None
        names = [n for n in z.namelist() if not n.endswith('/')]
        packed = {n.removeprefix('Magnet-Spike/'): hashlib.sha256(z.read(n)).hexdigest() for n in names}
        assert code_files(packed) == expected and len(names) == len(expected) + len(DOCS)
        assert packed['release-validation.json'] == after['release-validation.json']
        assert not any(re.search(r'diagnostic|\.pdb|\.pyc', n, re.I) for n in names if 'FREEZE_DIAGNOSTICS.md' not in n), names
        assert {n.removeprefix('Magnet-Spike/') for n in names} - set(DOCS) == set(expected)
    with zipfile.ZipFile(source_zip) as z:
        assert z.testzip() is None and len([n for n in z.namelist() if not n.endswith('/')]) == count
    manifest = {'version': VERSION, 'revision': REVISION, 'base_version': BASE, 'repository': beta1['repository'],
                'game_version': 'MHGU 1.4.0', 'language': 'English', 'runtime': 'MHGURecomp 0.18.0 Windows x64', 'target': 'recomp',
                'payload_files': expected, 'source_file_count': count, 'source_git_tree': tree, 'source_files': after, 'downloads': downloads,
                'name_fix_included': True, 'glaive_aim_included': True, 'motion_length_fix_included': True, 'effect_area_fix_included': True,
                'watchdog_included': False, 'extra_freeze_logging_enabled': False, 'focused_validation_passed': True,
                'changed_payload_files_from_beta1': changed, 'source_changes_from_beta1': source_changes,
                'contains_saves_or_game_executable': False}
    (READY / 'release-manifest.json').write_text(json.dumps(manifest, indent=2) + '\n', encoding='utf-8', newline='\n')
    shutil.copyfile(REPO / 'release-validation.json', READY / 'release-validation.json')
    (READY / 'SHA256SUMS.txt').write_text(''.join(sha(p) + '  ' + p.name + '\n' for p in
                                                  (mod_zip, source_zip, READY / 'release-manifest.json', READY / 'release-validation.json')),
                                          encoding='utf-8', newline='\n')
    assert len(list(READY.iterdir())) == 5
    summary = {'version': VERSION, 'dry_run': args.dry_run, 'source_file_count': count, 'source_git_tree': tree, 'downloads': downloads,
               'source_changes_from_beta1': source_changes, 'mod_zip_files': len(names)}
    if args.dry_run:
        print(json.dumps(summary, indent=1))
        return
    shutil.copytree(READY, UPLOAD)
    NOTES_PATH.write_bytes((REPO / 'RELEASE_NOTES.md').read_bytes())          # byte-identical to the notes inside the ZIP
    for p in READY.iterdir():
        assert sha(p) == sha(UPLOAD / p.name)
    summary.update({'upload_folder': str(UPLOAD), 'notes': str(NOTES_PATH), 'uploaded': False, 'published': False, 'installed': False})
    (WORK / 'beta2-release-preparation.json').write_text(json.dumps(summary, indent=2) + '\n', encoding='utf-8')
    print(json.dumps(summary, indent=1))


if __name__ == '__main__':
    main()
