# Velvet FM

Firmware for the M-VAVE FM-1, built on [foma](https://github.com/konsumer/foma). For Markku's own use.

0.7.0 has run on his FM-1 since 27 December 2026, and he says it works well. Before that it ran 0.5.2 (installed with M-Flasher). 0.6 was
never installed on its own. A new version goes on the synth only after his clear yes.

    ./fm1 dev      the emulator, on http://localhost:8000 (needs Docker)
    ./fm1 build    also checks and packs it for the chip. This does not touch the synth

## The synth it is for

The first FM-1, with the Puya P25Q80 flash chip (JEDEC 0x856014). `platform/hal/fm1_flash.h` accepts that one and the newer
UC25HQ80 (0xB36014). The platform folder is foma's, unchanged. The update loader writes only the app area and never the boot head.
Identity: FM-1_55 and the minor version's last digit, so 0.7 is FM-1_557 and 1.0 will be FM-1_550. The first 0.7.0, the one on the synth, was
FM-1_947. Never the same as BARRENS (FM-1_95).

## What is where

- `src/engine.h` the sound: six operators in DX7 format, drums, effects. Whole numbers only
- `src/ambient.h`, `src/ambient_sounds.h` 0.4: the rooms, the drift and eight ambient sounds (below). Runs in audio()
- `src/touch.h` 0.5: the way of playing (below). Runs in loop()
- `src/band.h` the groovebox. Still written there but no longer called
- `src/pic.h` unpacking and drawing the pictures, a strip of 24 rows at a time
- `src/night.h` opens and runs every view. The Road and The Corridor are still written there but are no longer called
- `src/places.h`, `src/mill.h` the ten places by ChatGPT (below)
- `src/stage.h`, `bedroom.h`, `rabbits.h`, `cinema.h` the films: what moves. `src/scene_*.h` their packed pictures
- `src/scenes.h` what comes next. The old eight places and the man out walking are still written there but are no longer called
- `src/main.c` the panel and the pages
- `src/art_data.h`, `src/tables.h` made from the web version by `tools/assets.py` and `tools/tables.js` (their paths are written in them).
  0.3: `tools/trim.py` then took out the singer, the waitress, the porter, the neighbor, the telephone and all close-ups

Sending the whole screen takes 80 ms, so nothing may change all of it: the camera stands still, and only strips and rows that differ are
drawn and sent (`add_up` in pic.h, the end of `loop` in main.c). That gives 20 to 30 pictures a second. A new effect that touches every row
brings the stutter back.

If a block of sound takes more than 4.5 of its 5.8 ms, the firmware plays fewer notes at once instead of crackling (`vmax`, band.h).

## Before a first try on the synth

1. `./fm1 build` must pass: the size (the limit is 567 KiB, 0.3 with films and the ten new places is reckoned to be about 470, not built for the chip yet), no floats, no address in the chip's ROM.
2. Keep M-VAVE's V15 file at hand, and know the way back: m-bootloader, which is on his synth. USB cable in with the synth off, hold REC about
   five seconds while switching on, and M-Flasher finds it. Only that REC mode is tested (27 December). Going from Velvet back to V15 or
   to 0.5.2 has NOT been tested. OCT- at power-on is a rescue inside Velvet itself: it does not help if Velvet does not start.

## The night (0.3)

One world of views, one man left: the one with the case. Our own rooms and our own music, in the mood of Lynch and Badalamenti, no copies
of known scenes, figures or melodies. The plan: The Road, The Lawn, The Corridor, The Stage, The Diner, The Mill (black and white), The
Pines, and The Room, where everything leads. The first and the third are here.

- A view is 240 x 240 numbers in `big` (57.6 KB, in the pool, shared with the places). 16 ramps of 16 levels. The light is in the palette
- Minor turns the light cold, major warm (`mood`). Kick and hits move the lamps, the tempo the car
- The Road: silence 5.5 s the lamps fail, 7 s he is there, 15 s he is nearer. Only rows 60 to 180 change: 40 ms to send
- The Corridor: silence 2.6 to 6.5 s the lamps die, 11 s he is there, 20 s he is nearer. A new door is open every time you come back
- The corridor is worked out a strip at a time in the dark (`todo`). If the synth is slow, the dark lasts longer, and nothing else happens
- Not measured on the synth: how long a strip takes. If the road is slow: fewer trees (`road_things`), or half the hashes in `road_rows`

## Chord keys (0.3.1)

One finger strikes the chord at once. Keys that come with it or later only colour it (`recolour` in band.h): new notes sound, gone ones
stop, nothing is struck twice. If the old root is let go within 0.4 s of a new key, that is a change, and the new chord is struck the same
moment. A chord struck less than 0.6 of a step before the beat is not struck again by the beat (`hush`).

## The watchmen (engine.h, `watch`)

Notes add up: five of them were 2 to 4 times too loud and were cut off three times (echo, tape, output). On the synth too, not only in the
emulator. Two gains, before the chorus and before the tape, turn that down at once and let it up in under a second. A note by itself is what
it was, sample for sample, in 63 of 65 tries (sounds 6 and 7 on the lowest key: a difference of -45 and -36 dB). Several notes: about 3 dB lower.

## The films (0.3, 26 December, the pictures by ChatGPT)

Eleven stored views, SELECT 2 to 12: The Stage, The Bedroom, Rabbits, Ben, Dorothy, Double R, Red Room, Henry, Gordon, Alvin, Frank. Then the
eight places, 13 to 20. The sources (art, masks, scene_pack.py) are in Velvet_FM_Cinema_v2.zip. These do show known scenes, figures and faces,
unlike the plan above: for his own synth only, not to be shared.

- Opening one unpacks 57.6 KB into `big` in one go, between two pictures. Red Room does it twice, in the dark. Measure this on the synth first
- `pa1` holds the figures of The Stage, The Bedroom and Rabbits
- `hands_on` (night.h) says if somebody plays: a key, a MIDI note, or a chord kept by HOLD. A loop that plays by itself is not somebody, so
  the silence goes to work while it runs. The Road, The Corridor and The Stage listen to the sound (`se.on`) instead
- Not touched: engine.h, band.h, tables.h, art_data.h, the platform

## The ten places (0.3, late 26 December, pictures and code by ChatGPT)

They replace The Road, The Corridor and the old eight places. SELECT 0 The Station, 1 The Lift, 13 The Diner, 14 The Falls, 15 The Room,
16 The Lighthouse, 17 The Lawn, 18 The Pines, 19 The Mill, 20 The Pool. From Velvet_FM_03_Claude_10.zip (art, masks, tests).

- `sh.who` is now 0 to 20 for every view, so all of them go through `the_night`. `sh.place` only counts the last eight
- All ten listen to `hands_on`: HOLD keeps the light on, letting go starts the silence
- The Pool borrows the man from The Pines (`PINES_SPR_Z`): keep them together
- One change to the delivered code: `station_row` fades the dark in the reflection, which showed as a box
- `ART` in art_data.h (100 034 bytes, the old pictures) is referred to only by code nobody calls. Both gcc and clang leave it out. Check
  that the build for the synth does too: `ART` must not be in the symbol list

## The ambient synth (0.4, night of 26 December). A TEST, instead of the groovebox

- A room for every view, 21 of them (`ROOM` in ambient.h): a wide noise, a narrow noise that moves in its own way, a hum of four partials
  and small far sounds (`SND`). All worked out live, nothing recorded, our own sounds. It fades out and in when the view changes
- SEQ 1, THE ROOM: LEVEL, TONE, UNREST, SILENCE. SELECT here changes only the sound (`G.lock`). ALGORITHM is the level, on every page but
  EDIT and GLO
- SILENCE: let go and the room grows for nine seconds, a note a semitone up comes in, and one sound (`om`) answers at `at`, timed to
  what the picture does. `hands` is the same `hands_on` as the pictures use, so HOLD keeps it all still
- SEQ 2, THE DRIFT: PLAY remembers the eight last notes. Each returns with a period of its own (`PR`), so the pattern never repeats. REC locks
  the memory, REC held forgets. A returning note never takes a voice from the hands, and does not count as somebody playing
- SEQ 3, THE TAPE: DUST, TAPE, SPACE and BLOOM (the reverb an octave up, back into itself. Above `fx_bloom * 400` in engine.h it feeds back for ever:
  it is 180)
- HUM FOLLOWS: the hum slides to the pitch class of the lowest note held
- PRESETS: 8 ambient sounds (tools/mkpatch.py makes them), then the 13. The 13 give the same samples as in 0.3, room and bloom off
- engine.h, changed: a stolen voice fades in one block, drifting voices are stolen first, `room_l/r`, the bloom, au_peak hears only the player
- Cost in the emulator: a room is about two and a half voices. The chip is not measured. `vmax` takes voices away if it is too much
- The pool: 8 KB more for the bloom (measured for the chip on 27 December, see below)
- To go back to the groovebox: 0.3 is a page of its own

## The touch (0.5, night of 26 December). Inspired by FRASIL and Aurora, all code our own

- `src/touch.h`. Up to four chords (`ch`), the notes they add up to (`ln`). A press lights, the same key puts out, another takes over
- SEL: ONE CHORD, STACK, MELODY (as in 0.4, on top of what is lit). SEL held: all out. HOLD of 0.4 is STACK with CHORD at 1 note
- At most `vmax - 3` notes are lit. Too many: every chord gets thinner, down to root and fifth, then the oldest goes out
- `chord_on`: root, fifth, third, seventh, ninth, wide, always out of the scale, never two notes a semitone apart
- `lit_patch` (lit_out, main.c): the sound of the moment with slow attack (GROW) and release (FADE), and a sustain, so that all 21 can lie there.
  The patches themselves are not changed. In MELODY, chromatic, the 21 sounds give the same samples as 0.4 (room, bloom, answers off)
- Longer than 350 ms is a hold: `sw_note`, `swelling` (ambient.h): carriers 8 dB, modulators up, the filter opens. MIDI: aftertouch or CC 1
- `LIT_T`, `ANS_T` in ambient.h: levels by measurement, a chord about -26 dB, swollen about -21. A new sound needs numbers there
- The answer (`answering`): 1 to 7 notes after about a second, out of the chord, and now and then again. In quick sounds with their own voice,
  else the patch GLASS SNOW. It never takes the last two voices
- `Q_WAKE`: one of the room's sounds, 1.5 to 3 s after a press. ROOM at 50 % or more: every time
- Scale and key: SEQ 1. Melody, MIDI and the notes that come back are put right too. ALL MIN and ALL MAJ are chromatic
- `hands` is now: a key down, or anything touched in the last 8 s (`CALM`). A lit chord does not hold the silence back
- 0.4's saved memory is read and kept (OLD_SIZE)
- Tested: 16 simulated minutes of random playing with address and undefined-behaviour checks, no note left hanging, 33 660 chords
  without a note outside the scale. Nobody has listened. Not built for the chip, its RAM is not counted for 0.5

## BOB in The Bedroom (0.5.1)

- With a chord always lit, and a touch at least every eight seconds, he never came. Now The Bedroom keeps its own time (`br_ms`), silence or not
- 0.5.2, earlier: hands 3 s after the view opens, face from 8 s, all the way up 16 s, grin 19 s. When he has been up a while (`BR_TOP`), the next key sends him down in 3 s
  and he waits `BR_WAIT` before he starts again. His breath in the room (`pic_q`, ambient.h) follows him
- The other views still wait for the silence: eight seconds without a touch

## The first build for the chip (27 December, his Mac, Rancher Desktop)

- It did not fit: the pool was 11 504 bytes too full. The hand count had missed 15 360 bytes of the platform's own
- `wbl` and `wbr` (the tape, engine.h, 16 KB) went from POOL to RAM. One minute in the emulator is the same, samples and picture
- Now: code 467 of 567 KiB, RAM 68 of 96 KiB, pool 331 of 336 KiB (339 184 of 344 064 bytes). All checks of build.py passed, `ART` is left out
- The package was built, NOT installed. Speed on the synth is still not measured
- A new buffer: put it in RAM, about 28 KB are free there, 5 KB in the pool

## SYNTH and AMBIENT (0.6, 27 December). His choice: two clear ways

- HOME held for 0.8 s goes from one to the other (`go_way`, main.c). A short HOME now acts when it is let go
- SYNTH: a key is a note, in every key (`snap` leaves it alone), no answers, no dust, no bloom, and the room has a level of its own
  (`s_level`), 0 from the start. ALGORITHM turns it up. SEQ has two pages: THE ROOM and THE DRIFT. SEL only says how to get to AMBIENT
- AMBIENT is 0.5.2 exactly: with the same memory, 1500 random steps give the same samples
- Each way keeps its own sound, DINER KEYS and SLOW DUSK to begin with. All 21 sounds are there in both
- Kept in the three spare bytes of `mem` (way, other, s_level), so what he saved in 0.5 is read. It wakes up in the way that was last;
  never chosen: SYNTH
- Tested: both ways, the change with keys down, 9000 random steps with address and undefined-behaviour checks. Not built for the chip yet

## The intro (0.7, 27 December). His wish: something fitting when it is switched on

- On his synth since 27 December: works well, he says. Speed on the chip is still not measured
- `src/intro.h`. Black, a lamp finds a red velvet curtain, VELVET FM and the way it wakes up in, and the curtain parts on the first view. 7.3 s
- Any key, button, knob or MIDI note ends it at once, and counts as usual (`in.on`, loop). The chord is gone in a tenth of a second or two
- The chord is `intro_block`, D minor nine in plain sines, after the room, before the effects. It takes no voice and stops for good when it is over
- All worked out live, our own: no film picture in it. The view behind waits (`sh.t0`) until the curtain moves
- 0.6 was built for the chip the same day (468 KiB, RAM 68, pool 331, all checks passed), never installed. 0.7 is 0.6 and the intro
- Tested in the emulator: the intro to its end, ended by a key and by HOME, waking up in both ways, eight random runs with address and
  undefined-behaviour checks that begin at different moments of it. From 12 s on the sound is that of 0.6 but for the last few steps of the tail

## Ready for The Firmware Hub (27 December). Sent in once with the first 0.7.0, not listed

- The hub refused FM-1_947: 940-949 belong to Bytemania. FM-1_557 was free in its own check on 27 December
- `velvet-fm-0.7.0-id557.fwsc` is NOT a new build. It is the released 0.7.0 file with two characters changed (947 became 557, the app at 0x1a5bb
  and the package's marker) and the checksums made again with tools/fm1pkg_make.py. Changed back it is the released file bit for bit.
  sha256 a873f09d84f69da9adf4be4cd81d07827ce08d598a9bb501f77fbac071d49167. Not installed on a synth yet
- A build from this source gets the same identity (firmware.json)
- `fmhub.json` is the card's text. `verify` is the code the hub gave on 27 December, for this project. A new project may get its own. `docs/card.png` is Red Room, from the emulator (his choice, 28 December). The hub reads both from main every three hours, no release needed
- `LICENSES/` has the two texts that LICENSING.md refers to
- Still to do: a new public project with our own pictures and without this one's history, and the hub's tests on a real FM-1 with the very file
  of the release: from V15, from another firmware, away from Velvet to another firmware, the identity, and a cable pulled while it writes
- `docs/emu` is the emulator as a web page (GitHub Pages: branch main, folder /docs), without Install and Rescue. `python3 tools/emu.py` makes it
  again: run it after every change to the firmware. Markku chose on 28 December to put it up with the film scenes in it
