# Velvet FM

An unofficial firmware for the M-VAVE FM-1: a dark FM synth and an ambient machine in one.

Current version: **0.7.0**

## About

Velvet FM is my own firmware for the M-VAVE FM-1, inspired by the moods of David Lynch and Angelo Badalamenti. When you switch it on, a red velvet curtain parts and you step into the first of 21 animated views.

**The sound.** At its heart is six-operator FM synthesis in the DX7 format. There are 21 sounds: eight slow ambient ones and thirteen darker ones. They run through chorus, echo, reverb, tape and dust. Every view also has its own background sound, or "room". These are all generated live on the synth. Nothing is a recording.

## Two modes

Hold **HOME** for about a second to switch. Each mode remembers its own sound.

- **SYNTH** is a regular synth: one key, one note. The background is silent until you turn up ALGORITHM.
- **AMBIENT** lets one key light a whole chord that grows and stays. Press the same key again to put it out, or another key to move on. Hold a key and the chord swells. After about a second, the synth answers with a few notes of its own.

### Ways to play in AMBIENT

Press **SEL** to step through them, or hold SEL to put everything out.

- **ONE CHORD:** one chord at a time
- **STACK:** up to four chords on top of each other
- **MELODY:** single notes over whatever is already lit

### The Drift

Press **PLAY**, then play some notes. The synth remembers the last eight and brings each one back at its own pace, so the pattern keeps shifting. **REC** locks the memory. Hold REC to clear it.

### The views react

Leave the synth alone for about eight seconds and things start to happen in the picture and the room.

## Controls

| Control | What it does |
| --- | --- |
| SELECT | Change view and room |
| PRESETS | Change sound |
| ALGORITHM | Background level. On the EDIT and GLO pages it selects the FM algorithm |
| Four knobs | Tone, space, motion and echo on the home page, other settings on the other pages |
| FX, ENV, LFO, EDIT, GLO | Shape the sound, down to each FM operator |
| SEQ | Settings for the room and the drift, plus keys, touch and tape in AMBIENT |
| ARP | Up, down, or back and forth |
| SAVE | Press to save. Hold to bring back the original sound and settings |

Velvet FM also responds to MIDI. In AMBIENT, aftertouch or the mod wheel makes the chords swell.

## Installing

> **At your own risk.** Installing unofficial firmware can leave a synth unable to start. Make a full backup first, and make sure you have a way back.

Velvet FM is made for the first FM-1, with the Puya flash chip (0x856014). It has not been tried on any other version.

1. Back up your FM-1 and keep the original M-VAVE firmware at hand.
2. Download `velvet-fm-0.7.0.fwsc` from **Releases**.
3. Connect the FM-1 directly to the computer with a USB data cable and close other programs that use MIDI.
4. Open M-Flasher, choose the file and review the plan. The boot area (00-03) must not be included.
5. Do not touch the cable or the synth until it has finished.

**Your sounds and settings.** Velvet FM cannot read what other firmware has saved, and as soon as you change something it saves by itself, over the last part of the flash (from 0xFC000), where other firmware may keep its own. Back up first if you want to go back to it.

**If it does not start** and m-bootloader is installed: switch the FM-1 off, connect USB, and hold REC for about five seconds while switching it on. M-Flasher should then find it, and you can install another firmware.

## Building

You need Docker, or Rancher Desktop.

    ./fm1 dev      the emulator, on http://localhost:8000
    ./fm1 build    builds the firmware package. This does not touch the synth

Notes about the code are in [NOTES.md](NOTES.md).

## What it is built on

Velvet FM is built on [foma](https://github.com/konsumer/foma), an open-source framework for making FM-1 firmware. foma in turn builds on [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita (Hügelton Instruments), with work from [SLOOP](https://github.com/isod89/sloop-fm1), [Dinghy](https://github.com/zvenson/dinghy) and [X0X](https://github.com/charlesvestal/fm1-x0x).

The envelopes and tables in the sound engine follow Google's open-source msfa. The chord playing was inspired by FRASIL and Aurora, but the code for it is our own.

## How it was made

The idea, direction and decisions are mine. The code was written with Claude and ChatGPT, and the pictures were made with ChatGPT.

## Licence

The code is licensed under GPL-3.0-only. See [LICENSING.md](LICENSING.md) for the details and third-party material.

This is a personal project, not made or endorsed by M-VAVE. "M-VAVE" and "FM-1" belong to their owners.
