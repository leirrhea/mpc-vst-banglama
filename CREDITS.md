# Credits and third-party notices

This repository is a port/extension. Parts were written by the port author;
parts come from other open-source projects, and the original instrument belongs
to Safwan Matni. Keep these credits with any copy or redistribution.

## Safwan Matni - original Baglama+

- **Baglama+** VST instrument (Win32 SynthEdit 1.x), Copyright (c) 2003,
  freeware. Author page: https://plugins4free.com/dev/14
  ("Baglama+ - Win32 VST - Developed by Safwan Matni").
- Original sound design, samples (SoundFont `Baglama.sf2` inside the plugin) and
  concept. No original DLL is distributed here.
- **Permission:** obtained by the port author (Diogo Leiria) on 2026-12-17:
  Safwan Matni granted permission to use and port any/all of his VST plugins,
  "for creative people like you to use", for a free, non-commercial port with
  full attribution.
- `src/samples.h` contains the six samples converted from the original's
  SoundFont and is included/used under that permission, credited to Safwan
  Matni. The retro-engineered engine (`src/engine.c`, `src/interp_table.h`) was
  written by the port author to reproduce its sound for interoperability.

## open-mpc/mpc-vst-plugins

- https://github.com/open-mpc/mpc-vst-plugins - MIT License,
  Copyright (c) 2026 sd88me and OpenMPC contributors (see the upstream `LICENSE`).
- Used for: the generic Linux VST2 wrapper (`wrapper/vst2_wrap.c`,
  `wrapper/engine.h`), plugin generator (`tools/gen_vst.py`), HTML skin renderer
  (`tools/html_art.py`, `tools/shadow_skin.py` and friends), release/catalog
  tooling, docs/format and test scripts. This port's `build_armv7.sh` /
  `build_aarch64.sh` call a sibling checkout of that repo.
- The upstream `tools/html_art/fonts/` bundled fonts are used by the skin
  previewer under the SIL Open Font License (see that folder's OFL.txt); font
  binaries are not redistributed here.

## inmusic-software/mpc-plugin-builder-sdk

- https://github.com/inmusic-software/mpc-plugin-builder-sdk - MIT License
  (Akai Professional / inMusic). Akai's official MPC Plugin SDK.
- Used for: the MPC OS 3.10.1+ native plugin folder format (`plugin.json` naming the `.so` with
  `file32`/`file64`, `uid`, `format: vst2`, etc.)
  and SDK-style packaging/validation as implemented by the OpenMPC tools.
  No SDK source code is vendored in this repository.

## inmusic-software/mpc-sdk

- https://github.com/inmusic-software/mpc-sdk - inMusic's public MPC SDK /
  controller-mode MIDI documentation (docs and maps, not plugin code).
- Used as reference for control-surface/LED protocol details (button notes,
  LED CC values) in the companion MPC controller tool; not required to build or
  run this plugin. Credit to inMusic / Akai Professional for publishing it.

## inmusic-software/az0x-open-source

- https://github.com/inmusic-software/az0x-open-source - inMusic's GPL source
  compliance archive for the MPC/Force firmware.
- Used as a read-only reference for platform/hardware facts while documenting
  the port; no code is taken from it into this plugin.

## Reverse-engineering and build tools used (not distributed)

- **Ghidra 12.2** - NSA's software reverse engineering suite
  (https://github.com/NationalSecurityAgency/ghidra, Apache License 2.0), used
  to analyse/disassemble the original 32-bit `Baglama+.dll` (with the **REA**
  provider).
- **REA / rea-agents 7.1.0** (https://github.com/morluto/rea, MIT License),
  https://rea.tools - Reverse Engineering Assistant CLI/MCP used to drive
  Ghidra analysis and decompilation of the original plugin for interoperability.
- **Python 3**, **pefile** (MIT) and **capstone** (BSD-3-Clause) - binary
  metadata/disassembly probes used while reverse engineering.
- **Zig** (zig cc cross-compiler, MIT) for the armv7/aarch64 builds.
- **Python 3**, **Pillow** (HPND) and **Playwright/Chromium** used by the
  upstream skin/preview tooling; not bundled in the plugin.
- **Zlib/MIT-style licenses** of any upstream helper scripts remain those of
  their authors in open-mpc/mpc-vst-plugins.

None of these tools are redistributed in this repository or in the plugin;
they were used only for analysis, reverse engineering and building.

## Original VST2 interface

VST is a trademark/interface of Steinberg Media Technologies GmbH. This project
uses a hand-written minimal VST2 ABI wrapper (from open-mpc/mpc-vst-plugins);
no Steinberg SDK code is included.

## Port author

- Port, engine extensions (makam tuning, tremolo, reverb, tone shelves,
  presets, skin), reverse engineering notes and tests: Diogo Leiria
  ("Leirrhea"), 2026. MIT-licensed, see LICENSE.

If you use or redistribute this plugin or a modified version, keep the credit
to Safwan Matni for the original Baglama+ and its sounds, and keep this file and
LICENSE with it.
