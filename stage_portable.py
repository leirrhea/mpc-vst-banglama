#!/usr/bin/env python3
"""Generate build/plugin.json and assemble the portable plugin folder for MPC OS 3.10.1+.

MPC OS 3.10.1+ lists a plugin from "<drive>/VST2 Plugins/<Manufacturer> - VST - <Name>/" when that folder holds
plugin.json (Akai's SDK folder format) naming the .so (file32 for armv7, file64 for aarch64 Gen2). The skin
(TUI.json, Q-Links*.json, sh_*.png) and version.xml must sit next to the .so. One folder serves both
generations: baglama.so (file32) and, when build/aarch64/baglama.so exists, baglama64.so (file64).

    python3 ports/baglama/stage_portable.py [--copy-to DIR]

Writes ports/baglama/build/plugin.json and ports/baglama/build/portable/OpenMPC - VST - Baglama+/
(baglama.so, baglama64.so when built, plugin.json, version.xml, Plugin Skins/). With --copy-to DIR (e.g. a
mounted "VST2 Plugins" folder or \\\\host\\Storage\\VST2 Plugins) the folder is copied/updated there without
deleting anything else. Needs the skin generated first (tools/gen_vst.py, see AGENTS.md).
"""
import json, os, shutil, sys

HERE = os.path.dirname(os.path.abspath(__file__))
BUILD = os.path.join(HERE, 'build')


def main():
    cfg = json.load(open(os.path.join(HERE, 'vst.json'), encoding='utf-8'))
    so = cfg['so']
    folder = '%s - VST - %s' % (cfg['vendor'], cfg['name'])
    so_path = os.path.join(BUILD, so)
    if not os.path.exists(so_path):
        sys.exit('%s missing: build the plugin first (ports/baglama/build_armv7.sh)' % so_path)
    ver = int(cfg.get('version', 1000))
    uid = int.from_bytes(cfg['uid'].encode('latin-1'), 'big')
    effect = bool(cfg.get('effect'))
    a64_path = os.path.join(BUILD, 'aarch64', so)
    a64_name = 'baglama64.so'
    pj = {
        'name': cfg['name'],
        'manufacturer': cfg['vendor'],
        'version': '%d.%d.%d' % (ver // 1000, (ver // 100) % 10, (ver // 10) % 10),
        'format': 'vst2',
        'kind': 'effect' if effect else 'instrument',
        'uid': '0x%08x' % uid,
        'category': 'Effect' if effect else 'Synth',
        'numInputs': 2 if effect else 0,
        'numOutputs': 2,
        'file32': so,
    }
    if os.path.exists(a64_path):
        pj['file64'] = a64_name
    pj_path = os.path.join(BUILD, 'plugin.json')
    with open(pj_path, 'w', newline='\n', encoding='utf-8') as f:
        f.write(json.dumps(pj, indent=2) + '\n')
    print('plugin.json:', pj_path)

    skin = os.path.join(BUILD, 'skin', folder)
    if not os.path.isfile(os.path.join(skin, 'version.xml')):
        sys.exit('%s missing: generate the skin first (tools/gen_vst.py %s, see AGENTS.md)' % (skin, 'ports/baglama/vst.json'))
    portable = os.path.join(BUILD, 'portable', folder)
    shutil.rmtree(portable, ignore_errors=True)
    os.makedirs(portable)
    shutil.copy2(so_path, portable)
    if os.path.exists(a64_path):
        shutil.copy2(a64_path, os.path.join(portable, a64_name))
    shutil.copy2(pj_path, portable)
    for item in sorted(os.listdir(skin)):
        src = os.path.join(skin, item)
        dst = os.path.join(portable, item)
        if os.path.isdir(src):
            shutil.copytree(src, dst)
        else:
            shutil.copy2(src, dst)
    print('portable:', portable)

    if '--copy-to' in sys.argv:
        dest = sys.argv[sys.argv.index('--copy-to') + 1]
        if not os.path.isdir(dest):
            sys.exit('--copy-to target is not a directory: %s' % dest)
        target = os.path.join(dest, folder)
        # replace the plugin folder whole, so stale skin images from an older build do not linger
        if os.path.isdir(target):
            shutil.rmtree(target)
        shutil.copytree(portable, target)
        n = sum(len(files) for _, _, files in os.walk(target))
        print('copied %d files to %s' % (n, target))


if __name__ == '__main__':
    main()
