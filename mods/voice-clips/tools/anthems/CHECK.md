# Melody check (programmatic)

Score check = my transcription aligned against each source melody (transposition-invariant, semi-global edit distance over pitches; rhythm = max inter-onset deviation in beats after tempo scaling). Render check = the melody-only MIDI rendered with FluidSynth (flute patch for absolute pitch, plus the real organ patch folded to pitch class), pitch-tracked with Praat; median f0 per note vs intended pitch.


## Canada - O Canada

Bars: last 4 bars (final line), pickup-free start on 'O'  
Lyric: O Canada, we stand on guard for thee (final)  
My melody (10 notes): C5 F5 F5 D5 Bb4 A4 G4 C5 E4 F4

- **en.wikipedia 'O Canada' LilyPond (soprano)**: pitch edit distance **0** / 10 notes; source is transposed +0 semitones from mine; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- **es.wikipedia 'O Canada' LilyPond**: pitch edit distance **0** / 10 notes; source is transposed +0 semitones from mine; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- **Commons 'O Canada.mid' (Denelson83, PD)**: pitch edit distance **0** / 10 notes; source is transposed +0 semitones from mine; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- Visual: Commons 'O Canada' 1906 sheet music not machine-read.
- Render check (melody-only render, flute patch, absolute pitch): 10/10 notes within ±0.5 semitone. Organ-patch render (octave-folded, the GM church organ has a 16' rank): 10/10 correct pitch class

## United States - The Star-Spangled Banner

Bars: last 4 bars + 2-eighth pickup (fermata on 'free')  
Lyric: O'er the land of the free and the home of the brave  
My melody (13 notes): F4 F4 Bb4 C5 D5 Eb5 F5 Bb4 C5 D5 Eb5 C5 Bb4

- **Commons '2 Star Spangled Banner.mid' (Hyacinth, PD; modern form)**: pitch edit distance **0** / 13 notes; source is transposed +0 semitones from mine; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- **it.wikipedia Carr 1814 edition LilyPond (older rhythm)**: pitch edit distance **2** / 13 notes; source is transposed -2 semitones from mine; extra source notes ['D5', 'Bb4']; rhythm: max onset deviation 1.00 beat, 4 onsets differ >0.13 beat
- **en.wikipedia 'The Anacreontic Song' LilyPond (parent tune)**: pitch edit distance **4** / 13 notes; source is transposed -2 semitones from mine; substitutions (mine->source) [('F4', 'A4')]; notes not in source ['Eb5']; extra source notes ['D5', 'Bb4']; rhythm: max onset deviation 1.00 beat, 4 onsets differ >0.13 beat
- Visual: CC0 'The Star Spangled Banner Score, With Lyrics.png' on Commons was rejected: its last line puts 'land' on D instead of B-flat (contradicts all other sources).
- Render check (melody-only render, flute patch, absolute pitch): 13/13 notes within ±0.5 semitone. Organ-patch render (octave-folded, the GM church organ has a 16' rank): 13/13 correct pitch class

## Sweden - Du gamla, Du fria

Bars: last 4 bars + pickup (the closing line and its repeat)  
Lyric: Din sol, din himmel, dina ängder gröna. (x2)  
My melody (22 notes): F4 Bb4 A4 Bb4 C5 D5 Bb4 Eb5 D5 C5 Bb4 F4 Bb4 A4 Bb4 C5 D5 Bb4 Eb5 D5 C5 Bb4

- **en.wikipedia 'Du gamla, Du fria' LilyPond**: pitch edit distance **0** / 22 notes; source is transposed +0 semitones from mine; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- **sv.wikipedia 'Du gamla, du fria' LilyPond (in G)**: pitch edit distance **0** / 22 notes; source is transposed +3 semitones from mine; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- Visual: Visually checked against 'Du gamla, du fria.pdf' (A. Ewaldz SATB, G major) soprano - identical.
- Render check (melody-only render, flute patch, absolute pitch): 22/22 notes within ±0.5 semitone. Organ-patch render (octave-folded, the GM church organ has a 16' rank): 22/22 correct pitch class

## Finland - Maamme / Vårt land

Bars: last 3 bars + 4 (final two lines, from the eighth-note pickup)  
Lyric: kuin kotimaa tää pohjoinen, maa kallis isien (Sw: Mer älskad än vår bygd i nord, än våra fäders jord)  
My melody (14 notes): E4 A4 E4 C#4 E4 A4 B4 C#5 A4 F#4 B4 A4 Ab4 A4

- **en.wikipedia 'Maamme' LilyPond (Swedish/Finnish text)**: pitch edit distance **0** / 14 notes; source is transposed +0 semitones from mine; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- **pianumero.com letter-note sheet (C major, pitch classes only)**: pitch edit distance **0** / 14 notes; source is transposed -3 semitones from mine
- Render check (melody-only render, flute patch, absolute pitch): 14/14 notes within ±0.5 semitone. Organ-patch render (octave-folded, the GM church organ has a 16' rank): 14/14 correct pitch class

## Czechia - Kde domov můj

Bars: bars 13(beat 4)-17 of the official score (final line)  
Lyric: země česká domov můj, země česká domov můj  
My melody (16 notes): C#5 C#5 C#5 B4 B4 A4 B4 Ab4 E5 Eb5 C#5 C#5 B4 F#4 Ab4 E4

- **Commons 'Kde domov můj.mid' (Mormegil, PD; Škroup/Cmíral)**: pitch edit distance **0** / 16 notes; source is transposed +0 semitones from mine; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- Visual: Visually checked against the official score PDF on Commons ('Notový záznam české státní hymny', bars 13-17) - identical.
- Render check (melody-only render, flute patch, absolute pitch): 16/16 notes within ±0.5 semitone. Organ-patch render (octave-folded, the GM church organ has a 16' rank): 15/16 correct pitch class; problems: [('F#4', -18.96)]

## Slovakia - Nad Tatrou sa blýska

Bars: refrain bars 9-12 + 2nd ending (last pass), fermata on final note  
Lyric: ale blesky hromu vzbudzujú ho k tomu, aby sa prebralo (2nd stanza; = 'Zastavme ich, bratia... Slováci ožijú')  
My melody (18 notes): D5 D5 D5 C5 C5 C5 C5 D5 C5 Bb4 Bb4 Bb4 A4 Bb4 C5 Bb4 A4 G4

- **sk.wikipedia 'Nad Tatrou sa blýska' LilyPond (voice 1)**: pitch edit distance **0** / 18 notes; source is transposed +0 semitones from mine; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- Visual: Visually checked against Annex 5 of Slovak Act 63/1993 (official notation, refrain + 2nd ending) - identical.
- Render check (melody-only render, flute patch, absolute pitch): 18/18 notes within ±0.5 semitone. Organ-patch render (octave-folded, the GM church organ has a 16' rank): 18/18 correct pitch class

## Switzerland - Swiss Psalm

Bars: last 4 bars  
Lyric: Gott, den Herrn, im hehren Vaterland (It: al'Elvezia serba ognor)  
My melody (11 notes): D5 D5 Eb5 C5 Bb4 Bb4 Bb4 A4 G4 A4 Bb4

- **Commons 'Trittst im Morgenrot daher.mid' (Rabanus Flavus, PD)**: pitch edit distance **0** / 11 notes; source is transposed +1 semitones from mine; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- Visual: Visually checked against 'Schweizerpsalm.svg' (Rettinghaus, E-flat) and 'Swiss Psalm Italian sheet music.jpg' (PD, B-flat) - identical.
- Render check (melody-only render, flute patch, absolute pitch): 11/11 notes within ±0.5 semitone. Organ-patch render (octave-folded, the GM church organ has a 16' rank): 11/11 correct pitch class

## Germany - Das Lied der Deutschen (3rd stanza)

Bars: last 4 bars + half-bar pickup (final repeat)  
Lyric: Blüh im Glanze dieses Glückes, blühe, deutsches Vaterland!  
My melody (21 notes): Eb5 D5 D5 C5 Bb4 C5 Bb4 Bb4 Ab4 G4 F4 G4 Ab4 Bb4 C5 Ab4 F4 Eb4 G4 F4 Eb4

- **en.wikipedia 'Deutschlandlied' LilyPond**: pitch edit distance **0** / 21 notes; source is transposed +0 semitones from mine; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- **fr.wikipedia 'Gott erhalte Franz den Kaiser' LilyPond (Haydn original)**: pitch edit distance **0** / 21 notes; source is transposed -4 semitones from mine; rhythm: max onset deviation 0.39 beat, 1 onsets differ >0.13 beat
- **Commons 'Einigkeit und Recht.mid' (Rabanus Flavus, CC0)**: pitch edit distance **0** / 21 notes; source is transposed +0 semitones from mine; rhythm: max onset deviation 0.50 beat, 3 onsets differ >0.13 beat
- Render check (melody-only render, flute patch, absolute pitch): 21/21 notes within ±0.5 semitone. Organ-patch render (octave-folded, the GM church organ has a 16' rank): 21/21 correct pitch class

## France - La Marseillaise

Bars: last 5 bars + pickup (from the second 'marchons')  
Lyric: ...marchons! Qu'un sang impur abreuve nos sillons!  
My melody (13 notes): Bb4 D5 Eb5 F5 G5 C5 G5 F5 F5 D5 Eb5 C5 Bb4

- **it.wikipedia 'La Marsigliese' LilyPond (modern official form, B-flat)**: pitch edit distance **0** / 13 notes; source is transposed +0 semitones from mine; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- **it.wikipedia 'La Marsigliese' LilyPond (older form, C)**: pitch edit distance **2** / 13 notes; source is transposed -2 semitones from mine; substitutions (mine->source) [('C5', 'A4')]; notes not in source ['F5']; rhythm: max onset deviation 0.75 beat, 7 onsets differ >0.13 beat
- **Commons 'Allons, enfants de la patrie.mid' (Rabanus Flavus, CC0; Strasbourg 1792)**: pitch edit distance **2** / 13 notes; source is transposed +3 semitones from mine; substitutions (mine->source) [('Bb4', 'C5')]; notes not in source ['F5']; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- Render check (melody-only render, flute patch, absolute pitch): 13/13 notes within ±0.5 semitone. Organ-patch render (octave-folded, the GM church organ has a 16' rank): 12/13 correct pitch class; problems: [('G5', -30.95)]

## Italy - Il Canto degli Italiani

Bars: last 4 bars + pickup (second 'Stringiamci a coorte' to the end)  
Lyric: Stringiamci a coorte, siam pronti alla morte, siam pronti alla morte, l'Italia chiamò!  
My melody (24 notes): G4 G4 G4 F4 Ab4 G4 Bb4 Bb4 A4 Bb4 D5 C5 C5 C5 D5 Eb5 F5 G5 G5 G5 F5 F5 F5 Eb5

- **en.wikipedia 'Il Canto degli Italiani' LilyPond (chorus section)**: pitch edit distance **0** / 24 notes; source is transposed +0 semitones from mine; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- Visual: Visually checked against 'Inno Italia ITA2.jpg' (Commons, solfege-labelled melody): same contour; that sheet has one extra repeated note on 'pronti alla' (un-elided syllable).
- Render check (melody-only render, flute patch, absolute pitch): 24/24 notes within ±0.5 semitone. Organ-patch render (octave-folded, the GM church organ has a 16' rank): 23/24 correct pitch class; problems: [('Bb4', -0.64)]

## Latvia - Dievs, svētī Latviju!

Bars: bars 14-15 + 2nd ending (last 4 bars)  
Lyric: laid mums tur laimē diet, mūs' Latvijā!  
My melody (10 notes): Eb5 Eb5 G5 F5 Eb5 D5 D5 D5 C5 Bb4

- Visual: No machine-readable source found. Melody read from 'Latvian Anthem Sheet Music.svg' (Commons, PD, F major) and checked note-for-note against the official Ministry of Culture SATB score (km.gov.lv, B-flat, crotchet = 69) - identical.
- Render check (melody-only render, flute patch, absolute pitch): 10/10 notes within ±0.5 semitone. Organ-patch render (octave-folded, the GM church organ has a 16' rank): 10/10 correct pitch class

## Denmark - Der er et yndigt land

Bars: last 4 bars + eighth pickup  
Lyric: sin top i bølgen blå, sin top i bølgen blå  
My melody (14 notes): A4 A4 Ab4 G4 F#4 B4 D5 D5 C#5 B4 B4 A4 C#4 D4

- **da.wikipedia 'Der er et yndigt land' LilyPond**: pitch edit distance **0** / 14 notes; source is transposed +0 semitones from mine; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- **en.wikipedia 'Der er et yndigt land' LilyPond**: pitch edit distance **0** / 14 notes; source is transposed +0 semitones from mine; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- **Commons 'Der er et yndigt land.mid' (CC BY-SA 2.5)**: pitch edit distance **0** / 14 notes; source is transposed +0 semitones from mine; rhythm: max onset deviation 0.00 beat, 0 onsets differ >0.13 beat
- Render check (melody-only render, flute patch, absolute pitch): 14/14 notes within ±0.5 semitone. Organ-patch render (octave-folded, the GM church organ has a 16' rank): 14/14 correct pitch class
