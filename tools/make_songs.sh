#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# docs/midi/songs: the songs of the web page, from their MIDI files
cd "$(dirname "$0")/.."
D=assets/khered-pen
python3 tools/midi2song.py docs/midi/songs/khered-pen.song "KHERED PEN" \
 "$D/drums.mid|DRUMS|LIVE KIT|80|50|14|0|0|50" \
 "$D/bass.mid|BASS|FINGER BASS|76|50|4|0|0|58" \
 "$D/guitar.mid@26|CLEAN GT|CLEAN GTR|94|32|28|14|20|56" \
 "$D/guitar.mid@30|DRIVE GT|DRIVE GTR|90|68|20|10|0|58" \
 "$D/keyboard.mid|E PIANO|E PIANO|80|42|28|8|30|62" \
 "$D/synth.mid@49|SYN STR|SLOW STRINGS|86|40|44|0|30|64" \
 "$D/synth.mid@46|HARP|HARP|92|64|36|24|0|64" \
 "$D/strings.mid|STRINGS|STRINGS|82|58|42|0|30|60" \
 "$D/vocals.mid|CHOIR|CHOIR AH|62|50|50|12|40|62" \
 "$D/woodwinds.mid|FLUTE|FLUTE|80|40|42|22|0|54"
