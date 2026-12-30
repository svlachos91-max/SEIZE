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
D=assets/two-strangers
python3 tools/midi2song.py docs/midi/songs/two-strangers.song "TWO STRANGERS" \
 "$D/drums.mid|DRUMS|VINTAGE KIT|80|50|18|0|0|50" \
 "$D/percussion.mid|SHAKER|VINTAGE KIT|64|60|20|0|0|50" \
 "$D/synth.mid@k|HATS|VINTAGE KIT|60|40|20|0|0|50" \
 "$D/bass.mid|BASS|FINGER BASS|84|50|6|0|0|54" \
 "$D/vocals-sung.mid|VOCALS|VOCODER|94|50|30|16|0|52|100" \
 "$D/backing-vocals.mid@54|BACKING|CHOIR AH|66|50|44|10|50|58|45" \
 "$D/backing-vocals.mid@50|CHOIR 2|CHOIR OO|64|44|46|0|40|56" \
 "$D/guitar.mid|GUITAR|CLEAN GTR|74|34|28|16|15|54" \
 "$D/keyboard.mid@4|KEYS|E PIANO|76|62|28|10|20|54" \
 "$D/keyboard.mid@27|GUITAR 2|MUTED GTR|74|66|28|16|0|54" \
 "$D/strings.mid|STRINGS|SLOW STRINGS|68|44|46|0|20|54" \
 "$D/synth.mid@89|PAD|WARM PAD|68|56|42|0|30|52" \
 "$D/synth.mid@27|PLUCK|SYNTH PLUCK|64|66|30|22|0|54" \
 "$D/brass.mid|BRASS|BRASS|64|50|40|0|0|52" \
 "$D/fx.mid|FX|GLASS|60|58|54|30|0|52"
cp "$D/vocals.vce" docs/midi/songs/two-strangers.voice
D=assets/bonne-route
python3 tools/midi2song.py docs/midi/songs/bonne-route.song "BONNE ROUTE" \
 "$D/drums.mid|DRUMS|BOOMBAP KIT|59|50|18|6|0|50" \
 "$D/percussion.mid|PERC|BOOMBAP KIT|49|58|28|14|0|50" \
 "$D/fx.mid|FX|BOOMBAP KIT|50|50|40|0|0|50" \
 "$D/bass.mid|BASS|FINGER BASS|62|50|6|0|0|50" \
 "$D/vocals-sung.mid|VOCALS|VOCODER|68|50|34|22|0|54|100" \
 "$D/backing-vocals.mid|BACKING|CHOIR AH|49|50|48|18|50|58|45" \
 "$D/guitar.mid@28|GUITAR|MUTED GTR|56|34|30|28|0|54" \
 "$D/guitar.mid@50|STRINGS 2|70S STRINGS|49|40|44|0|30|52" \
 "$D/keyboard.mid@89|PAD|WARM PAD|52|56|44|0|30|50" \
 "$D/keyboard.mid@4|KEYS|E PIANO|58|62|32|20|20|54" \
 "$D/strings.mid|STRINGS|SLOW STRINGS|52|44|46|0|20|54" \
 "$D/synth.mid@89|SYN PAD|AIR PAD|50|46|46|0|20|52" \
 "$D/synth.mid@4|BELLS|FM PIANO|52|64|36|24|0|54" \
 "$D/synth.mid@81|LEAD|SOFT LEAD|46|60|38|28|0|50" \
 "$D/woodwinds.mid|FLUTE|FLUTE|56|54|42|18|0|52"
cp "$D/vocals.vce" docs/midi/songs/bonne-route.voice
D=assets/mountain-king
python3 $D/arrange.py >/dev/null
python3 tools/midi2song.py docs/midi/songs/mountain-king.song "MOUNTAIN KING" \
 "$D/drums.mid|DRUMS|SYNTHWV KIT|62|50|18|0|0|50" \
 "$D/bass.mid|BASS|SYNTH BASS|80|50|6|0|0|56" \
 "$D/pluck.mid|CELLOS|SYNTH PLUCK|100|44|30|14|0|56" \
 "$D/reed.mid|BASSOON|REED|92|56|32|10|0|52" \
 "$D/marimba.mid|MARIMBA|MARIMBA|80|62|28|10|0|54" \
 "$D/strings.mid|STRINGS|STRING STAB|92|40|36|0|10|58" \
 "$D/arp.mid|ARP|TRANCE PLUCK|74|66|30|20|0|56" \
 "$D/lead.mid|LEAD|SYNTH LEAD|100|50|30|16|0|58" \
 "$D/saw.mid|SUPERSAW|SUPERSAW|96|36|34|8|0|58" \
 "$D/horn.mid|HORNS|SYNTH BRASS|70|60|38|0|10|54" \
 "$D/brass.mid|BRASS|BRASS|56|42|36|0|0|56" \
 "$D/choir.mid|TROLLS|CHOIR AH|44|50|46|0|30|58" \
 "$D/rise.mid|RISE|NOISE RISE|40|50|40|0|0|56"
