# IKLwA

*by VoXTECH*

**A dark synth for the M-VAVE FM-1. Three voices, BASS, LEAD and DRONE, sinking into the TANK: a reverb that feeds on itself,
with the overdrive inside it.**

<a href="https://github.com/voxmnemonic/CUdGEL"><img src="docs/companions.png" width="720" alt="The Magic Maker of CUdGEL, the drums, and She Who Weeps of IKLwA, the synth, linked over Bluetooth"></a>

She is She Who Weeps. Everything that hurts in the world runs down to her, and she makes beautiful, deranged art of it. The clocks
you hear through the water belong to her brother, the Magic Maker, who keeps the time and will not say what he buried in it:
[CUdGEL](https://github.com/voxmnemonic/CUdGEL), the drum machine, for a second FM-1. Put them in the same room and they find
each other.

[![Latest release](https://img.shields.io/github/v/release/voxmnemonic/iklwa?label=latest%20firmware&color=eb1e28)](https://github.com/voxmnemonic/iklwa/releases/latest)
[![Build firmware](https://github.com/voxmnemonic/iklwa/actions/workflows/build.yml/badge.svg)](https://github.com/voxmnemonic/iklwa/actions/workflows/build.yml)
[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-blue)](LICENSING.md)

<img src="docs/art/brother.png" width="100%" alt="HER BROTHER COUNTS. SHE SINGS.">

## Cosmically intertwined

Two FM-1s. IKLwA on one, [CUdGEL](https://github.com/voxmnemonic/CUdGEL) on the other. They link over Bluetooth, with no cable
between them. He keeps the time. She fills it.

- **One clock.** Press PLAY on CUdGEL and they wake together: same tempo, new patterns on the same bar.
- **His pulse, her tide.** CUdGEL's kick can duck IKLwA, so the synth ebbs and swells around the beat.
- **One gesture, or two.** His punch-ins stay on the drums, or she joins in. Each IKLwA project chooses.
- **Two songs were written for them both.** BLACK MOTOR and GRAVE WEIGHT are already inside.
- **They talk.** Leave HOME open on both and watch. You are not part of the conversation.

<img src="https://raw.githubusercontent.com/voxmnemonic/CUdGEL/main/docs/screens/talk.png" width="240" alt="CUdGEL's HOME while linked: the Magic Maker says SISTER. WHAT DID THE WORLD BRING?"> <img src="docs/screens/talk.png" width="240" alt="IKLwA's HOME while linked: She Who Weeps says I CAN HEAR YOUR CLOCKS UNDER WATER.">

> **HIM:** SISTER. WHAT DID THE WORLD BRING?<br>
> **HER:** ALL OF ITS PAIN. I MADE IT SING.<br>
> **HER:** I CAN HEAR YOUR CLOCKS UNDER WATER.<br>
> **HIM:** GOOD. I LEFT THEM ON FOR YOU.

**To join them:** put the latest release on both and switch them on, with no phone or computer connected to IKLwA over
Bluetooth. Hold **EDIT** and press **GLO** on CUdGEL, and wait for LINKED. [More about the link](docs/HOW-TO-PLAY.md#with-a-drum-machine).

**Only one FM-1?** The world brings her enough to work with. IKLwA is a complete synth by itself, and it follows any drum
machine's clock over MIDI.

<a name="get-it"></a>

<img src="docs/art/sink.png" width="100%" alt="SINK A LITTLE. THEN A LITTLE MORE.">

## Go under

| | |
|---|---|
| **Try it, no FM-1 needed** | [Run it in the FM-1 browser emulator](https://joakimeriksson.github.io/fm1-emu/?package=https://raw.githubusercontent.com/voxmnemonic/iklwa/iklwa-release/IKLwA-FM1.fwsc&name=IKLwA&mhz=200) |
| **Download the firmware** | [Releases → Latest](https://github.com/voxmnemonic/iklwa/releases/latest): the `.fwsc` file under *Assets* |
| **Learn to play it** | [How to play it](docs/HOW-TO-PLAY.md) |

> [!WARNING]
> IKLwA **has not been confirmed on every FM-1 hardware revision**. Back up your FM-1 before you flash. Flashing custom firmware
> is at your own risk.

<a name="whats-in-it"></a>

<img src="docs/art/darker.png" width="100%" alt="NOTHING ENDS. IT ONLY GETS DARKER.">

## What's under the veil

<img src="docs/screens/face5.png" width="200" alt="HOME: She Who Weeps speaks to the bluebird"> <img src="docs/screens/table.png" width="200" alt="LEAD's wavetables"> <img src="docs/screens/tank.png" width="200" alt="The TANK, filling"> <img src="docs/screens/mixer.png" width="200" alt="The mixer: a row of spears">

- **BASS:** three oscillators into a four-pole ladder filter, in the style of the Model D. The floor is further than it was.
- **LEAD:** a wavetable synth. Twelve tables, a path that crawls through them as the pattern plays, and a low, band, high, notch
  or peak filter.
- **DRONE:** four FM layers stacked in fifths, octaves or something worse, drifting and breathing.
- **The TANK:** chorus into a feedback reverb. Overdrive it, freeze it, drown the whole mix in it, or drag it down by octaves.
  Past one hundred it feeds itself.
- **WAIL:** hold it and a track climbs an octave into the swelling TANK. Let go and it falls back onto a hard hit.
- **Distortion on every track,** six kinds, and ducking that pumps on every beat or follows a drum machine's kick.
- **A sequencer that remembers:** 16 patterns of up to 64 steps, each with its own sound and effects that change with it. Each
  track has its own length, and there are ratchets, accents, pitch bends, a sound lock on any step, song mode and two LFOs a track.
- **Recording:** play the white keys and your notes land in the pattern, as long as you held them.
- **18 built-in sounds,** six a track, and room to bury your own.
- **Five stock projects,** none of them kind: BLACK MOTOR (147 BPM) and GRAVE WEIGHT (104 BPM), made to play with CUdGEL's
  projects of the same names, and FUNERAL TOLL (a slow march), BODY COUNT (150 BPM) and NO LIGHT (a wall of noise), which need no one else.

<img src="docs/art/hold.png" width="100%" alt="HOLD THE NOTE UNTIL IT HOLDS YOU.">

## Put it on an FM-1

This part is plain, because it matters.

IKLwA installs like any FM-1 firmware file, for example with [M-Flasher](https://jvitkauskas.github.io/m-apps/flasher/), a free
community flasher for Windows, macOS and Linux.

1. Connect the FM-1 with a USB **data** cable and switch it on. In M-Flasher, click **DOWNLOAD MODE**.
2. **Back up first:** **BACKUP FULL FLASH**, then **SAVE FULL BACKUP**. That file is your way back.
3. **FLASH FIRMWARE**, **CHOOSE FILE**, and pick the IKLwA `.fwsc`. **REVIEW & FLASH**, then write. Don't unplug until it is done.
4. Unplug it, switch it off and on, and press **PLAY**.

**Updating** is the same with the new file, and your projects and sounds stay. SAVE your work before you flash. The boot screen shows the
version.

**Going back to stock:** in M-Flasher, **RESTORE FULL FLASH** and pick your backup, or flash M-VAVE's own `.fwsc` from
[m-vave.com](https://www.m-vave.com/product?id=fm-1) the same way as above.

CUdGEL's [install guide](https://github.com/voxmnemonic/CUdGEL/blob/main/docs/INSTALL.md) has the same steps in more detail, with
troubleshooting.

<img src="docs/art/water.png" width="100%" alt="THE WATER REMEMBERS EVERY NOTE.">

## Before you let her in

- **Nothing saves by itself.** The water remembers. The FM-1 does not. Press SAVE before you switch it off.
- **Saves live where the stock firmware keeps its samples,** so saving overwrites some of those. Your backup brings them back.
- **Newer FM-1s** (M-VAVE logo on the front) have a different flash chip. If yours is one, please
  [say how it goes](https://github.com/voxmnemonic/iklwa/issues).
- **Don't upload samples with M-VAVE's workbench** while IKLwA is installed: that overwrites your saves.

<img src="docs/art/singing.png" width="100%" alt="SHE WAS SINGING BEFORE YOU CAME IN.">

## If she stops singing

Tell us in an [issue](https://github.com/voxmnemonic/iklwa/issues): which build you have, and what was on the screen.
To build her yourself: [Building and testing](docs/BUILDING.md). What changed: [Changelog](CHANGELOG.md).

Copyright (C) 2026 Vox (VoXTECH), GPL-3.0-only with the FM1 SDK linking exception, on M-VAVE's
[fm1_open](https://github.com/M-VAVE/fm1_open). [What comes from where](LICENSING.md). Not affiliated with or endorsed by M-VAVE.
M-Flasher is by Julius Vitkauskas and the FM-1 emulator by Joakim Eriksson.
