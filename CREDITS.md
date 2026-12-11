# Credits

All 128 factory FM voices are Silk Road's own:
- Programs 1-42: hand-built recipes; the 24 named after a real instrument (oud, qanun, santur, ney, duduk, zurna, kemenche, morin, sitar, kalimba, handpan, tubular, celesta, marimba, nylon, bansuri, rabab, vibes, guembri, tanbur, cello, reed low, harmonium, choir) were refitted from our own voices with `tools/voice_fit/fit_real.py` to sound like the instrument (harmonics early and late in the note, loudness curve, breath noise). A second pass refitted 33 voices at each instrument's natural octave (the voice transpose says where it lives; parts move to that octave). Stone, tile bell, glass, chime, jaw harp, didgeridoo and khoomei were fitted to our own modelled references (`tools/voice_fit/model_refs.py`: e.g. stone = lithophone partials with a metal-mallet click), not recordings.
- Programs 43 SHAKUHACHI and 44 GUZHENG: fitted the same way; the duduk and bansuri fits moved to programs 5 and 18.
- Programs 43-128: made by `tools/voice_fit` only from our own material: the hand-built recipes and voices fitted by measurement to single-note recordings. The fit measures harmonic balance and envelope; no audio is copied into the firmware.
- No patches from DX7 collections, Yamaha ROMs or commercial cartridges are included.

## Recordings used for fitting (courtesy credit)
Fitting copies no audio, so these licences most likely do not require credit; we credit them anyway.
- Kanun, oud, kamancheh: CC0.
- Ney: PCMIR database, CC BY 4.0, doi 10.17632/bpyxwkv9wj.1.
- Setar: CC BY-SA 4.0.
- Duduk, Bansuri: fitted earlier to the spectra of commercial sample packs (measurement only).
- Reference notes for the other instruments: MIDI.js soundfonts by gleitz (FluidR3_GM, CC BY 3.0; Musyng Kite, CC BY-SA 3.0), single notes at A4, measurement only.

## Factory programs 43-128

| Program | Name | Origin |
|---|---|---|
| 43 | Shakuhachi | fitted to shakuhachi reference notes |
| 44 | Guzheng | fitted to koto reference notes |
| 45 | Gold Mlt | own variant |
| 46 | Star Mlt | own variant |
| 47 | Date Mlt | own variant |
| 48 | Sun Pad | own variant |
| 49 | Deep Drn | own variant |
| 50 | Opal Pad | own variant |
| 51 | Wave Pad | own variant |
| 52 | Dawn Bas | own variant |
| 53 | Deep Plk | fitted to oud recordings |
| 54 | Rain Mlt | fitted to setar recordings |
| 55 | Rain Bel | own variant |
| 56 | Salt Mlt | own variant |
| 57 | Lily Pad | fitted to kamancheh recordings |
| 58 | Wren Red | own variant |
| 59 | Gold Red | own variant |
| 60 | Iris Mlt | fitted to kanun recordings |
| 61 | Wave Chm | own variant |
| 62 | Sun Bel | own variant |
| 63 | Moon Mlt | own variant |
| 64 | Deep Chm | own variant |
| 65 | Dune Red | own variant |
| 66 | Mint Pad | own variant |
| 67 | Iris Plk | own variant |
| 68 | Mint Plk | own variant |
| 69 | Mist Bas | own variant |
| 70 | Rose Mlt | own variant |
| 71 | Sun Plk | own variant |
| 72 | Deep Bas | own variant |
| 73 | Pine Plk | own variant |
| 74 | Ibis Bas | own variant |
| 75 | Dove Bas | own variant |
| 76 | Jade Bel | own variant |
| 77 | Wind Bas | own variant |
| 78 | Ruby Chm | own variant |
| 79 | Deep Pad | own variant |
| 80 | Ash Pad | own variant |
| 81 | Rose Bas | own variant |
| 82 | Deep Red | own variant |
| 83 | Dune Pad | own variant |
| 84 | Ash Bas | own variant |
| 85 | Wave Plk | own variant |
| 86 | Pine Mlt | own variant |
| 87 | Fern Plk | own variant |
| 88 | Clay Mlt | fitted to ney recordings |
| 89 | Sage Mlt | own variant |
| 90 | Moon Plk | own variant |
| 91 | Mist Red | own variant |
| 92 | Lark Pad | own variant |
| 93 | Dune Bel | own variant |
| 94 | Star Bas | own variant |
| 95 | Dune Plk | own variant |
| 96 | Clay Pad | own variant |
| 97 | Wave Red | own variant |
| 98 | Mint Mlt | own variant |
| 99 | Mint Bas | own variant |
| 100 | Deep Bel | own variant |
| 101 | Pine Bas | own variant |
| 102 | Clay Plk | own variant |
| 103 | Lark Plk | own variant |
| 104 | Lark Bel | own variant |
| 105 | Jade Pad | own variant |
| 106 | Fig Mlt | own variant |
| 107 | Ash Mlt | own variant |
| 108 | Lark Mlt | own variant |
| 109 | Rose Pad | own variant |
| 110 | Mist Mlt | own variant |
| 111 | Gold Plk | own variant |
| 112 | Sage Chm | own variant |
| 113 | Ruby Bas | own variant |
| 114 | Wind Chm | own variant |
| 115 | Rain Pad | own variant |
| 116 | Dove Mlt | own variant |
| 117 | Wren Plk | own variant |
| 118 | Wren Mlt | own variant |
| 119 | Sun Red | own variant |
| 120 | Lily Bel | own variant |
| 121 | Sun Bas | own variant |
| 122 | Dune Bas | own variant |
| 123 | Oak Plk | own variant |
| 124 | Fig Chm | own variant |
| 125 | Onyx Pad | own variant |
| 126 | Rain Plk | own variant |
| 127 | Mist Plk | own variant |
| 128 | Clay Bas | own variant |
