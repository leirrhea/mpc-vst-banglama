# Baglama+ for Akai MPC

An Akai MPC (MPC OS 3.x VST2 plugin) port of **Baglama+**, the freeware
SynthEdit instrument by **Safwan Matni**, extended for standalone use with
AEU 53-TET makam tuning, smooth tremolo, reverb, tone shaping, presets and an
HTML skin for the MPC touchscreen.

> Original instrument, sound design, samples and concept: **Safwan Matni**
> (`Baglama+`, Copyright (c) 2003). Ported and shared with his permission
> (2026-12-17) — free for people to make music with; keep the credit.
> Unofficial; not affiliated with or endorsed by Akai Professional / inMusic.

Current release: **1.0.0** (first public stable release, verified on MPC One+ Gen1).

## Features

- 12 original quarter-tone note switches (fixed to -50 cents), Attack/Decay/
  Sustain/Release, Output Level (Input 2) and Pitch Bend Range, plus seven
  appended engine controls: **Makam**, Tremolo Rate, Tremolo Depth, Reverb Mix,
  Reverb Size, Body, Bright.
- 14 AEU 53-TET makam scales + Off: selecting a makam maps white keys from its
  tonic to the seven scale degrees, snaps black keys to the scale, and tunes the
  scale at comma positions. Original note switches are disabled while a makam is
  active (per-makam info panels show the scale notes and cents).
- Six raw 29 kHz SoundFont samples played through an 8-tap Hann-windowed-sinc
  interpolator with the fitted 0.9812 output trim, a real ADSR envelope,
  continuous-phase tremolo, Freeverb-style stereo reverb, Body/Bright shelves.
- 8 `Sound: ...` presets in the MPC PRESET menu change every Q-Link except **Makam**
  (Volume, PB Range, ADSR, Reverb, Size, Body, Bright, Tremolo Rate/Depth) while leaving the
  selected makam and the 12 note-flat switches untouched (select the makam with the Makam
  Q-Link/popup; there are no separate Makam presets). One `BAGLAMA+` skin tab with the
  original-style LED switches, blue faders, Makam popup and chrome knobs.

## Screenshots (MPC One+)

Default page (12 note-flat switches, six faders, MAKAM popup and six effect knobs):

![Baglama+ on the MPC - default page](docs/img/baglama-mpc-default.png)

Makam selection popup (Off + 14 AEU 53-TET makams):

![Baglama+ MAKAM popup](docs/img/baglama-mpc-makam-list.png)

Hicaz (A) selected: the note-flat buttons are replaced by the scale panel with the seven
degrees in 53-TET and cents offsets from 12-TET:

![Baglama+ Hicaz (A)](docs/img/baglama-mpc-hicaz.png)

## Install (prebuilt)

MPC OS 3.10.1+: copy the `OpenMPC - VST - Baglama+` folder from the release
package into `<drive>/VST2 Plugins/` on the MPC and restart. The folder holds
`plugin.json`, `baglama.so` (Gen1 armv7), `baglama64.so` (Gen2 aarch64),
`version.xml`, `Plugin Skins/`, `LICENSE` and `CREDITS.md` (the release zip also
adds `plugin-meta.xml` and `mpc-plugin.json` for the installer/catalog). On older
firmware copy the folder into `Synths/` (zip install script does this).

MPC loads the plugin binary when it starts: after copying or updating the folder, **restart the MPC**
so the 8 `Sound: ...` programs appear in the PRESET menu (until then a stale mapped
library can leave it showing only a generic `Default`).

**Verified on MPC One+ (Gen1, armv7) only.** The Gen2 (aarch64) build for
MPC Live III / XL / One+ Gen2 / Key 37 Gen2 is cross-compiled and ELF-checked
but untested on Gen2 hardware.

## Updating and Q-Link changes

- To update a plugin on a device, install the new zip (or replace the plugin folder)
  and restart the MPC if requested.
- **After replacing the plugin on a running device, remove and re-insert Baglama+ on
  any track that uses it** so the host loads the new binary.
- **If a release changes the Q-Link knob layout or assignments, existing projects keep
  the old Q-Link map/state.** After updating, replace the Baglama+ plugin on every
  affected track in existing projects (remove it and add a fresh Baglama+ instance), or
  recreate/re-save the project, then check the Q-Links in **Screen** mode. Fresh
  projects pick up the new `Q-Links.json` immediately.
- Current Q-Link layout: Bank 1 = Volume, PB Range, -, -; Bank 2 = Attack,
  Decay, Sustain, Release; Bank 3 = Makam, Reverb, Rev Size, -; Bank 4 = Body, Bright,
  Tremolo, Trem Depth. See `docs/REVERSE_ENGINEERING.md` in the build repo for history.

## Build from source

The build/skin/release tooling lives in the OpenMPC build repo
(`https://github.com/open-mpc/mpc-vst-plugins`); keep it as a sibling checkout:

```
../mpc-vst-plugins      # open-mpc/mpc-vst-plugins checkout (tools/, wrapper/)
mpc-vst-banglama        # this repo
```

```
bash build_armv7.sh        # armv7 (Gen1) + portable folder
bash build_aarch64.sh      # aarch64 (Gen2) + updates portable folder
```

`MPC_VST=/path/to/mpc-vst-plugins` overrides the sibling location. Needs Zig
(tested 0.17.1) on PATH and Python 3; see `../mpc-vst-plugins/docs/RELEASING.md`
for the full release/skin workflow. Offline host tests use the upstream
`tools/test_port.sh`.

## Credits and licences

See [`CREDITS.md`](CREDITS.md). Short version:

- Original instrument, sounds, concept and permission: **Safwan Matni** (c) 2003.
- Port code, engine extensions, skin and docs: **Leirrhea / Diogo Leiria**, MIT
  (see `LICENSE`).
- Shared build wrapper, VST2 ABI and skin/release tools:
  **open-mpc/mpc-vst-plugins** (MIT, (c) 2026 sd88me and contributors).
- MPC SDK folder format (`plugin.json`): **inmusic-software/mpc-plugin-builder-sdk**
  (Akai Professional, MIT), plus format details from `inmusic-software/mpc-sdk`.

No Akai software, DLLs, artwork or third-party samples are included; the
original Baglama+ binary is not distributed here. `src/samples.h` contains the
six samples converted from the original's SoundFont, included with the author's
permission and credited to him.

## License

MIT for the port code and docs, see `LICENSE`; the original Baglama+ instrument
and its converted samples remain the work of Safwan Matni and are used with his
permission. This project is not affiliated with or endorsed by Akai
Professional / inMusic.
