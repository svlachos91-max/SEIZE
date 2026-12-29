#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# app/demo.inc from the MIDI files of "Just to be" (assets/just-to-be)
cd "$(dirname "$0")/.."
D=assets/just-to-be
python3 tools/midi2song.py "${1:-app/demo.inc}" "JUST TO BE" \
 "$D/drums.mid|DRUMS|LIVE KIT|96|50|12|0|0|50" \
 "$D/percussion.mid@k|PERC|LIVE KIT|84|62|30|8|0|50" \
 "$D/bass.mid|BASS|FINGER BASS|72|50|4|0|0|58" \
 "$D/percussion.mid@11|MALLETS|VIBES|64|66|34|20|0|50" \
 "$D/keyboard.mid@4|E PIANO|E PIANO|58|40|24|8|30|66" \
 "$D/keyboard.mid@50|KEYS|WARM PAD|60|58|30|0|20|66" \
 "$D/synth.mid@46|HARP|HARP|60|66|30|26|0|68" \
 "$D/synth.mid@89,50|PAD|AIR PAD|64|50|36|0|30|68" \
 "$D/strings.mid|STRINGS|STRING SECTION|66|42|40|0|30|68" \
 "$D/guitar.mid@30|GUITAR|DRIVE GTR|68|26|18|12|0|68" \
 "$D/guitar.mid@16|ORGAN|ORGAN|56|74|22|0|30|56" \
 "$D/brass.mid|BRASS|BRASS|70|70|30|0|0|62" \
 "$D/woodwinds.mid|FLUTE|FLUTE|74|34|38|18|0|50" \
 "$D/fx.mid|FX|SWEEP|64|50|50|36|40|60" \
 "$D/vocals-sung.mid|VOCALS|VOCODER|82|50|34|22|0|50|100" \
 "$D/backing-vocals.mid|BACKING|CHOIR AH|78|50|44|10|50|64|20"

# what the vocal says, as the vocoder heard it (tests/voice_tool.c made it from the song's vocal track)
python3 tools/voice2inc.py "$D/vocals.vce" app/demo_voice.inc
