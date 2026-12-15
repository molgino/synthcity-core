#pragma once
// Werksklaenge und Werks-Kits: fertige Startpunkte, die jede Huelle (Geraet, Web, Plugin)
// gleich anbietet. Ein Klang ist eine Zeile "id=wert id=wert ..." - nur, was vom Grundwert
// abweicht. Angewendet wird er wie ein geladener Sound: alle Spurparameter auf den Grundwert,
// dann die Machine waehlen (deren eigene Startwerte), dann die Zeile. Steps, Locks, Laenge
// und der Sample-Platz der Spur bleiben, wie sie sind.
#include "engine.h"

struct FactorySound { const char* name; const char* cat; const char* spec; };

// Machines: 0 POLY, 1 FM, 2 DRUM. Zeiten (atk/dec/rel): 0 = 1 ms .. 127 = 10 s, logarithmisch.
// Pegel (vol/sus/send): 100 = 0 dB. Filtertyp: 0 LP, 1 BP, 2 HP, 3 NOTCH, 4 LADDER.
inline const FactorySound* factorySounds(int& n) {
    static const FactorySound s[] = {
        // --- Drums -----------------------------------------------------------------------------
        {"Kick", "DRUM", "trk.machine=2 trk.note=29 trk.src.a=96 trk.src.b=6 trk.amp.dec=58 trk.amp.sus=0 trk.flt.freq=90 trk.vol=112"},
        {"Kick 808", "DRUM", "trk.machine=2 trk.note=26 trk.src.a=70 trk.src.c=50 trk.src.e=24 trk.amp.dec=86 trk.amp.sus=0 trk.vol=100"},
        {"Snare", "DRUM", "trk.machine=2 trk.note=50 trk.src.a=40 trk.src.b=92 trk.amp.dec=42 trk.amp.sus=0 trk.flt.freq=104 trk.vol=106 trk.send.b=60"},
        {"Clap", "DRUM", "trk.machine=2 trk.note=55 trk.src.a=10 trk.src.b=120 trk.amp.dec=40 trk.amp.sus=0 trk.flt.type=1 trk.flt.freq=96 trk.flt.reso=30 trk.vol=104 trk.send.b=50"},
        {"Closed Hat", "DRUM", "trk.machine=2 trk.note=80 trk.src.a=0 trk.src.b=127 trk.amp.dec=16 trk.amp.sus=0 trk.flt.type=2 trk.flt.freq=96 trk.vol=100 trk.pan=72"},
        {"Open Hat", "DRUM", "trk.machine=2 trk.note=80 trk.src.a=0 trk.src.b=127 trk.amp.dec=56 trk.amp.sus=0 trk.flt.type=2 trk.flt.freq=92 trk.vol=96 trk.pan=56"},
        {"Tom", "DRUM", "trk.machine=2 trk.note=45 trk.src.a=60 trk.src.b=8 trk.src.c=40 trk.amp.dec=62 trk.amp.sus=0 trk.vol=100 trk.send.b=30"},
        {"Rim", "DRUM", "trk.machine=2 trk.note=76 trk.src.a=30 trk.src.b=30 trk.amp.dec=22 trk.amp.sus=0 trk.flt.type=2 trk.flt.freq=70 trk.vol=104"},
        // --- Bass ------------------------------------------------------------------------------
        {"Sine Bass", "BASS", "trk.machine=0 trk.note=36 trk.amp.dec=80 trk.amp.sus=80 trk.amp.rel=30 trk.vol=106"},
        {"Sub Bass", "BASS", "trk.machine=0 trk.note=36 trk.src.e=70 trk.amp.dec=84 trk.amp.sus=86 trk.amp.rel=34 trk.vol=100"},
        {"Saw Bass", "BASS", "trk.machine=0 trk.note=36 trk.poly1.wave=1 trk.poly2.wave=1 trk.poly2.level=70 trk.poly2.tune=-12 trk.src.a=72 trk.flt.type=4 trk.flt.freq=52 trk.flt.reso=30 trk.flt.env=100 trk.amp.dec=72 trk.amp.sus=50 trk.amp.rel=30 trk.vol=106"},
        {"Acid", "BASS", "trk.machine=0 trk.note=36 trk.poly1.wave=1 trk.flt.type=4 trk.flt.freq=38 trk.flt.reso=104 trk.flt.env=112 trk.amp.dec=62 trk.amp.sus=60 trk.amp.rel=24 trk.glide=36 trk.vmode=2 trk.vol=112"},
        {"FM Bass", "BASS", "trk.machine=1 trk.note=36 trk.src.c=1 trk.src.d=64 trk.src.h=56 trk.fm2.ratio=100 trk.fm2.level=60 trk.fm3.level=0 trk.fm4.level=0 trk.amp.dec=82 trk.amp.sus=0 trk.amp.rel=30 trk.vol=92"},
        // --- Leads & Keys ----------------------------------------------------------------------
        {"Saw Lead", "LEAD", "trk.machine=0 trk.note=60 trk.poly1.wave=1 trk.poly2.wave=1 trk.poly2.level=100 trk.src.a=92 trk.flt.freq=96 trk.flt.reso=20 trk.amp.sus=100 trk.amp.rel=44 trk.vol=88 trk.send.a=40 trk.send.b=40"},
        {"Square Lead", "LEAD", "trk.machine=0 trk.note=60 trk.poly1.wave=2 trk.poly1.pw=50 trk.flt.freq=100 trk.amp.sus=100 trk.amp.rel=40 trk.glide=30 trk.vmode=2 trk.vol=94 trk.send.a=50"},
        {"Pluck", "LEAD", "trk.machine=0 trk.note=60 trk.poly1.wave=1 trk.poly2.wave=2 trk.poly2.level=60 trk.poly2.pw=30 trk.flt.freq=44 trk.flt.env=112 trk.amp.dec=72 trk.amp.sus=0 trk.amp.rel=50 trk.vol=96 trk.send.a=60 trk.send.b=50"},
        {"E-Piano", "KEYS", "trk.machine=1 trk.note=60 trk.src.c=33 trk.src.d=70 trk.src.h=84 trk.fm2.ratio=100 trk.fm2.level=42 trk.fm3.ratio=100 trk.fm3.level=60 trk.fm4.ratio=1400 trk.fm4.level=14 trk.amp.dec=104 trk.amp.sus=0 trk.amp.rel=60 trk.vol=100 trk.send.b=40"},
        {"Bell", "KEYS", "trk.machine=1 trk.note=72 trk.src.c=33 trk.src.h=96 trk.fm2.ratio=350 trk.fm2.level=56 trk.fm3.ratio=200 trk.fm3.level=40 trk.fm4.ratio=519 trk.fm4.level=30 trk.amp.dec=108 trk.amp.sus=0 trk.amp.rel=90 trk.vol=90 trk.send.a=40 trk.send.b=70"},
        {"Marimba", "KEYS", "trk.machine=1 trk.note=60 trk.src.c=1 trk.src.h=34 trk.fm2.ratio=400 trk.fm2.level=40 trk.fm3.level=0 trk.fm4.level=0 trk.amp.dec=80 trk.amp.sus=0 trk.amp.rel=40 trk.vol=92 trk.send.b=40"},
        {"Organ", "KEYS", "trk.machine=0 trk.note=60 trk.poly2.wave=3 trk.poly2.level=60 trk.poly2.tune=12 trk.src.e=50 trk.amp.sus=100 trk.amp.rel=26 trk.vol=88 trk.send.b=40"},
        // --- Pads ------------------------------------------------------------------------------
        {"Warm Pad", "PAD", "trk.machine=0 trk.note=57 trk.poly1.wave=1 trk.poly2.wave=1 trk.poly2.level=100 trk.poly2.fine=12 trk.src.a=80 trk.src.g=30 trk.flt.freq=66 trk.flt.reso=16 trk.amp.atk=78 trk.amp.dec=100 trk.amp.sus=92 trk.amp.rel=96 trk.len=100 trk.vol=80 trk.send.b=90"},
        {"Glass Pad", "PAD", "trk.machine=1 trk.note=60 trk.src.c=33 trk.src.d=72 trk.fm2.ratio=200 trk.fm2.level=25 trk.fm3.ratio=300 trk.fm3.level=70 trk.fm4.ratio=400 trk.fm4.level=15 trk.amp.atk=84 trk.amp.sus=90 trk.amp.rel=100 trk.len=100 trk.vol=90 trk.send.a=30 trk.send.b=96"},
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
    return ok;
}
inline bool factoryKitApply(int index, Pattern& pt) {
    int n; const FactoryKit* k = factoryKits(n);
    if (index < 0 || index >= n) return false;
    bool ok = true;
    for (int t = 0; t < NTRACKS; t++) ok = factorySoundApply(factorySoundFind(k[index].sounds[t]), pt.t[t]) && ok;
    return ok;
}
