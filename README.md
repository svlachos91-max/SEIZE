# SEIZE

A 16-track MIDI sequencer for the **M-VAVE FM-1** that shows the whole song on one screen. Inspired by [SLOOP](https://github.com/isod89/sloop-fm1) and [Felucca](https://github.com/hugelton/Felucca).

**[Open the web page](https://svlachos91-max.github.io/SEIZE/)**: turn your MIDI files into songs, give them a voice, or try finished songs on your FM-1 (in English or French). **[Download SEIZE](https://github.com/svlachos91-max/SEIZE/releases/latest)**.

![The whole song](docs/img/screen-song.png) ![The notes](docs/img/screen-notes.png) ![The mixer](docs/img/screen-mix.png) ![The sounds](docs/img/screen-sound.png) ![The voice](docs/img/screen-voice.png) ![A filter](docs/img/screen-filter.png) ![A kit](docs/img/screen-drums.png)

- **One song, 16 tracks,** up to 12,000 notes and 1,365 bars, not patterns to chain. A loop anywhere in it to record over or to work on a passage.
- **Seven pages, a button each, four knobs a page. No sub-menus.** Two buttons go further when you press them again: `ENV` into the sound, `FX` to the voice. The knobs' names and values are always on the screen.
- **It plays by itself:** 32 notes at once, 79 sounds in 11 families, reverb, delay, chorus.
- **A synthesiser on every track:** two waves (or a recording), unison, FM, noise, drive, a resonant filter, two envelopes, vibrato, filter movement, glide. Start from any sound and change it: the track keeps its own.
- **34 drum kits:** two of recordings (a drum set, hand percussion) and SLOOP's 32 synthesised ones. Each drum can come from another kit, with its own tuning, length and level.
- **A voice:** record up to 98 seconds of it (silences are free) over the song, or import a recording of up to 170 seconds from the web page; the tracks you choose sing its words on their notes, through a 16-band vocoder. Or live, or a robot.
- **MIDI on 16 channels,** in and out over USB, in from the TRS jack; MIDI clock sent or followed. (The FM-1 has no MIDI out jack: what it plays goes out over USB, through a computer or a phone.)
- **MIDI files:** [a web page](https://svlachos91-max.github.io/SEIZE/midi/) turns them into a song and back (Chrome or Edge).
- **Undo**, a non-destructive pull to the grid, four songs kept on the FM-1.
- **The demo** is *Just to be* by Stéphane Vlachos (M00NΔ@RK): 7,983 notes on 16 tracks, and its words.

Tested on a real FM-1 and in RemoteFM1 (0.2.4). It is not an official firmware: install it at your own risk.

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
| - inside it: waves | `ENV` again | Wave 1 | Wave 2 | Its level | Its pitch |
| - colour | again | Unison | FM | Noise | Drive |
| - filter | again | Cutoff | Resonance | Envelope | Its time |
| - shape | again | Attack | Decay | Sustain | Release |
| - motion | again | Vibrato | Speed | Filter movement | Glide |
| - a kit's drums | `ENV` again on a kit | From which kit (a key picks the drum) | Tune | Decay | Level |
| Effects | `FX` | Room | Delay | Delay time | Chorus |
| Voice | `FX` again | How much this track sings | Words from: the take, live, a robot | Level | Size of the voice |
| - its tone | again | Low | Low mid | High mid | High |
| Songs | `SAVE` held | Song | MIDI in: the selected track, or channel = track | Clock: own, follow, send | All 16 tracks out on channels 1-16 |

## The voice

On the voice page (`FX` twice), `REC` records a voice and stops; hold it to erase (twice, to be sure). The FM-1 has no microphone: what you play to it from a computer over USB is what it hears (a microphone's sound sent to the FM-1 as the computer's output). In RemoteFM1, your browser's microphone. Then K1 chooses who sings: any track, and the sounds VOCODER and VOCODER CHOIR sing at once. A song keeps its voice when saved: behind its notes, or in one of two banks when it is a big one.

The last line of the songs page (`SAVE` held) is the web page: `SEL` shows its address and a QR code.

### Songs from the web page to the RemoteFM1 app

1. Load SEIZE 0.2.5 or later in the app (Android, iPhone, iPad).
2. On [the web page](https://svlachos91-max.github.io/SEIZE/midi/), tap **For the RemoteFM1 app**, download the `.rfm1state` file and open it with RemoteFM1.
3. In the app, open **States** and tap **Load** next to the song: it opens by itself. SEIZE's memory before it is kept in **Safety copies**.

The `.fm1save` files are for the RemoteFM1 site only (menu, SAVES, Import...).

From SEIZE 0.2.6, the page can also send straight to SEIZE inside the app: **Firmware**, **Open its editor**, once RemoteFM1's catalogue lists SEIZE with its page (`RemoteFM1Metadata.json`).

On the songs page, hold `REC` to erase a whole saved song, twice to be sure.

On the sound page, hold `SEL` and turn K1 to go from family to family.

## Build

Linux x86-64 or WSL2, with Python 3 (Pillow), Node and gcc:

```sh
git clone --recursive https://github.com/svlachos91-max/SEIZE.git && cd SEIZE
./base/tools/setup_toolchain.sh --only jieli,ac79-sdk
./tests/run.sh                         # tests, in the simulator
./build.sh --release 0.2.6             # app/build/seize-0.2.6.fwsc
./build.sh --rfm1 --release 0.2.6      # app/build/seize-0.2.6.rfm1 (needs Emscripten)
```

## Licence

GPL-3.0-only (`LICENSE`). Built on [fm1-base](https://github.com/charlesvestal/fm1-base) by Charles Vestal (MPL-2.0). The recordings in `assets/samples-cc0` are CC0 (Versilian Studios); `tools/sloop_samples.py` and `tools/sampleio.py` come from SLOOP and Felucca, as do the synthesised drums (`app/drums.inc`, `tools/sloop_drumkits.py`). The web page packs the RemoteFM1 app's states with LZFSE (`tools/lzfse`, Apple, BSD-3-Clause). The vocoder comes from [VOXBORG](https://github.com/svlachos91-max/VOXBORG) and CHOIR-1 by Alan Sapede (MIT). "Khered Pen" (`assets/khered-pen`), "Ellu Mallu (Instrumental)" (`assets/ellu-mallu`), "Following You Home" (`assets/following-you-home`), "Two Strangers, One House" (`assets/two-strangers`) and "Bonne route mon amour" (`assets/bonne-route`), the words of the last three too, five of the web page's songs to try, are by Stéphane Vlachos too. "In the Hall of the Mountain King" (`assets/mountain-king`) is by Edvard Grieg (1843-1907), from his own piano version, typeset by Coyau for the Mutopia Project (2013/12/07-1888, CC0); the arrangement for SEIZE is this project's. The demo song's MIDI files its sung melodies (`vocals-sung.mid`, `backing-sung.mid`, from the recordings) and its words (`vocals.vce`: levels of 16 bands, no sound), in `assets/just-to-be`, are by Stéphane Vlachos.
