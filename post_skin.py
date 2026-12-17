#!/usr/bin/env python3
"""Post-process the generated Baglama+ skin's Q-Link maps into the RowTopDown form used by the current
MPC OS 3.10.1+ releases (Acid-303 2.0, Profit-08 2.0.3, OTTmpc 2.0, Crate Digger 2.2.4), and keep Program /
Track-mode Q-Links on the same four-bank division as the screen's `qlinks` line.

  shadow_skin.py (this repo's wrapper generator) writes "Bank Direction": "Column" and places the qlinks
  keys column-major bottom-up:  key 0..3 -> Q-Link 13,9,5,1 ...  (KNOB_QLINKS = [13,9,5,1,14,10,6,2]).
  Those newer skins use "Bank Direction": "RowTopDown" with keys in rows of four from the top row down:
  key 0..3 -> Q-Link 13,14,15,16, key 4..7 -> 9..12, key 8..11 -> 5..8, key 12..15 -> 1..4.

  The screen map comes from the tab's `qlinks` line and can contain `-` slots to divide the banks (this port:
  bank 1 = ADSR, bank 2 = Reverb/Size/Body/Bright, bank 3 = Volume/PB/Tremolo/Depth, bank 4 = Makam).
  The separate `qlinks_track` line used for Program/Track mode has no placeholder syntax. Program Mode
  Q-Links has no Bank Direction and is read consecutively (Q-Link 1-4, 5-8, ...) on the 4-knob MPCs, so
  the Program Mode map is the converted screen map's four banks flattened to Q-Link 1..16. Both files
  (Q-Links.json and the - 8by1 variant) are rewritten from the key position, so this works for any qlinks
  line. Run after tools/gen_vst.py and before stage_portable.py (build_armv7.sh does):

    python3 ports/baglama/post_skin.py [skin folder]
"""
import json, os, shutil, sys

HERE = os.path.dirname(os.path.abspath(__file__))
SKIN = os.path.join(HERE, 'build', 'skin', 'OpenMPC - VST - Baglama+', 'Plugin Skins')
KNOB_QLINKS = [13, 9, 5, 1, 14, 10, 6, 2]          # shadow_skin.py qlink_for_slot (Column)
OLD_TO_SLOT = {KNOB_QLINKS[s % 8] + 2 * (s // 8): s for s in range(16)}

def new_qlink(slot):
    """RowTopDown: rows of 4 keys from the top, Q-Link grid numbered bottom row up (top row = 13..16)."""
    return 13 + (slot % 4) - 4 * (slot // 4)

def convert_qlinks(old):
    new = {'Q-Link %d' % i: -1 for i in range(1, 17)}
    for i in range(1, 17):
        p = old.get('Q-Link %d' % i, -1)
        if p != -1:
            new['Q-Link %d' % new_qlink(OLD_TO_SLOT[i])] = p
    return new

def program_from_screen(screen):
    """Program Mode Q-Links has no Bank Direction: on the 4-knob MPCs the four knobs read over the
    16 entries in consecutive groups of four (Q-Link 1-4, 5-8, 9-12, 13-16). The screen's RowTopDown
    map puts the layout's four banks at Q-Link 13-16, 9-12, 5-8, 1-4; flatten those banks back into
    Q-Link 1..16 so Program/Track Q-Link mode gets the same four banks as Screen mode. (Copying the
    screen map's key positions gave Program/Track mode: bank1 = Makam, bank2 = Volume/PB/Tremolo/
    TremDepth, bank3 = Reverb/Size/Body/Bright, bank4 = ADSR -- wrong groups, and that is the mode
    the saved MPC project uses.)"""
    out = {}
    for slot in range(16):
        out['Q-Link %d' % (slot + 1)] = screen.get('Q-Link %d' % new_qlink(slot), -1)
    return out


def trim_popup_bank_bounds(skin):
    """Fix the Q-Link bounds rectangles for the bottom row (popup bank + knob banks).

    shadow_skin's qlink_bounds() adds 26 px above a popup field for its caption label (+ 6 px padding),
    putting that bank's rectangle top 8 px higher than the knob row's own bounds even when the field and
    knobs share a centre line; with the option list open that top edge is hidden behind the list. Pull the
    top down to 24 px above the field top (the knob film's top minus 9 px, matching the other banks).
    Also, its knob bottom stops 11 px above the value label's box bottom (cy+r+40 vs the value label
    height), so the highlight border crosses the value text: extend every bounds rectangle that holds
    knobs down to just below the value label box (y+h-6 of the knob's placed component, +1 px).
    Targets come from the TUI component bounds so re-running is idempotent."""
    tui_path = os.path.join(skin, 'TUI.json')
    if not os.path.isfile(tui_path):
        return
    tui = json.load(open(tui_path, encoding='utf-8'))
    page = tui['pageData']
    field = None
    knobs = []
    for d in page['componentDefinitions']['localComponentDefinitions']:
        for c in d['value'].get('componentsData', []):
            cd = c.get('componentData', {})
            nm, typ = cd.get('name'), cd.get('type', '')
            if nm == 'MAKAM':
                field = tuple(int(v) for v in c['bounds']['bounds'].split())
            if typ.startswith('shKnob'):
                x, y, w, h = (int(v) for v in c['bounds']['bounds'].split())
                # value label box is component y+h-6-30 .. y+h-6
                knobs.append((x, y, w, h))
    if not field and not knobs:
        return
    changed = False
    for tab in page['tabs']:
        rects = tab.get('qlinkBoundsData') or []
        for i, r in enumerate(rects):
            x, y, w, h = (int(v) for v in r.split())
            ny, nh = y, h
            if field and x <= field[0] + field[2] // 2 <= x + w and ny < field[1] - 24:
                ny = field[1] - 24
                nh = y + h - ny
            for kx, ky, kw, kh in knobs:
                if x <= kx + kw // 2 <= x + w and ny <= ky <= ny + nh:
                    need = ky + kh - 6 + 1
                    if ny + nh < need:
                        nh = need - ny
            if (ny, nh) != (y, h):
                rects[i] = '%d %d %d %d' % (x, ny, w, nh)
                changed = True
    if changed:
        with open(tui_path, 'w', encoding='utf-8', newline='\n') as f:
            f.write(json.dumps(tui, indent=4) + '\n')
        print('post_skin: bottom-row Q-Link bounds adjusted ->', tui_path)



def drop_default_xpl(skin):
    """When vst.json has "presets", the wrapper's VST programs fill MPC's PRESET menu. The browser tile
    ships Presets/0000-Default.xpl (written by gen_vst.py for the tile's tap page); observed on an MPC
    One+ (MPC OS 3.11.0.12, 2026-12-17): with that .xpl present the PRESET menu listed only it ("Default")
    and the wrapper programs disappeared. Keep the tile artwork, but drop the .xpl so the programs show."""
    cfg_path = os.path.join(HERE, 'vst.json')
    if not os.path.isfile(cfg_path):
        return
    cfg = json.load(open(cfg_path, encoding='utf-8'))
    if not cfg.get('presets'):
        return
    root = os.path.dirname(skin.rstrip('/\\')) if os.path.basename(skin.rstrip('/\\')) == 'Plugin Skins' else skin
    d = os.path.join(root, 'Presets')
    xpl = os.path.join(d, '0000-Default.xpl')
    if os.path.isfile(xpl):
        os.remove(xpl)
        print('post_skin: removed', xpl, '(wrapper presets fill the PRESET menu)')
    if os.path.isdir(d) and not os.listdir(d):
        os.rmdir(d)
        print('post_skin: removed empty', d)


def main():
    skin = sys.argv[1] if len(sys.argv) > 1 else SKIN
    for fn in ('Q-Links.json', 'Q-Links - 8by1.json'):
        path = os.path.join(skin, fn)
        if not os.path.isfile(path):
            continue
        q = json.load(open(path, encoding='utf-8'))
        changed = False
        entries = q['Screen Mode Q-Links']['map']
        if not all(e.get('Bank Direction') == 'RowTopDown' for e in entries):
            for e in entries:
                e['Q-Links'] = convert_qlinks(e['Q-Links'])
                e['Bank Direction'] = 'RowTopDown'
            q['Program Mode Q-Links'] = convert_qlinks(q['Program Mode Q-Links'])
            changed = True
        # Program/Track mode: flatten the screen's four banks (empty `-` slots included) into
        # Q-Link 1..16, which is how Program Mode Q-Links is banked on the 4-knob MPCs.
        if entries:
            want = program_from_screen(entries[0]['Q-Links'])
            if q.get('Program Mode Q-Links') != want:
                q['Program Mode Q-Links'] = want
                changed = True
        if changed:
            with open(path, 'w', encoding='utf-8', newline='\n') as f:
                f.write(json.dumps(q, indent=4) + '\n')
            print('post_skin: RowTopDown + Program Mode synced', path)
        else:
            continue
    trim_popup_bank_bounds(skin)
    drop_default_xpl(skin)
    # Track Edit button icon (64x64): not handled by gen_vst.py's tile option, copied here
    te = os.path.join(HERE, 'art', 'trackedit.png')
    if os.path.isfile(te):
        dst = os.path.join(skin, 'browser_images', 'trackedit.png')
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(te, dst)
        print('post_skin: trackedit.png ->', dst)

if __name__ == '__main__':
    main()
