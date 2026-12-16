#pragma once
// Werksklaenge und Werks-Kits: fertige Startpunkte, die jede Huelle (Geraet, Web, Plugin)
// gleich anbietet. Ein Klang ist eine Zeile "id=wert id=wert ..." - nur, was vom Grundwert
// abweicht. Angewendet wird er wie ein geladener Sound: alle Spurparameter auf den Grundwert,
// dann die Machine waehlen (deren eigene Startwerte), dann die Zeile. Steps, Locks, Laenge
// und der Sample-Platz der Spur bleiben, wie sie sind.
#include "engine.h"

struct FactorySound { const char* name; const char* cat; const char* spec; };

// Machines: 0 POLY, 1 FM, 2 DRUM. Zeiten (atk/dec/rel): 0 = 1 ms .. 127 = 10 s, logarithmisch.
// Pegel (vol/sus/send): 100 = 0 dB. Filtertyp: 0 LP12, 1 LP24, 2 LADDER, 3 HP12, 4 HP24,
// 5 BP12, 6 BP24, 7 PEAK, 8 NOTCH, 9 COMB+, 10 COMB-, 11 VOWEL.
inline const FactorySound* factorySounds(int& n) {
    static const FactorySound s[] = {
        // --- Drums -----------------------------------------------------------------------------
        {"Kick", "DRUM", "trk.machine=2 trk.note=29 trk.src.a=96 trk.src.b=6 trk.amp.dec=58 trk.amp.sus=0 trk.flt.freq=90 trk.vol=112"},
        {"Kick 808", "DRUM", "trk.machine=2 trk.note=26 trk.src.a=70 trk.src.c=50 trk.src.e=24 trk.amp.dec=86 trk.amp.sus=0 trk.vol=100"},
        {"Snare", "DRUM", "trk.machine=2 trk.note=50 trk.src.a=40 trk.src.b=92 trk.amp.dec=42 trk.amp.sus=0 trk.flt.freq=104 trk.vol=106 trk.send.b=60"},
        {"Clap", "DRUM", "trk.machine=2 trk.note=55 trk.src.a=10 trk.src.b=120 trk.amp.dec=40 trk.amp.sus=0 trk.flt.type=5 trk.flt.freq=96 trk.flt.reso=30 trk.vol=104 trk.send.b=50"},
        {"Closed Hat", "DRUM", "trk.machine=2 trk.note=80 trk.src.a=0 trk.src.b=127 trk.amp.dec=16 trk.amp.sus=0 trk.flt.type=3 trk.flt.freq=96 trk.vol=100 trk.pan=72"},
        {"Open Hat", "DRUM", "trk.machine=2 trk.note=80 trk.src.a=0 trk.src.b=127 trk.amp.dec=56 trk.amp.sus=0 trk.flt.type=3 trk.flt.freq=92 trk.vol=96 trk.pan=56"},
        {"Tom", "DRUM", "trk.machine=2 trk.note=45 trk.src.a=60 trk.src.b=8 trk.src.c=40 trk.amp.dec=62 trk.amp.sus=0 trk.vol=100 trk.send.b=30"},
        {"Rim", "DRUM", "trk.machine=2 trk.note=76 trk.src.a=30 trk.src.b=30 trk.amp.dec=22 trk.amp.sus=0 trk.flt.type=3 trk.flt.freq=70 trk.vol=104"},
        {"Kick Punch", "DRUM", "trk.machine=2 trk.note=31 trk.src.a=112 trk.src.b=10 trk.src.c=18 trk.src.e=40 trk.amp.dec=50 trk.amp.sus=0 trk.vol=106"},
        {"Kick Long", "DRUM", "trk.machine=2 trk.note=28 trk.src.a=80 trk.src.c=70 trk.amp.dec=96 trk.amp.sus=0 trk.vol=100"},
        {"Kick Dist", "DRUM", "trk.machine=2 trk.note=30 trk.src.a=100 trk.src.b=12 trk.src.e=96 trk.amp.dec=62 trk.amp.sus=0 trk.flt.freq=96 trk.vol=106"},
        {"Snare Tight", "DRUM", "trk.machine=2 trk.note=56 trk.src.a=30 trk.src.b=104 trk.amp.dec=30 trk.amp.sus=0 trk.flt.type=3 trk.flt.freq=40 trk.vol=104"},
        {"Snare Fat", "DRUM", "trk.machine=2 trk.note=46 trk.src.a=50 trk.src.b=84 trk.src.c=30 trk.src.e=40 trk.amp.dec=54 trk.amp.sus=0 trk.vol=100 trk.send.b=50"},
        {"Clap Room", "DRUM", "trk.machine=2 trk.note=55 trk.src.a=10 trk.src.b=120 trk.amp.dec=48 trk.amp.sus=0 trk.flt.type=5 trk.flt.freq=94 trk.flt.reso=24 trk.vol=100 trk.send.b=96"},
        {"Shaker", "DRUM", "trk.machine=2 trk.note=90 trk.src.a=0 trk.src.b=127 trk.amp.atk=14 trk.amp.dec=14 trk.amp.sus=0 trk.flt.type=3 trk.flt.freq=104 trk.vol=96 trk.pan=82"},
        {"Ride", "DRUM", "trk.machine=2 trk.note=84 trk.src.a=0 trk.src.b=110 trk.amp.dec=82 trk.amp.sus=0 trk.flt.type=5 trk.flt.freq=108 trk.flt.reso=40 trk.vol=90 trk.pan=48"},
        {"Crash", "DRUM", "trk.machine=2 trk.note=82 trk.src.a=0 trk.src.b=127 trk.amp.dec=100 trk.amp.sus=0 trk.flt.type=3 trk.flt.freq=86 trk.vol=97 trk.send.b=40"},
        {"Low Tom", "DRUM", "trk.machine=2 trk.note=38 trk.src.a=60 trk.src.b=6 trk.src.c=44 trk.amp.dec=66 trk.amp.sus=0 trk.vol=100 trk.pan=52 trk.send.b=30"},
        {"High Tom", "DRUM", "trk.machine=2 trk.note=52 trk.src.a=60 trk.src.b=6 trk.src.c=36 trk.amp.dec=58 trk.amp.sus=0 trk.vol=100 trk.pan=76 trk.send.b=30"},
        {"Conga", "DRUM", "trk.machine=2 trk.note=57 trk.src.a=34 trk.src.b=4 trk.src.c=24 trk.amp.dec=44 trk.amp.sus=0 trk.vol=104 trk.pan=70"},
        {"Cowbell", "DRUM", "trk.machine=1 trk.note=68 trk.src.c=1 trk.fm2.ratio=148 trk.fm2.level=40 trk.fm3.level=0 trk.fm4.level=0 trk.flt.type=5 trk.flt.freq=96 trk.flt.reso=30 trk.amp.dec=40 trk.amp.sus=0 trk.amp.rel=10 trk.vol=95"},
        {"Zap", "DRUM", "trk.machine=2 trk.note=88 trk.src.a=127 trk.src.c=60 trk.amp.dec=40 trk.amp.sus=0 trk.vol=125 trk.send.a=50"},
        // --- Bass ------------------------------------------------------------------------------
        {"Sine Bass", "BASS", "trk.machine=0 trk.note=36 trk.amp.dec=80 trk.amp.sus=80 trk.amp.rel=30 trk.vol=106"},
        {"Sub Bass", "BASS", "trk.machine=0 trk.note=36 trk.src.e=70 trk.amp.dec=84 trk.amp.sus=86 trk.amp.rel=34 trk.vol=100"},
        {"Saw Bass", "BASS", "trk.machine=0 trk.note=36 trk.poly1.wave=1 trk.poly2.wave=1 trk.poly2.level=70 trk.poly2.tune=-12 trk.src.a=72 trk.flt.type=2 trk.flt.freq=52 trk.flt.reso=30 trk.flt.env=100 trk.amp.dec=72 trk.amp.sus=50 trk.amp.rel=30 trk.vol=106"},
        {"Acid", "BASS", "trk.machine=0 trk.note=36 trk.poly1.wave=1 trk.flt.type=2 trk.flt.freq=38 trk.flt.reso=104 trk.flt.env=112 trk.amp.dec=62 trk.amp.sus=60 trk.amp.rel=24 trk.glide=36 trk.vmode=2 trk.vol=112"},
        {"FM Bass", "BASS", "trk.machine=1 trk.note=36 trk.src.c=1 trk.src.d=64 trk.src.h=56 trk.fm2.ratio=100 trk.fm2.level=60 trk.fm3.level=0 trk.fm4.level=0 trk.amp.dec=82 trk.amp.sus=0 trk.amp.rel=30 trk.vol=92"},
        {"Reese", "BASS", "trk.machine=0 trk.note=36 trk.poly1.wave=1 trk.poly2.wave=1 trk.poly2.level=100 trk.poly2.fine=16 trk.uni=3 trk.uni.det=40 trk.flt.type=2 trk.flt.freq=66 trk.flt.reso=20 trk.amp.sus=100 trk.amp.rel=30 trk.vmode=1 trk.vol=94"},
        {"Pluck Bass", "BASS", "trk.machine=0 trk.note=36 trk.poly1.wave=1 trk.src.e=50 trk.flt.type=2 trk.flt.freq=34 trk.flt.reso=40 trk.flt.env=116 trk.amp.dec=62 trk.amp.sus=0 trk.amp.rel=24 trk.vol=124"},
        {"Square Bass", "BASS", "trk.machine=0 trk.note=36 trk.poly1.wave=2 trk.poly1.pw=50 trk.src.e=60 trk.flt.type=2 trk.flt.freq=56 trk.flt.env=96 trk.amp.dec=74 trk.amp.sus=70 trk.amp.rel=26 trk.vmode=1 trk.vol=100"},
        {"Wobble", "BASS", "trk.machine=0 trk.note=36 trk.poly1.wave=1 trk.poly2.wave=2 trk.poly2.level=80 trk.poly2.tune=-12 trk.flt.type=2 trk.flt.freq=48 trk.flt.reso=64 trk.lfo1.wave=0 trk.lfo1.rate=10 trk.lfo1.depth=112 trk.lfo1.dest=4 trk.lfo1.mode=1 trk.amp.sus=100 trk.amp.rel=26 trk.vmode=1 trk.vol=96"},
        {"Rubber Bass", "BASS", "trk.machine=0 trk.note=36 trk.src.e=40 trk.menv.dec=40 trk.menv.depth=84 trk.menv.dest=1 trk.amp.dec=78 trk.amp.sus=40 trk.amp.rel=26 trk.glide=30 trk.vmode=2 trk.vol=108"},
        {"Dark FM Bass", "BASS", "trk.machine=1 trk.note=36 trk.src.c=0 trk.src.g=40 trk.src.h=70 trk.fm2.ratio=50 trk.fm2.level=50 trk.fm3.ratio=100 trk.fm3.level=30 trk.fm4.ratio=200 trk.fm4.level=20 trk.flt.freq=90 trk.amp.dec=88 trk.amp.sus=40 trk.amp.rel=30 trk.vmode=1 trk.vol=92"},
        // --- Leads & Keys ----------------------------------------------------------------------
        {"Saw Lead", "LEAD", "trk.machine=0 trk.note=60 trk.poly1.wave=1 trk.poly2.wave=1 trk.poly2.level=100 trk.src.a=92 trk.flt.freq=96 trk.flt.reso=20 trk.amp.sus=100 trk.amp.rel=44 trk.vol=88 trk.send.a=40 trk.send.b=40"},
        {"Square Lead", "LEAD", "trk.machine=0 trk.note=60 trk.poly1.wave=2 trk.poly1.pw=50 trk.flt.freq=100 trk.amp.sus=100 trk.amp.rel=40 trk.glide=30 trk.vmode=2 trk.vol=94 trk.send.a=50"},
        {"Pluck", "LEAD", "trk.machine=0 trk.note=60 trk.poly1.wave=1 trk.poly2.wave=2 trk.poly2.level=60 trk.poly2.pw=30 trk.flt.freq=44 trk.flt.env=112 trk.amp.dec=72 trk.amp.sus=0 trk.amp.rel=50 trk.vol=96 trk.send.a=60 trk.send.b=50"},
        {"Supersaw", "LEAD", "trk.machine=0 trk.note=60 trk.poly1.wave=1 trk.poly2.wave=1 trk.poly2.level=100 trk.poly2.fine=10 trk.uni=7 trk.uni.det=50 trk.uni.spr=110 trk.flt.freq=104 trk.amp.sus=100 trk.amp.rel=50 trk.vol=85 trk.send.a=40 trk.send.b=60"},
        {"Sine Lead", "LEAD", "trk.machine=0 trk.note=72 trk.lfo2.wave=0 trk.lfo2.rate=12 trk.lfo2.depth=70 trk.lfo2.dest=1 trk.lfo2.fade=30 trk.amp.atk=20 trk.amp.sus=100 trk.amp.rel=44 trk.glide=40 trk.vmode=2 trk.vol=96 trk.send.a=50 trk.send.b=40"},
        {"Chip Lead", "LEAD", "trk.machine=0 trk.note=72 trk.poly1.wave=2 trk.poly1.pw=25 trk.ins1.type=1 trk.ins1.crush=9 trk.ins1.rate=40 trk.amp.sus=100 trk.amp.rel=20 trk.vmode=1 trk.vol=90 trk.send.a=40"},
        {"Brass", "LEAD", "trk.machine=0 trk.note=60 trk.poly1.wave=1 trk.poly2.wave=1 trk.poly2.level=90 trk.poly2.fine=8 trk.flt.type=2 trk.flt.freq=60 trk.flt.env=100 trk.flt.envmode=1 trk.flt.atk=50 trk.flt.dec=80 trk.flt.sus=60 trk.amp.atk=30 trk.amp.sus=100 trk.amp.rel=40 trk.vol=93 trk.send.b=50"},
        {"FM Lead", "LEAD", "trk.machine=1 trk.note=72 trk.src.c=0 trk.src.g=60 trk.fm2.ratio=100 trk.fm2.level=50 trk.fm3.ratio=200 trk.fm3.level=30 trk.fm4.ratio=100 trk.fm4.level=20 trk.amp.sus=100 trk.amp.rel=40 trk.vmode=2 trk.glide=24 trk.vol=88 trk.send.a=50"},
        {"Acid Lead", "LEAD", "trk.machine=0 trk.note=60 trk.poly1.wave=2 trk.poly1.pw=40 trk.flt.type=2 trk.flt.freq=46 trk.flt.reso=100 trk.flt.env=108 trk.amp.dec=60 trk.amp.sus=50 trk.amp.rel=20 trk.glide=30 trk.vmode=2 trk.ins1.type=1 trk.ins1.drive=10 trk.vol=96 trk.send.a=60"},
        {"E-Piano", "KEYS", "trk.machine=1 trk.note=60 trk.src.c=33 trk.src.d=70 trk.src.h=84 trk.fm2.ratio=100 trk.fm2.level=42 trk.fm3.ratio=100 trk.fm3.level=60 trk.fm4.ratio=1400 trk.fm4.level=14 trk.amp.dec=104 trk.amp.sus=0 trk.amp.rel=60 trk.vol=100 trk.send.b=40"},
        {"Bell", "KEYS", "trk.machine=1 trk.note=72 trk.src.c=33 trk.src.h=96 trk.fm2.ratio=350 trk.fm2.level=56 trk.fm3.ratio=200 trk.fm3.level=40 trk.fm4.ratio=519 trk.fm4.level=30 trk.amp.dec=108 trk.amp.sus=0 trk.amp.rel=90 trk.vol=90 trk.send.a=40 trk.send.b=70"},
        {"Marimba", "KEYS", "trk.machine=1 trk.note=60 trk.src.c=1 trk.src.h=34 trk.fm2.ratio=400 trk.fm2.level=40 trk.fm3.level=0 trk.fm4.level=0 trk.amp.dec=80 trk.amp.sus=0 trk.amp.rel=40 trk.vol=92 trk.send.b=40"},
        {"Organ", "KEYS", "trk.machine=0 trk.note=60 trk.poly2.wave=3 trk.poly2.level=60 trk.poly2.tune=12 trk.src.e=50 trk.amp.sus=100 trk.amp.rel=26 trk.vol=88 trk.send.b=40"},
        {"Vibes", "KEYS", "trk.machine=1 trk.note=72 trk.src.c=1 trk.src.h=60 trk.fm2.ratio=400 trk.fm2.level=30 trk.fm3.level=0 trk.fm4.level=0 trk.lfo1.wave=0 trk.lfo1.rate=8 trk.lfo1.depth=76 trk.lfo1.dest=7 trk.amp.dec=96 trk.amp.sus=0 trk.amp.rel=70 trk.vol=70 trk.send.b=60"},
        {"Toy Piano", "KEYS", "trk.machine=1 trk.note=72 trk.src.c=1 trk.src.h=40 trk.fm2.ratio=700 trk.fm2.level=36 trk.fm3.level=0 trk.fm4.level=0 trk.amp.dec=78 trk.amp.sus=0 trk.amp.rel=50 trk.vol=90 trk.send.b=40"},
        {"Clav", "KEYS", "trk.machine=0 trk.note=60 trk.poly1.wave=2 trk.poly1.pw=20 trk.flt.type=5 trk.flt.freq=76 trk.flt.reso=40 trk.flt.env=96 trk.amp.dec=60 trk.amp.sus=0 trk.amp.rel=20 trk.vol=116"},
        {"Chord Stab", "KEYS", "trk.machine=0 trk.note=60 trk.nt2=28 trk.nt3=32 trk.poly1.wave=1 trk.poly2.wave=1 trk.poly2.level=80 trk.poly2.fine=10 trk.flt.type=2 trk.flt.freq=50 trk.flt.env=104 trk.amp.dec=64 trk.amp.sus=0 trk.amp.rel=40 trk.vol=97 trk.send.a=50 trk.send.b=50"},
        {"Dub Chord", "KEYS", "trk.machine=0 trk.note=60 trk.nt2=28 trk.nt3=32 trk.nt4=35 trk.poly1.wave=1 trk.flt.type=5 trk.flt.freq=80 trk.flt.reso=50 trk.amp.dec=56 trk.amp.sus=0 trk.amp.rel=40 trk.vol=87 trk.send.a=100 trk.send.b=70"},
        {"Major Chord", "KEYS", "trk.machine=1 trk.note=60 trk.nt2=29 trk.nt3=32 trk.src.c=33 trk.src.d=70 trk.src.h=84 trk.fm2.ratio=100 trk.fm2.level=36 trk.fm3.ratio=100 trk.fm3.level=56 trk.fm4.ratio=1400 trk.fm4.level=10 trk.amp.dec=100 trk.amp.sus=0 trk.amp.rel=60 trk.vol=82 trk.send.b=50"},
        // --- Pads ------------------------------------------------------------------------------
        {"Warm Pad", "PAD", "trk.machine=0 trk.note=57 trk.poly1.wave=1 trk.poly2.wave=1 trk.poly2.level=100 trk.poly2.fine=12 trk.src.a=80 trk.src.g=30 trk.flt.freq=66 trk.flt.reso=16 trk.amp.atk=78 trk.amp.dec=100 trk.amp.sus=92 trk.amp.rel=96 trk.len=100 trk.vol=80 trk.send.b=90"},
        {"Glass Pad", "PAD", "trk.machine=1 trk.note=60 trk.src.c=33 trk.src.d=72 trk.fm2.ratio=200 trk.fm2.level=25 trk.fm3.ratio=300 trk.fm3.level=70 trk.fm4.ratio=400 trk.fm4.level=15 trk.amp.atk=84 trk.amp.sus=90 trk.amp.rel=100 trk.len=100 trk.vol=90 trk.send.a=30 trk.send.b=96"},
        {"Strings", "PAD", "trk.machine=0 trk.note=60 trk.poly1.wave=1 trk.poly2.wave=1 trk.poly2.level=100 trk.poly2.fine=14 trk.uni=4 trk.uni.det=30 trk.uni.spr=100 trk.flt.freq=84 trk.amp.atk=72 trk.amp.sus=100 trk.amp.rel=88 trk.len=100 trk.vol=78 trk.send.b=80"},
        {"Dark Pad", "PAD", "trk.machine=0 trk.note=48 trk.poly1.wave=0 trk.poly2.wave=1 trk.poly2.level=90 trk.poly2.fine=20 trk.src.a=70 trk.flt.type=2 trk.flt.freq=42 trk.flt.reso=30 trk.amp.atk=90 trk.amp.sus=100 trk.amp.rel=100 trk.len=100 trk.vol=74 trk.send.b=100"},
        {"Choir", "PAD", "trk.machine=0 trk.note=60 trk.poly2.wave=3 trk.poly2.level=50 trk.poly2.tune=12 trk.poly2.fine=6 trk.uni=3 trk.uni.det=24 trk.flt.type=5 trk.flt.freq=86 trk.flt.reso=30 trk.ins1.type=3 trk.amp.atk=80 trk.amp.sus=100 trk.amp.rel=90 trk.len=100 trk.vol=105 trk.send.b=96"},
        {"Sweep Pad", "PAD", "trk.machine=0 trk.note=57 trk.poly1.wave=1 trk.poly2.wave=1 trk.poly2.level=100 trk.poly2.fine=12 trk.flt.type=2 trk.flt.freq=72 trk.flt.reso=56 trk.lfo1.wave=1 trk.lfo1.rate=2 trk.lfo1.depth=104 trk.lfo1.phase=64 trk.lfo1.dest=4 trk.amp.atk=70 trk.amp.sus=100 trk.amp.rel=96 trk.len=100 trk.vol=84 trk.send.a=40 trk.send.b=90"},
        {"Sine Pad", "PAD", "trk.machine=0 trk.note=60 trk.nt2=37 trk.poly2.wave=3 trk.poly2.level=40 trk.poly2.fine=8 trk.lfo1.wave=0 trk.lfo1.rate=4 trk.lfo1.depth=80 trk.lfo1.dest=8 trk.amp.atk=86 trk.amp.sus=100 trk.amp.rel=100 trk.len=100 trk.vol=80 trk.send.b=100"},
        // --- Effekte ---------------------------------------------------------------------------
        {"Riser", "FX", "trk.machine=0 trk.note=60 trk.poly1.level=0 trk.poly2.level=0 trk.src.f=127 trk.flt.type=5 trk.flt.freq=40 trk.flt.reso=60 trk.lfo1.wave=6 trk.lfo1.rate=4 trk.lfo1.depth=127 trk.lfo1.dest=4 trk.lfo1.mode=1 trk.amp.atk=100 trk.amp.sus=100 trk.amp.rel=60 trk.len=127 trk.vol=112 trk.send.b=80"},
        {"Noise Hit", "FX", "trk.machine=2 trk.note=60 trk.src.a=0 trk.src.b=127 trk.amp.dec=74 trk.amp.sus=0 trk.flt.type=5 trk.flt.freq=80 trk.flt.reso=50 trk.vol=92 trk.send.a=40 trk.send.b=100"},
        {"Wind", "FX", "trk.machine=0 trk.note=60 trk.poly1.level=0 trk.poly2.level=0 trk.src.f=127 trk.flt.type=5 trk.flt.freq=70 trk.flt.reso=90 trk.lfo1.wave=4 trk.lfo1.rate=5 trk.lfo1.depth=100 trk.lfo1.dest=4 trk.lfo2.wave=0 trk.lfo2.rate=3 trk.lfo2.depth=100 trk.lfo2.dest=8 trk.amp.atk=90 trk.amp.sus=100 trk.amp.rel=100 trk.len=127 trk.vol=96 trk.send.b=90"},
        {"Lo-Fi Hit", "FX", "trk.machine=2 trk.note=36 trk.src.a=90 trk.src.b=40 trk.amp.dec=60 trk.amp.sus=0 trk.ins1.type=1 trk.ins1.crush=11 trk.ins1.rate=70 trk.vol=96 trk.send.b=40"},
    };
    n = (int)(sizeof s / sizeof *s);
    return s;
}

struct FactoryKit { const char* name; const char* sounds[NTRACKS]; };
inline const FactoryKit* factoryKits(int& n) {
    static const FactoryKit k[] = {
        {"Basic Beat", {"Kick", "Snare", "Closed Hat", "Open Hat", "Clap", "Tom", "Sine Bass", "Warm Pad"}},
        {"Acid House", {"Kick", "Clap", "Closed Hat", "Open Hat", "Rim", "Acid", "Saw Lead", "Warm Pad"}},
        {"Deep", {"Kick 808", "Rim", "Closed Hat", "Open Hat", "Snare", "Sub Bass", "E-Piano", "Glass Pad"}},
        {"Electro", {"Kick 808", "Clap", "Closed Hat", "Tom", "Rim", "FM Bass", "Square Lead", "Bell"}},
        {"Keys & Bass", {"Kick", "Snare", "Closed Hat", "Marimba", "Organ", "Saw Bass", "Pluck", "E-Piano"}},
        {"Techno", {"Kick Punch", "Clap Room", "Closed Hat", "Ride", "Rim", "Reese", "Chord Stab", "Noise Hit"}},
        {"Dub Techno", {"Kick Long", "Rim", "Shaker", "Open Hat", "Clap Room", "Sub Bass", "Dub Chord", "Dark Pad"}},
        {"Trap", {"Kick 808", "Snare Tight", "Closed Hat", "Open Hat", "Clap", "Rubber Bass", "Bell", "Sine Lead"}},
        {"Synthwave", {"Kick", "Snare Fat", "Closed Hat", "Low Tom", "High Tom", "Square Bass", "Brass", "Strings"}},
        {"Lo-Fi", {"Lo-Fi Hit", "Snare", "Shaker", "Rim", "Conga", "Sine Bass", "E-Piano", "Vibes"}},
        {"Chiptune", {"Kick Punch", "Snare Tight", "Closed Hat", "Zap", "Cowbell", "Square Bass", "Chip Lead", "Toy Piano"}},
        {"Ambient", {"Kick Long", "Shaker", "Ride", "Noise Hit", "Sine Pad", "Dark FM Bass", "Glass Pad", "Choir"}},
        {"Rave", {"Kick Dist", "Clap", "Closed Hat", "Crash", "Riser", "Wobble", "Supersaw", "Acid Lead"}},
    };
    n = (int)(sizeof k / sizeof *k);
    return k;
}

inline int factorySoundFind(const char* name) {
    int n; const FactorySound* s = factorySounds(n);
    for (int i = 0; i < n; i++) if (!strcmp(s[i].name, name)) return i;
    return -1;
}

// Einen Werksklang auf eine Spur legen. false = unbekannter Klang oder Zeile kaputt.
inline bool factorySoundApply(int index, Track& tr) {
    int n; const FactorySound* all = factorySounds(n);
    if (index < 0 || index >= n) return false;
    static const int smp = paramSlot(paramFind("trk.smp")), mach = paramSlot(paramFind("trk.machine"));
    const int16_t keepSample = tr.p[smp];
    for (int i = 0; i < NPARAMS; i++)
        if (PARAMS[i].scope == PS_TRACK) tr.p[paramSlot(i)] = PARAMS[i].def;
    tr.p[mach] = -1;                                    // damit machineSelect wirklich umschaltet
    bool ok = true;
    for (const char* q = all[index].spec; *q;) {
        while (*q == ' ') q++;
        if (!*q) break;
        char id[40]; int l = 0;
        while (*q && *q != '=' && *q != ' ' && l < (int)sizeof id - 1) id[l++] = *q++;
        id[l] = 0;
        if (*q != '=') { ok = false; break; }
        q++;
        int v = (int)strtol(q, (char**)&q, 10);
        const int p = paramFind(id);
        if (p < 0 || PARAMS[p].scope != PS_TRACK) { ok = false; continue; }
        if (p == paramFind("trk.machine")) machineSelect(tr.p, v);
        else tr.p[paramSlot(p)] = (int16_t)clampParam(p, v);
    }
    if (tr.p[mach] < 0) machineSelect(tr.p, 0);
    tr.p[smp] = keepSample;
    trackSetName(tr, all[index].name);
    return ok;
}
inline bool factoryKitApply(int index, Pattern& pt) {
    int n; const FactoryKit* k = factoryKits(n);
    if (index < 0 || index >= n) return false;
    bool ok = true;
    for (int t = 0; t < NTRACKS; t++) ok = factorySoundApply(factorySoundFind(k[index].sounds[t]), pt.t[t]) && ok;
    return ok;
}
