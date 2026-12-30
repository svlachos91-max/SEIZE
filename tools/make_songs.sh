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
D=assets/ellu-mallu
python3 tools/midi2song.py docs/midi/songs/ellu-mallu.song "ELLU MALLU" \
 "$D/woodwinds.mid|REED FL|PAN FLUTE|92|46|46|18|0|52" \
 "$D/vocals.mid|FLUTE|FLUTE|90|58|48|18|0|50" \
 "$D/backing-vocals.mid|CHOIR|CHOIR OO|70|50|54|0|30|50" \
 "$D/guitar.mid|LUTE|NYLON GTR|94|32|34|12|0|54" \
 "$D/strings.mid@46|LYRE|HARP|84|68|40|14|0|58" \
 "$D/strings.mid@49|STRINGS|SLOW STRINGS|80|42|48|0|20|52" \
 "$D/keyboard.mid|PAD|WARM PAD|70|54|44|0|30|46" \
 "$D/bass.mid|BASS|UPRIGHT BASS|84|50|14|0|0|52" \
 "$D/percussion.mid|PERC|WORLD KIT|64|56|28|0|0|50" \
 "$D/drums.mid|DRUMS|WORLD KIT|50|46|28|0|0|48" \
 "$D/fx.mid|FX|WORLD KIT|60|50|50|20|0|50"
D=assets/following-you-home
python3 tools/midi2song.py docs/midi/songs/following-you-home.song "FOLLOW YOU HOME" \
 "$D/drums.mid|DRUMS|SYNTHWV KIT|78|50|16|0|0|50" \
 "$D/bass.mid|BASS|SYNTH BASS|82|50|4|0|0|56" \
 "$D/vocals-sung.mid|VOCALS|VOCODER|95|50|30|18|0|52|100" \
 "$D/backing-vocals.mid|BACKING|CHOIR AH|66|50|44|10|50|60|45" \
 "$D/synth.mid@28|PLUCK|SYNTH PLUCK|64|62|28|22|0|58" \
 "$D/synth.mid@50|SYN STR|70S STRINGS|60|40|40|0|30|60" \
 "$D/keyboard.mid@28|KEYS|FM PIANO|74|36|28|14|20|56" \
 "$D/keyboard.mid@50|PAD|WARM PAD|72|58|40|0|30|60" \
 "$D/keyboard.mid@1|PIANO|GRAND PIANO|80|44|30|0|0|56" \
 "$D/strings.mid|STRINGS|STRING SECTION|66|42|42|0|30|60" \
 "$D/guitar.mid@30|DRIVE GT|DRIVE GTR|72|28|24|14|0|56" \
 "$D/guitar.mid@26|CLEAN GT|CLEAN GTR|84|30|30|16|20|56" \
 "$D/guitar.mid@40|VIOLIN|VIOLIN SOLO|74|66|42|10|0|56" \
 "$D/brass.mid|BRASS|SYNTH BRASS|74|50|40|0|20|56" \
 "$D/fx.mid@81|LEAD FX|SOFT LEAD|76|60|44|30|0|56" \
 "$D/fx.mid@k|HITS|SYNTHWV KIT|76|50|40|0|0|50"
cp "$D/vocals.vce" docs/midi/songs/following-you-home.voice
