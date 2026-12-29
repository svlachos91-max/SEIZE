#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# app/demo.inc from the MIDI files of "Just to be" (assets/just-to-be)
cd "$(dirname "$0")/.."
D=assets/just-to-be
python3 tools/midi2song.py "${1:-app/demo.inc}" "JUST TO BE" \
 "$D/drums.mid|DRUMS|25|96|50|12|0|0|50" \
 "$D/percussion.mid@k|PERC|25|84|62|30|8|0|50" \
 "$D/bass.mid|BASS|7|72|50|4|0|0|58" \
 "$D/percussion.mid@11|MALLETS|3|64|66|34|20|0|50" \
 "$D/keyboard.mid@4|E PIANO|1|58|40|24|8|30|66" \
 "$D/keyboard.mid@50|KEYS|20|60|58|30|0|20|66" \
 "$D/synth.mid@46|HARP|11|60|66|30|26|0|68" \
 "$D/synth.mid@89,50|PAD|21|64|50|36|0|30|68" \
 "$D/strings.mid|STRINGS|9|58|42|40|0|30|68" \
 "$D/guitar.mid@30|GUITAR|5|68|26|18|12|0|68" \
 "$D/guitar.mid@16|ORGAN|2|56|74|22|0|30|56" \
 "$D/brass.mid|BRASS|14|70|70|30|0|0|62" \
 "$D/woodwinds.mid|FLUTE|16|74|34|38|18|0|50" \
 "$D/fx.mid|FX|24|64|50|50|36|40|60" \
 "$D/vocals.mid|VOCALS|13|76|50|30|22|14|70" \
 "$D/backing-vocals.mid|BACKING|12|64|50|44|10|50|64"
