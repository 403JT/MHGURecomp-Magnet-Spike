"""Rebuild only the Magnet Spike HUD (ms_hud.tex / ms_hud.gui / gen/ms_hud.inc) from the decoded Frontier UI bank
and GU's quest HUD layout; the other converted assets are untouched. Beta 5's repainted Charge Blade atlas
(ms_hud00.tex) is removed. Run after prepare_frontier.py."""
import hashlib
import json
import os
import sys

from prepare_frontier import CONVERTER, HERE, ROOT


def main():
    os.environ['GU_ROMFS'] = str(ROOT / 'MHGURecomp.0.14.0/Windows-MHGURecomp/data/romfs')
    sys.path[:0] = [str(CONVERTER / 'tools'), str(CONVERTER / 'weapons/magnet_spike/tools')]
    import mshud
    report = mshud.build()
    stale = CONVERTER / 'weapons/magnet_spike/romfs/nativeNX/mhgu_de/ms_hud00.tex'
    stale.unlink(missing_ok=True)
    outputs = [CONVERTER / 'weapons/magnet_spike/romfs/nativeNX/mhgu_de' / n for n in ('ms_hud.tex', 'ms_hud.gui')]
    outputs.append(CONVERTER / 'weapons/magnet_spike/gen/ms_hud.inc')
    (HERE / 'hud-build.json').write_text(json.dumps({
        'report': report, 'files': {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in outputs}},
        indent=2) + '\n', encoding='utf-8')
    print(report)


if __name__ == '__main__':
    main()
