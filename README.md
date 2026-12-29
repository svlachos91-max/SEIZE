# SEIZE

A 16-track MIDI sequencer for the **M-VAVE FM-1** that shows the whole song on one screen. Inspired by [SLOOP](https://github.com/isod89/sloop-fm1) and [Felucca](https://github.com/hugelton/Felucca).

![The whole song](docs/img/screen-song.png) ![The notes](docs/img/screen-notes.png) ![The mixer](docs/img/screen-mix.png) ![The sounds](docs/img/screen-sound.png)

- **One song, 16 tracks,** up to 12,000 notes and 1,365 bars, not patterns to chain. A loop anywhere in it to record over or to work on a passage.
- **Seven pages, a button each, four knobs a page. No sub-menus.** The knobs' names and values are always on the screen.
- **It plays by itself:** 32 notes at once, 27 sounds (piano, basses, guitars, strings, choirs, brass, flute, leads, pads, two drum kits), reverb, delay, chorus.
- **MIDI on 16 channels,** in and out over USB, in from the TRS jack; MIDI clock sent or followed. (The FM-1 has no MIDI out jack: what it plays goes out over USB, through a computer or a phone.)
- **MIDI files:** the page in `docs/midi` turns them into a song and back (Chrome or Edge).
- **Undo**, a non-destructive pull to the grid, four songs kept on the FM-1.
- **The demo** is *Just to be* by Stéphane Vlachos (M00NΔ@RK): 8,002 notes on 16 tracks.

Early version: not yet tested on a real FM-1. Install at your own risk.

## The controls

**Always the same:** `SELECT` the track, `ALGO` the bar, `PRESET` the track's sound. The keys play the selected track.

| Button | Tap | Hold |
|---|---|---|
| `PLAY` | Play, stop | Back to bar 1 |
| `REC` | Record on the selected track (a bar counted in when stopped), over what is there | 1 s: clear the track, or its part in the loop |
| `SEQ` | Loop on, off | The loop starts at this bar |
| `ARP` | Undo; again: redo | |
| `SEL` | Mute the track. Notes page: write or delete a note. Songs page: open | Solo. Notes page: hold and turn K1, K2 to move a note |
| `SAVE` | Save the song | The songs page |
| `OCT-` `OCT+` | Octave | |

| Page | Button | K1 | K2 | K3 | K4 |
|---|---|---|---|---|---|
| Song | `HOME` | Bar | Zoom | Loop from | Loop length |
| Notes | `EDIT` | Time | Pitch | Length | Velocity |
| Sound | `ENV` | Sound | Brightness | Attack | Release |
| Mix | `GLO` | Level | Pan | Reverb | MIDI out channel |
| Tempo | `LFO` | Tempo | Grid | Tighten: this track pulled to the grid, 0-100 % | Click |
| Effects | `FX` | Room | Delay | Delay time | Chorus |
| Songs | `SAVE` held | Song | MIDI in: the selected track, or channel = track | Clock: own, follow, send | All 16 tracks out on channels 1-16 |

## Build

Linux x86-64 or WSL2, with Python 3 (Pillow), Node and gcc:

```sh
git clone --recursive https://github.com/svlachos91-max/SEIZE.git && cd SEIZE
./base/tools/setup_toolchain.sh --only jieli,ac79-sdk
./tests/run.sh                         # tests, in the simulator
./build.sh --release 0.1.0             # app/build/seize-0.1.0.fwsc
./build.sh --rfm1 --release 0.1.0      # app/build/seize-0.1.0.rfm1 (needs Emscripten)
```

## Licence

GPL-3.0-only (`LICENSE`). Built on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal (MPL-2.0). The recordings in `assets/samples-cc0` are CC0 (Versilian Studios); `tools/sloop_samples.py` and `tools/sampleio.py` come from SLOOP and Felucca. The demo song's MIDI files, in `assets/just-to-be`, are by Stéphane Vlachos.
