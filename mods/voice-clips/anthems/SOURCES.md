# Anthem organ endings: sources and licences

Files: `game/<CC>.flac` and `master/<CC>.flac`, listed in `anthems.csv`. The generator, the MIDI files and the check are in `../tools/anthems/`.

All 12 melodies are public domain (composers died more than 70 years ago, or the tune is a folk tune or an official state work).
**No recordings were used.** Every note was hand-transcribed from a score into `make_anthems.py`. The harmonies are **original**: I wrote them as chord symbols, and they are voiced automatically into 4 parts. No existing arrangement's harmony was copied. The official SATB scores for Latvia and Sweden, and the Wikipedia SATB parts for Canada and Slovakia, were used only to check the melody.

## Sound / rendering
- Synth: FluidSynth 2.4.4 (LGPL-2.1), used as a tool.
- Soundfont: **FluidR3_GM.sf2** by Frank Wen (Debian package `fluid-soundfont-gm` 3.1-5.3), released under the **MIT licence**. Patches: GM 19 Church Organ (manuals, and a pedal line doubled an octave lower) plus GM 16 Drawbar Organ doubling the melody.
- Effects: sox 14.4.2 `reverb 38 45 90 80 18 -3` (light arena reverb), 30 ms fade-in, about 1.3 s of natural release and reverb decay after the last chord, loudness set to -16 LUFS integrated with pyloudnorm (peaks -5 to -6.5 dBFS), 44.1 kHz 16-bit stereo, kept here as lossless FLAC in `master/`. `game/` holds the same audio downmixed to mono, set back to -16 LUFS, at 44100 Hz 16-bit (the loader's mono layout; `pcm_sha256.csv` lists the decoded PCM's SHA-256 as the clips' does).

## Score sources per anthem (primary source first, then cross-checks)
| Anthem | Primary score | Cross-checks |
|---|---|---|
| Canada | en.wikipedia "O Canada", LilyPond score (`<score>` block; the page credits hymnary.org CGH2010/700) | es.wikipedia "O Canada" LilyPond; Commons `O Canada.mid` (Denelson83, PD) |
| USA | Commons `2 Star Spangled Banner.mid` (Hyacinth, PD; standard modern form) | it.wikipedia LilyPond of the 1814 Carr first edition; en.wikipedia "The Anacreontic Song" LilyPond (the parent tune) |
| Sweden | en.wikipedia "Du gamla, Du fria" LilyPond (B-flat) | sv.wikipedia LilyPond (G); Commons `Du gamla, du fria.pdf` (A. Ewaldz, CC BY-SA 4.0; soprano line only) |
| Finland | en.wikipedia "Maamme" LilyPond (A major; the Swedish/Finnish text matches the printed edition) | pianumero.com letter-note sheet (C major, pitch only) |
| Czechia | Official score PDF on Commons: `Notový záznam české státní hymny Kde domov můj.pdf` (PD, Škroup/Tyl, E major, crotchet = 88) | Commons `Kde domov můj.mid` (Mormegil, PD; Škroup, arranged Cmíral) |
| Slovakia | Slovak Act 63/1993 Coll., Annex 5, official notation (static.slov-lex.sk) | sk.wikipedia LilyPond (identical copy on cs.wikipedia) |
| Switzerland | Commons `Swiss Psalm Italian sheet music.jpg` (PD, B-flat, crotchet = 72) | Commons `Schweizerpsalm.svg` (Rettinghaus, CC BY 3.0, E-flat); Commons `Trittst im Morgenrot daher.mid` (Rabanus Flavus, PD, A major) |
| Germany | en.wikipedia "Deutschlandlied" LilyPond (E-flat) | fr.wikipedia "Gott erhalte Franz den Kaiser" LilyPond (Haydn original, G); Commons `Einigkeit und Recht.mid` (Rabanus Flavus, CC0) |
| France | it.wikipedia "La Marsigliese" LilyPond, modern official form (B-flat) | it.wikipedia older form (C); Commons `Allons, enfants de la patrie.mid` (Rabanus Flavus, CC0; Strasbourg 1792 form) |
| Italy | en.wikipedia "Il Canto degli Italiani" LilyPond (chorus section, E-flat) | Commons `Inno Italia ITA2.jpg` (Trauperto, CC BY-SA 4.0; solfège-labelled melody) |
| Latvia | Official Ministry of Culture SATB score (km.gov.lv/en/media/317/download; B-flat, crotchet = 69), soprano line | Commons `Latvian Anthem Sheet Music.svg` (PD, F major) |
| Denmark | da.wikipedia "Der er et yndigt land" LilyPond (Krøyer melody, D major) | en.wikipedia LilyPond; Commons `Der er et yndigt land.mid` (CC BY-SA 2.5) |

The downloaded score copies (and the Wikipedia LilyPond blocks converted to MIDI with LilyPond 2.24) are not in this repository: some of the cross-check scores are CC BY-SA, so they were only read for checking. `../tools/anthems/check_melodies.py` expects them in a `src/` folder next to it; `../tools/anthems/CHECK.md` is its report.
Rejected source: Commons `The Star Spangled Banner Score, With Lyrics.png` (CC0). Its last line puts "land" on D instead of B-flat, which contradicts every other source.

## Arrangement notes (deliberate choices)
- USA: the fermata on "free" is a performance tradition, not part of the score. It is rendered as about 1.6 times the written length.
- Italy: the clip ends on "chiamò". The shouted "Sì!" heard in many performances is left out because it is not in the score.
- Switzerland: played in B-flat, the key of the Italian-text PD sheet, rather than the E-flat of the Rettinghaus SVG, so the organ melody sits in a better register.
- Latvia: played in B-flat, the official key. The official tempo is crotchet = 69. I used 88 with a ritardando to keep the clip near 12 s.
- France: the clip starts at the second "marchons!". Starting at the first one would make it about 13.5 s.
