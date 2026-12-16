// Beweise fuer Meilenstein 1. Jede Pruefung steht fuer eine Zusage aus dem Konzept.
#include "../src/model.h"
#include "../src/seq.h"
#include "../src/queue.h"
#include "../src/sample.h"
#include "../src/preset.h"
#include "../src/factory.h"
#include "../src/text.h"
#include "../src/dsp.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <vector>

static int pass = 0, fail = 0;
static const char* curCase = "";
#define CHECK(c, ...) do { if (c) pass++; else { fail++; printf("  FEHLER [%s] ", curCase); printf(__VA_ARGS__); printf("\n"); } } while (0)

struct Rec : Sink {
    struct R { int64_t at; int track, step, note, vel; EvKind kind; int off; };
    std::vector<R> r;
    int64_t base = 0;
    void ev(const Ev& e, int off) override { r.push_back({e.at, e.track, e.step, e.note, e.vel, e.kind, off}); }
};

static void demoPattern(Project& P) {
    projectInit(P);
    P.pat[0].used = 1;
    Track& tr = P.pat[0].t[0];
    tr.len = 16;
    for (int s = 0; s < 16; s += 4) tr.s[s].on = 1;
}

// 1 - Das Dokument: speichern, laden, Fremdes ueberlebt, Neues bekommt seinen Standard
static void testDoc() {
    curCase = "Dokument";
    static Project P; demoPattern(P);
    P.g[paramSlot(paramFind("bpm"))] = 137;
    Track& tr = P.pat[0].t[0];
    tr.p[paramSlot(paramFind("trk.flt.freq"))] = 90;
    tr.s[4].setLock(paramSlot(paramFind("trk.flt.freq")), 20, 1);
    tr.s[8].on = 2;

    static Doc d; projectToDoc(P, d);
    // eine ID, die diese Programmversion NICHT kennt - sie stammt aus einer spaeteren
    d.set("pat.0.trk.0.zukunft.regler", 42);
    CHECK(d.save("/tmp/sc-test.txt"), "speichern fehlgeschlagen");

    static Doc d2; CHECK(d2.load("/tmp/sc-test.txt"), "laden fehlgeschlagen");
    static Project Q; projectFromDoc(d2, Q);
    CHECK(Q.g[paramSlot(paramFind("bpm"))] == 137, "Tempo nicht wiederhergestellt (%d)", Q.g[paramSlot(paramFind("bpm"))]);
    CHECK(Q.pat[0].t[0].p[paramSlot(paramFind("trk.flt.freq"))] == 90, "Spurwert nicht wiederhergestellt");
    const int sustain = paramSlot(paramFind("trk.amp.sus"));
    CHECK(tr.p[sustain] == 100 && Q.pat[0].t[0].p[sustain] == 100, "0 dB sustain survives a new project round trip");
    static Doc legacy;
    legacy.set("pat.0.used", 1);
    legacy.set("pat.0.trk.1.amp.sus", 63);
    static Project fromLegacy;
    projectFromDoc(legacy, fromLegacy);
    CHECK(fromLegacy.pat[0].t[0].p[sustain] == 0 && fromLegacy.pat[0].t[1].p[sustain] == 63,
          "legacy sustain defaults and stored values are preserved");
    CHECK(fromLegacy.pat[1].t[0].p[sustain] == 100, "unused patterns keep the new sustain default");
    const Lock* l = Q.pat[0].t[0].s[4].findLock(paramSlot(paramFind("trk.flt.freq")));
    CHECK(l && l->val == 20 && l->slide == 1, "Lock mit Slide nicht wiederhergestellt");
    CHECK(Q.pat[0].t[0].s[8].on == 2, "trigless Step nicht wiederhergestellt");
    CHECK(Q.pat[0].t[0].s[0].on == 1 && Q.pat[0].t[0].s[1].on == 0, "Steps nicht wiederhergestellt");

    // Zurueckschreiben: die unbekannte ID ist noch da
    static Doc d3; projectToDoc(Q, d3);
    for (int i = 0; i < d2.n; i++) if (!d3.has(d2.e[i].k)) d3.set(d2.e[i].k, d2.e[i].v);   // was wir nicht kennen, bleibt
    CHECK(d3.get("pat.0.trk.0.zukunft.regler", -1) == 42, "unbekannte ID ueberlebt das Laden nicht");
}

static void testDenseProject() {
    curCase = "Dichtes Projekt";
    static Project source, loaded;
    static Doc doc, roundTrip;
    projectInit(source);
    const int slot = paramSlot(paramFind("trk.flt.freq"));
    for (Pattern& pattern : source.pat) {
        for (Track& track : pattern.t) {
            track.len = NSTEPS;
            for (Step& step : track.s) {
                step.on = 1;
                step.setLock(slot, 80, 0);
            }
        }
    }
    projectToDoc(source, doc);
    const char* path = "/tmp/sc-dense-project.txt";
    CHECK(!doc.overflow && doc.save(path), "dichtes Projekt passt nicht ins Dokument");
    CHECK(roundTrip.load(path), "dichtes Projekt laesst sich nicht laden");
    projectFromDoc(roundTrip, loaded);
    const Step& last = loaded.pat[NPATTERNS - 1].t[NTRACKS - 1].s[NSTEPS - 1];
    const Lock* lock = last.findLock(slot);
    CHECK(last.on == 1 && lock && lock->val == 80, "letzter Trig oder Lock verloren");

    doc.limit = doc.n + 100;                     // Notbremse: kuenstlich tief, sonst 4 Mio.
    for (int i = 0; i <= 200; i++) {
        char key[DOC_KEY];
        snprintf(key, sizeof key, "test.%d", i);
        doc.set(key, i);
    }
    doc.limit = DOC_MAX;
    CHECK(doc.overflow, "Dokument meldet den Ueberlauf nicht");
    char text[128];
    CHECK(!doc.writeText(text, sizeof text), "unvollstaendiger Text wurde exportiert");
    CHECK(!doc.save(path), "unvollstaendiges Dokument wurde gespeichert");
    CHECK(roundTrip.load(path) && roundTrip.get("pat.15.trk.7.st.127", 0) == 1,
          "vorherige Datei wurde ersetzt");
    remove(path);
}

// Der schlimmste Fall, den das Modell halten kann: jedes Pattern, jede Spur (auch FX), jeder
// Step mit allen 12 Locks, jeder Lock mit Slide. Frueher war bei 48 000 Eintraegen Schluss -
// schon 16 x 8 x 64 Steps mit 8 Locks liessen sich nicht mehr speichern.
static void testWorstCaseProject() {
    curCase = "Groesstes Projekt";
    static Project source, loaded;
    static Doc doc, back;
    projectInit(source);
    int slots[NLOCKS], ns = 0;
    for (int i = 0; i < NPARAMS && ns < NLOCKS; i++)
        if (PARAMS[i].scope == PS_TRACK && (PARAMS[i].flags & PF_LOCK)) slots[ns++] = paramSlot(i);
    CHECK(ns == NLOCKS, "nicht genug lockbare Parameter fuer den Test");
    for (int pi = 0; pi < NPATTERNS; pi++) {
        Pattern& pt = source.pat[pi];
        pt.used = 1;
        for (int t = 0; t < NTRACKS; t++) {
            Track& tr = pt.t[t];
            tr.len = NSTEPS;
            for (int s = 0; s < NSTEPS; s++) {
                tr.s[s].on = 1;
                for (int l = 0; l < NLOCKS; l++) tr.s[s].setLock(slots[l], (int16_t)(1 + (s + l + pi) % 100), 1);
            }
        }
    }
    doc.clear();
    projectToDoc(source, doc);
    printf("  groesstes Projekt: %d Eintraege\n", doc.n);
    CHECK(!doc.overflow && doc.n > 400000, "groesstes Projekt passt nicht ins Dokument");
    const char* text = doc.text();
    CHECK(text != nullptr, "groesstes Projekt laesst sich nicht als Text schreiben");
    if (!text) return;
    printf("  als Text: %.1f MB\n", strlen(text) / 1048576.0);
    // Text zurueck in ein Dokument (wie beim Laden) und ins Projekt
    static TextBuf copy;
    char* t = copy.reserve(strlen(text));
    memcpy(t, text, strlen(text) + 1);
    back.clear();
    for (char* line = t; line && *line;) {
        char* nl = strchr(line, '\n'); if (nl) *nl = 0;
        char* eq = strchr(line, '=');
        if (eq) { *eq = 0; char* e = eq - 1; while (e > line && *e == ' ') *e-- = 0; back.set(line, (int32_t)strtol(eq + 1, nullptr, 10)); }
        line = nl ? nl + 1 : nullptr;
    }
    CHECK(!back.overflow && back.n == doc.n, "beim Zuruecklesen gehen Eintraege verloren");
    projectInit(loaded);
    projectFromDoc(back, loaded);
    bool same = true;
    for (int pi = 0; pi < NPATTERNS && same; pi++)
        for (int t = 0; t < NTRACKS && same; t++)
            for (int s = 0; s < NSTEPS && same; s++) {
                const Step& a = source.pat[pi].t[t].s[s];
                const Step& b = loaded.pat[pi].t[t].s[s];
                if (a.on != b.on || a.nLock != b.nLock) same = false;
                for (int l = 0; l < a.nLock && same; l++) {
                    const Lock* x = b.findLock(a.lock[l].slot);
                    if (!x || x->val != a.lock[l].val || x->slide != a.lock[l].slide) same = false;
                }
            }
    CHECK(same, "groesstes Projekt kommt nicht unveraendert zurueck");
}

// 2 - Ein Projekt laedt, NACHDEM ein Parameter dazugekommen ist: das Versprechen des Dokuments
static void testNeuerParameter() {
    curCase = "Projekt ueberlebt neue Parameter";
    static Project P; demoPattern(P);
    static Doc alt; projectToDoc(P, alt);
    alt.save("/tmp/sc-alt.txt");
    // Die "alte" Datei kennt trk.flt.reso nicht, weil es dort auf dem Standard stand.
    // Eine neue Version mit mehr Parametern laedt sie trotzdem - fehlende bekommen den Standard.
    static Doc d; d.load("/tmp/sc-alt.txt");
    static Project Q; projectFromDoc(d, Q);
    int slot = paramSlot(paramFind("trk.flt.reso"));
    CHECK(Q.pat[0].t[0].p[slot] == PARAMS[paramFind("trk.flt.reso")].def,
          "fehlender Parameter bekommt nicht seinen Standardwert (%d)", Q.pat[0].t[0].p[slot]);
    CHECK(!d.has("pat.0.trk.0.flt.reso"), "Standardwerte stehen unnoetig in der Datei");
}

// 3 - Der Scheduler: gleiche Events, egal wie der Host die Bloecke schneidet
static void renderBlocks(Project& P, int block, int frames, Rec& rec, double bpm = 120.0) {
    Seq s; s.sr = 48000; s.bpm = bpm; s.start();
    for (int done = 0; done < frames; done += block) {
        int n = frames - done < block ? frames - done : block;
        s.process(P, 0, n, rec);
    }
}
static void testBlockgroessen() {
    curCase = "Blockgroesse aendert nichts";
    static Project P; demoPattern(P);
    const int frames = 48000 * 4;
    Rec a, b, c;
    renderBlocks(P, 64, frames, a);
    renderBlocks(P, 1, frames, b);
    renderBlocks(P, 977, frames, c);
    CHECK(a.r.size() == 8, "4 s bei 120 BPM = 8 Trigs, nicht %zu", a.r.size());
    CHECK(a.r.size() == b.r.size() && a.r.size() == c.r.size(),
          "unterschiedlich viele Events: %zu / %zu / %zu", a.r.size(), b.r.size(), c.r.size());
    size_t n = a.r.size() < b.r.size() ? a.r.size() : b.r.size();
    bool same = true;
    for (size_t i = 0; i < n; i++) if (a.r[i].at != b.r[i].at || a.r[i].at != c.r[i].at) same = false;
    CHECK(same, "Events liegen bei anderer Blockgroesse woanders");
    // 120 BPM, 16tel = 0,125 s = 6000 Samples
    CHECK(a.r.size() >= 2 && a.r[1].at - a.r[0].at == 4 * 6000, "Abstand der Trigs falsch (%lld)",
          (long long)(a.r[1].at - a.r[0].at));
}

// 4 - Micro-Timing nach vorn: der Sonderfall von frueher gibt es nicht mehr
static void testMicro() {
    curCase = "Micro-Timing";
    static Project P; demoPattern(P);
    Track& tr = P.pat[0].t[0];
    int slot = paramSlot(paramFind("trk.micro"));
    tr.s[4].setLock(slot, 12);    // -50 % eines Steps
    tr.s[8].setLock(slot, 36);    // +50 %
    Rec r; renderBlocks(P, 128, 48000 * 2, r);
    CHECK(r.r.size() >= 3, "zu wenige Events");
    int64_t sp = 6000;
    CHECK(r.r[1].at == 4 * sp - sp / 2, "Step 4 nicht eine halbe Stepdauer FRUEHER (%lld)", (long long)r.r[1].at);
    CHECK(r.r[2].at == 8 * sp + sp / 2, "Step 8 nicht eine halbe Stepdauer spaeter (%lld)", (long long)r.r[2].at);
    for (size_t i = 0; i < r.r.size(); i++) CHECK(r.r[i].off >= 0, "negativer Versatz im Block");
}

// 5 - Conditions, Wahrscheinlichkeit als Condition, PRE sieht durch
static void testConditions() {
    curCase = "Conditions";
    {   // 1ST / !1ST ueber zwei Durchlaeufe
        static Project P; projectInit(P); P.pat[0].used = 1;
        Track& tr = P.pat[0].t[0]; tr.len = 4;
        tr.s[0].on = 1; tr.s[0].setLock(paramSlot(paramFind("trk.cond")), CND_1ST);
        tr.s[2].on = 1; tr.s[2].setLock(paramSlot(paramFind("trk.cond")), CND_N1ST);
        Rec r; renderBlocks(P, 256, 6000 * 8, r);
        int n1 = 0, n2 = 0;
        for (auto& e : r.r) { if (e.step == 0) n1++; if (e.step == 2) n2++; }
        CHECK(n1 == 1, "1ST spielt %d mal statt einmal", n1);
        CHECK(n2 == 1, "!1ST spielt %d mal statt einmal (zweiter Durchlauf)", n2);
    }
    {   // A:B - jeder zweite Durchlauf
        static Project P; projectInit(P); P.pat[0].used = 1;
        Track& tr = P.pat[0].t[0]; tr.len = 4;
        tr.s[0].on = 1; tr.s[0].setLock(paramSlot(paramFind("trk.cond")), condAB(1, 2, false));
        Rec r; renderBlocks(P, 256, 6000 * 16, r);
        CHECK(r.r.size() == 2, "1:2 spielt %zu mal statt zweimal in vier Durchlaeufen", r.r.size());
    }
    {   // Wahrscheinlichkeit IST eine Condition: PRE folgt ihr
        static Project P; projectInit(P); P.pat[0].used = 1;
        Track& tr = P.pat[0].t[0]; tr.len = 4;
        tr.s[0].on = 1; tr.s[0].setLock(paramSlot(paramFind("trk.cond")), condProb(50));
        tr.s[1].on = 1;                                                     // ohne Condition - PRE sieht hindurch
        tr.s[2].on = 1; tr.s[2].setLock(paramSlot(paramFind("trk.cond")), CND_PRE);
        Rec r; renderBlocks(P, 256, 6000 * 4 * 40, r);
        int a = 0, c = 0, both = 0, loops = 0;
        bool sawA = false;
        for (auto& e : r.r) {
            if (e.step == 0) { a++; sawA = true; }
            if (e.step == 2) { c++; if (sawA) both++; }
            if (e.step == 1) { if (!sawA) loops++; sawA = false; }
        }
        CHECK(a > 5 && a < 35, "50 %% Wahrscheinlichkeit trifft %d von 40 mal", a);
        CHECK(c == a, "PRE folgt dem Zufall nicht (%d Zufall, %d PRE)", a, c);
    }
}

// 6 - Polymetrik: zwei Spuren mit verschiedener Laenge laufen auseinander
static void testPolymetrik() {
    curCase = "Polymetrik";
    static Project P; projectInit(P); P.pat[0].used = 1;
    P.pat[0].t[0].len = 16; P.pat[0].t[0].s[0].on = 1;
    P.pat[0].t[1].len = 12; P.pat[0].t[1].s[0].on = 1;
    Rec r; renderBlocks(P, 512, 6000 * 48, r);
    int n0 = 0, n1 = 0;
    for (auto& e : r.r) (e.track == 0 ? n0 : n1)++;
    CHECK(n0 == 3, "16er-Spur spielt %d mal in 48 Steps", n0);
    CHECK(n1 == 4, "12er-Spur spielt %d mal in 48 Steps", n1);
}

// 7 - Ratchets: ein Step wird in gleiche Teile geteilt
static void testRatchet() {
    curCase = "Ratchets";
    static Project P; projectInit(P); P.pat[0].used = 1;
    Track& tr = P.pat[0].t[0]; tr.len = 4;
    tr.s[0].on = 1; tr.s[0].setLock(paramSlot(paramFind("trk.ratchet")), 3);
    Rec r; renderBlocks(P, 128, 6000 * 4, r);
    CHECK(r.r.size() == 3, "%zu Anschlaege statt 3", r.r.size());
    if (r.r.size() == 3) CHECK(r.r[1].at == 2000 && r.r[2].at == 4000, "Ratchets nicht gleich verteilt (%lld, %lld)",
                               (long long)r.r[1].at, (long long)r.r[2].at);
}

// 8 - Die Warteschlange: Reihenfolge bleibt, voll laeuft sie nicht ueber
// Scenes: zwei Werte-Ebenen je Spur, dazwischen faehrt der Morph-Regler.
static void testScenes() {
    curCase = "Scenes und Morph";
    const int sl = paramSlot(paramFind("trk.flt.freq"));
    static Project P; demoPattern(P);
    P.pat[0].sc[0][0].set(sl, 30);
    P.pat[0].sc[1][0].set(sl, 110);
    P.pat[0].t[0].p[sl] = 70;

    CHECK(sceneValue(P.pat[0], 0, sl, 0.0f) == 30.0f, "Morph 0 ist nicht Scene A");
    CHECK(sceneValue(P.pat[0], 0, sl, 1.0f) == 110.0f, "Morph 1 ist nicht Scene B");
    CHECK(sceneValue(P.pat[0], 0, sl, 0.5f) == 70.0f, "die Mitte liegt nicht dazwischen");
    // Spur 1 hat keine Scene - dort bleibt der Grundwert stehen
    CHECK(sceneValue(P.pat[0], 1, sl, 0.7f) == (float)P.pat[0].t[1].p[sl], "Spur ohne Scene wandert");
    // Nur EINE Seite belegt: dann wird gegen den Grundwert gefahren
    static Project R; demoPattern(R);
    R.pat[0].t[0].p[sl] = 60;
    R.pat[0].sc[1][0].set(sl, 120);
    CHECK(sceneValue(R.pat[0], 0, sl, 0.0f) == 60.0f, "halbe Scene: A ist nicht der Grundwert");
    CHECK(sceneValue(R.pat[0], 0, sl, 1.0f) == 120.0f, "halbe Scene: B fehlt");
    // Ein Wert laesst sich wieder entfernen - dann gilt dort der Grundwert.
    static Project S2; demoPattern(S2);
    S2.pat[0].t[0].p[sl] = 77;
    S2.pat[0].sc[0][0].set(sl, 10);
    CHECK(S2.pat[0].sc[0][0].clear(sl), "ein Scene-Wert laesst sich nicht entfernen");
    CHECK(!S2.pat[0].sc[0][0].clear(sl), "ein schon entfernter Wert wird nochmal entfernt");
    CHECK(sceneValue(S2.pat[0], 0, sl, 0.0f) == 77.0f, "nach dem Entfernen gilt nicht der Grundwert");
    // Ein Lock schlaegt die Scene
    P.pat[0].t[0].s[4].setLock(sl, 15);
    CHECK(effectiveF(P.pat[0], 0, 4, sl, 1.0f) == 15.0f, "Lock verliert gegen die Scene");

    static Doc d; projectToDoc(P, d);
    CHECK(d.save("/tmp/sc-scene.txt"), "speichern fehlgeschlagen");
    static Doc d2; CHECK(d2.load("/tmp/sc-scene.txt"), "laden fehlgeschlagen");
    static Project Q; projectFromDoc(d2, Q);
    const Lock* a = Q.pat[0].sc[0][0].find(sl);
    const Lock* b = Q.pat[0].sc[1][0].find(sl);
    CHECK(a && a->val == 30, "Scene A ueberlebt den Rundlauf nicht");
    CHECK(b && b->val == 110, "Scene B ueberlebt den Rundlauf nicht");
    CHECK(Q.pat[0].sc[0][1].n == 0, "eine Spur ohne Scene bekommt beim Laden Werte");
}

// Namen im Dokument: der Vorrat merkt sich, welche Samples ein Projekt verlangt.
static void testSampleDoc() {
    curCase = "Samples im Dokument";
    static Doc d; d.clear();
    d.set("bpm", 128);
    d.setStr("smp.0.name", "kick 909");
    CHECK(d.get("bpm", 0) == 128, "Zahl verloren");
    CHECK(!strcmp(d.getStr("smp.0.name", "?"), "kick 909"), "Name verloren");
    CHECK(!strcmp(d.getStr("gibtsnicht", "-"), "-"), "fehlender Name liefert keinen Standard");
    CHECK(d.isNumber("-12") && !d.isNumber("12a") && !d.isNumber(""), "Zahlentest falsch");
    CHECK(d.save("/tmp/sc-smp.txt"), "speichern fehlgeschlagen");
    static Doc d2; CHECK(d2.load("/tmp/sc-smp.txt"), "laden fehlgeschlagen");
    CHECK(d2.get("bpm", 0) == 128, "Zahl ueberlebt den Rundlauf nicht");
    CHECK(!strcmp(d2.getStr("smp.0.name", "?"), "kick 909"), "Name ueberlebt den Rundlauf nicht");

    static SamplePool pool;
    pool.clear();
    static float t[64];
    for (int i = 0; i < 64; i++) t[i] = 0.5f;
    CHECK(pool.set(2, t, 32, 44100.0f, "snare", false, 2), "Stereo-Sample abgelehnt");
    CHECK(pool.s[2].ch == 2 && pool.s[2].n == 32, "Stereo falsch abgelegt");
    static Doc d3; d3.clear();
    poolToDoc(pool, d3);
    CHECK(!strcmp(d3.getStr("smp.2.name", ""), "snare"), "Name nicht im Dokument");
    CHECK(d3.get("smp.2.rate", 0) == 44100 && d3.get("smp.2.ch", 0) == 2, "Daten nicht im Dokument");

    // Ein leerer Vorrat laedt das Projekt: der Platz wird zum Wunsch, nicht zum Klang.
    static SamplePool leer;
    leer.clear();
    poolFromDoc(d3, leer);
    CHECK(leer.wanted(2), "der verlangte Platz ist kein Wunsch");
    CHECK(leer.empty(2), "ein Wunsch gilt als belegt");
    CHECK(!strcmp(leer.s[2].name, "snare") && leer.s[2].ch == 2, "der Wunsch kennt den Namen nicht");
    CHECK(!leer.wanted(0), "ein unbenutzter Platz wird zum Wunsch");

    // Was schon da ist und denselben Namen traegt, bleibt liegen.
    poolFromDoc(d3, pool);
    CHECK(pool.s[2].n == 32 && !pool.wanted(2), "ein vorhandenes Sample wird weggeworfen");
}

// Klaenge und Kits: Rundlauf, Sequenz bleibt, Sample-Platz wird gefunden oder gewuenscht
static void testPresets() {
    curCase = "Klaenge und Kits";
    static int SL_FREQ = paramSlot(paramFind("trk.flt.freq")), SL_SMP = paramSlot(paramFind("trk.smp"));
    static int SL_INS = paramSlot(paramFind("trk.ins1.type")), SL_NOTE = paramSlot(paramFind("trk.note"));
    static Project P; projectInit(P);
    static SamplePool pool; pool.clear();
    static float wav[64];
    pool.set(5, wav, 32, 48000.0f, "kick 909", false, 1);
    pool.s[5].cuts[0] = 10; pool.s[5].cutCount = 1;
    Track& src = P.pat[0].t[0];
    machineSelect(src.p, MACHINE_SAMPLE);
    src.p[SL_SMP] = 5; src.p[SL_FREQ] = 33; src.p[SL_INS] = INS_CRUSH; src.p[SL_NOTE] = 50;
    static Doc d; d.clear(); d.setStr("kind", "sound");
    soundToDoc(src, pool, d, "");
    CHECK(!d.has("trk.smp") || d.get("trk.smp", -1) == 5, "Platznummer");
    CHECK(!strcmp(d.getStr("smp.name", ""), "kick 909") && d.get("smp.cut.0", 0) == 10, "Sample fehlt im Klang");

    // Auf eine andere Spur mit Steps und Locks: Klang kommt, Sequenz bleibt.
    Track& dst = P.pat[1].t[3];
    dst.len = 12; dst.s[2].on = 1; dst.s[2].setLock(SL_FREQ, 99, 0); dst.p[SL_FREQ] = 120;
    uint64_t taken = 0;
    int r = soundFromDoc(d, "", dst, pool, taken);
    CHECK(r == SOUND_OK, "vorhandenes Sample nicht gefunden (%d)", r);
    CHECK(dst.p[SL_FREQ] == 33 && dst.p[SL_INS] == INS_CRUSH && dst.p[SL_NOTE] == 50 && dst.p[SL_SMP] == 5, "Klang nicht uebernommen");
    CHECK(!memcmp(dst.p, src.p, sizeof dst.p), "Klang nicht bitgleich");
    CHECK(dst.len == 12 && dst.s[2].on && dst.s[2].findLock(SL_FREQ) && dst.s[2].findLock(SL_FREQ)->val == 99,
          "Steps/Locks/Laenge veraendert");

    // In ein Projekt ohne das Sample: erster freier Platz wird zum Wunsch, mit Slices.
    static SamplePool other; other.clear();
    other.set(0, wav, 32, 48000.0f, "hat", false, 1);
    Track fresh; projectInit(P); fresh = P.pat[0].t[1];
    taken = 0;
    r = soundFromDoc(d, "", fresh, other, taken);
    CHECK(r == SOUND_SAMPLE_WANTED && fresh.p[SL_SMP] == 1, "Wunsch nicht auf Platz 1 (%d, %d)", r, fresh.p[SL_SMP]);
    CHECK(other.wanted(1) && !strcmp(other.s[1].name, "kick 909") && other.s[1].cutCount == 1, "Wunsch unvollstaendig");
    CHECK(other.s[0].n == 32, "belegter Platz ueberschrieben");

    // Vorrat voll: Spur behaelt ihren Platz.
    static SamplePool full; full.clear();
    for (int i = 0; i < SMP_SLOTS; i++) { char n[8]; snprintf(n, sizeof n, "s%d", i); full.set(i, wav, 8, 48000.0f, n, false, 1); }
    fresh.p[SL_SMP] = 7; taken = 0;
    CHECK(soundFromDoc(d, "", fresh, full, taken) == SOUND_NO_SLOT && fresh.p[SL_SMP] == 7, "voller Vorrat falsch behandelt");

    // Alter Klang ohne neuere Parameter: Fehlendes bekommt den Standard.
    static Doc old; old.clear(); old.set("trk.flt.freq", 40);
    taken = 0;
    soundFromDoc(old, "", fresh, other, taken);
    CHECK(fresh.p[SL_FREQ] == 40 && fresh.p[SL_INS] == PARAMS[paramFind("trk.ins1.type")].def, "Standardwerte fehlen");

    // Kit: acht Spuren, zwei mit demselben Sample bekommen denselben Platz.
    projectInit(P);
    for (int t = 0; t < NTRACKS; t++) P.pat[0].t[t].p[SL_FREQ] = (int16_t)(10 + t);
    machineSelect(P.pat[0].t[2].p, MACHINE_SAMPLE); P.pat[0].t[2].p[SL_SMP] = 5;
    machineSelect(P.pat[0].t[6].p, MACHINE_SAMPLE); P.pat[0].t[6].p[SL_SMP] = 5;
    static Doc kd; kd.clear();
    kitToDoc(P.pat[0], pool, kd);
    static SamplePool empty; empty.clear();
    r = kitFromDoc(kd, P.pat[4], empty);
    bool same = true;
    for (int t = 0; t < NTRACKS; t++) if (memcmp(P.pat[4].t[t].p, P.pat[0].t[t].p, sizeof P.pat[0].t[t].p) && t != 2 && t != 6) same = false;
    CHECK(same, "Kit-Spuren nicht gleich");
    CHECK(r == SOUND_SAMPLE_WANTED && P.pat[4].t[2].p[SL_SMP] == 0 && P.pat[4].t[6].p[SL_SMP] == 0 && !empty.s[1].name[0],
          "Kit belegt fuer dasselbe Sample zwei Plaetze");
}

// BITS des Crushers zaehlt jetzt rueckwaerts (crush); alte Dateien mit ".bits" werden umgerechnet.
static void testCrushMigration() {
    curCase = "BITS-Richtung";
    static int SL_CR = paramSlot(paramFind("trk.ins1.crush"));
    static Project P; projectInit(P);
    static Doc d; d.clear();
    P.pat[0].used = 1; P.pat[0].t[0].p[SL_CR] = 13;
    projectToDoc(P, d);
    char k[DOC_KEY]; docKeyTrack(k, sizeof k, 0, 0, "trk.ins1.crush");
    CHECK(d.get(k, -1) == 13, "neuer Name nicht geschrieben");
    char old[DOC_KEY]; docKeyTrack(old, sizeof old, 0, 0, "trk.ins1.bits");
    char old2[DOC_KEY]; docKeyTrack(old2, sizeof old2, 0, 1, "trk.ins1.bits");
    char old3[DOC_KEY]; docKeyTrack(old3, sizeof old3, 0, 2, "trk.ins1.bits");
    static Doc a; a.clear();
    a.set("pat.0.used", 1); a.set(old, 4); a.set(old2, 1); a.set(old3, 16);
    static Project Q; projectFromDoc(a, Q);
    CHECK(Q.pat[0].t[0].p[SL_CR] == 13, "4 Bit wird nicht 13 (%d)", Q.pat[0].t[0].p[SL_CR]);
    CHECK(Q.pat[0].t[1].p[SL_CR] == 16, "1 Bit wird nicht 16");
    CHECK(Q.pat[0].t[2].p[SL_CR] == 1, "16 Bit wird nicht 1");
    CHECK(Q.pat[0].t[3].p[SL_CR] == 0, "ohne Angabe nicht AUS");
    char tx[32]; paramText(PARAMS[paramFind("trk.ins1.crush")], 13, tx, sizeof tx);
    CHECK(!strcmp(tx, "4 bit"), "Anzeige: %s", tx);
    paramText(PARAMS[paramFind("trk.ins1.crush")], 1, tx, sizeof tx);
    CHECK(!strcmp(tx, "16 bit"), "Anzeige nach dem ersten Schritt: %s", tx);
}

// Spurlaenge und Notenlaenge LEN teilten sich frueher einen Schluessel im Dokument
static void testLenKey() {
    curCase = "Spurlaenge vs. LEN";
    static int SL_LEN = paramSlot(paramFind("trk.len"));
    static Project P; projectInit(P);
    P.pat[0].used = 1;
    P.pat[0].t[4].len = 16; P.pat[0].t[4].p[SL_LEN] = 49;      // nur LEN geaendert
    P.pat[0].t[2].len = 32;                                      // nur die Spurlaenge
    P.pat[0].t[3].len = 7;  P.pat[0].t[3].p[SL_LEN] = 90;      // beides
    static Doc d; d.clear(); projectToDoc(P, d);
    static Project Q; projectFromDoc(d, Q);
    CHECK(Q.pat[0].t[4].len == 16 && Q.pat[0].t[4].p[SL_LEN] == 49, "LEN 49 macht die Spur %d Steps lang", Q.pat[0].t[4].len);
    CHECK(Q.pat[0].t[2].len == 32 && Q.pat[0].t[2].p[SL_LEN] == 12, "Spurlaenge 32 veraendert LEN (%d)", Q.pat[0].t[2].p[SL_LEN]);
    CHECK(Q.pat[0].t[3].len == 7 && Q.pat[0].t[3].p[SL_LEN] == 90, "beides geaendert: nicht beides zurueck");
    // Alte Datei (ohne fmt.steps): die Spurlaenge steht unter ".len" wie bisher
    static Doc a; a.clear(); a.set("pat.0.used", 1); a.set("pat.0.trk.2.len", 32);
    static Project R; projectFromDoc(a, R);
    CHECK(R.pat[0].t[2].len == 32, "alte Datei: Spurlaenge nicht gelesen");
}

// Tonart: einrasten und stufenweise gehen.
static void testScale() {
    curCase = "Tonart";
    const int DUR = 1, PMOLL = 9;
    CHECK(scaleQuant(60, 0, DUR) == 60, "C liegt nicht in C-Dur");
    CHECK(scaleQuant(61, 0, DUR) == 60, "C# rastet nicht auf C ein (Gleichstand: der tiefere)");
    CHECK(scaleQuant(66, 0, DUR) == 65, "F# rastet nicht auf F ein");
    CHECK(scaleQuant(61, 0, 0) == 61, "chromatisch rastet etwas ein");
    CHECK(scaleStep(64, 0, DUR, +1) == 65, "von E eine Stufe hoch ist nicht F");
    CHECK(scaleStep(60, 0, DUR, -1) == 59, "von C eine Stufe runter ist nicht H");
    CHECK(scaleStep(57, 9, PMOLL, +1) == 60, "A-Moll-Pentatonik: von A hoch ist nicht C");
    CHECK(scaleStep(60, 0, 0, +1) == 61, "chromatisch ist eine Stufe kein Halbton");
    // Jede Tonleiter: einrasten liefert immer einen Ton der Leiter, auch in anderen Tonarten
    bool alle = true;
    for (int sc = 0; sc < NSCALES; sc++)
        for (int root = 0; root < 12; root++)
            for (int n = 20; n < 110; n++)
                if (!scaleHas(scaleQuant(n, root, sc), root, sc)) alle = false;
    CHECK(alle, "einrasten liefert einen Ton ausserhalb der Leiter");
}

static void testQueue() {
    curCase = "Befehls-Warteschlange";
    Queue<8> q;
    for (int i = 0; i < 8; i++) CHECK(q.push({Cmd::PARAM, (int16_t)i, 0, 0, i * 10}), "push %d abgelehnt", i);
    CHECK(!q.push({Cmd::PARAM, 9, 0, 0, 0}), "volle Queue nimmt noch an");
    for (int i = 0; i < 8; i++) { Cmd c; CHECK(q.pop(c) && c.a == i && c.v == i * 10, "Reihenfolge bei %d", i); }
    Cmd c; CHECK(!q.pop(c), "leere Queue gibt etwas heraus");
}


// Neue Filtertypen: stabil, und jeder tut, was sein Name sagt
static float fltRms(FltType t, float fc, float q, float sigHz, bool noise = false) {
    static float buf[MultiFlt::CN];
    MultiFlt m; m.cb = buf; m.reset();
    const float sr = 48000.0f; m.set(t, fc, q, sr);
    double e = 0; uint32_t r = 12345;
    for (int i = 0; i < 48000; i++) {
        float x;
        if (noise) { r = r * 1664525u + 1013904223u; x = (float)((int32_t)r) / 2147483648.0f; }
        else x = sinf(6.2831853f * sigHz * i / sr);
        float y = m.run(x, t);
        if (i > 4800) e += (double)y * y;
    }
    return (float)sqrt(e / (48000 - 4801));
}
static void testFilters() {
    curCase = "Filter";
    CHECK(PARAMS[paramFind("trk.flt.type")].hi == FLT_N - 1, "TYPE reicht nicht bis zum letzten Filter");
    for (int t = 0; t < FLT_N; t++)
        for (float q : {0.7f, 6.0f, 11.7f})
            if (fltMulti((FltType)t))
            for (float fc : {20.0f, 300.0f, 5000.0f, 22000.0f}) {
                float v = fltRms((FltType)t, fc, q, 0, true);
                CHECK(v == v && v < 6.0f, "%s q=%.1f fc=%.0f laeuft weg: %f", fltTypeName(t), q, fc, v);
            }
    // 24 dB: zwei Oktaven ueber der Eckfrequenz deutlich leiser als 12 dB
    float lp12, lp24;
    { Svf a; a.set(500, 0.707f, 48000); double e = 0; for (int i = 0; i < 48000; i++) { float y = a.run(sinf(6.2831853f * 2000 * i / 48000.0f), FLT_LP); if (i > 4800) e += y * y; } lp12 = (float)sqrt(e / 43199); }
    lp24 = fltRms(FLT_LP24, 500, 0.707f, 2000);
    CHECK(lp24 < lp12 * 0.3f, "LP24 daempft nicht staerker als LP12: %f gegen %f", lp24, lp12);
    CHECK(fltRms(FLT_LP24, 500, 0.707f, 100) > 0.6f, "LP24 laesst den Bass nicht durch");
    CHECK(fltRms(FLT_HP24, 2000, 0.707f, 200) < 0.01f && fltRms(FLT_HP24, 500, 0.707f, 4000) > 0.6f, "HP24 trennt nicht");
    CHECK(fltRms(FLT_BP24, 1000, 3, 1000) > 0.4f && fltRms(FLT_BP24, 1000, 3, 100) < 0.05f, "BP24 trennt nicht");
    CHECK(fltRms(FLT_PEAK, 1000, 8, 1000) > fltRms(FLT_PEAK, 1000, 8, 3000) * 3, "PEAK hebt seine Frequenz nicht hervor");
    // Kamm: Grundton bei FREQ verstaerkt, halber Abstand (COMB+) ausgeloescht
    CHECK(fltRms(FLT_COMBP, 200, 11, 200) > fltRms(FLT_COMBP, 200, 11, 300) * 3, "COMB+ verstaerkt seinen Ton nicht");
    CHECK(fltRms(FLT_COMBN, 200, 11, 100) > fltRms(FLT_COMBN, 200, 11, 200) * 3, "COMB- hat keine Spitze bei der halben Frequenz");
    // Vokal: A hat Energie bei 730 Hz, I bei 2290 Hz
    float fA = 20.0f, fI = 20.0f * exp2f(9.97f * 2.0f / 4.0f);
    CHECK(fltRms(FLT_VOWEL, fA, 3, 730) > fltRms(FLT_VOWEL, fA, 3, 2290) * 1.5f, "VOWEL A hat keinen ersten Formanten bei 730 Hz");
    CHECK(fltRms(FLT_VOWEL, fI, 3, 2290) > fltRms(FLT_VOWEL, fI, 3, 730) * 1.5f, "VOWEL I hat keinen zweiten Formanten bei 2290 Hz");
    char n[32]; paramText(PARAMS[paramFind("trk.flt.type")], 11, n, sizeof n);
    CHECK(!strcmp(n, "VOWEL"), "TYPE 11 heisst nicht VOWEL: %s", n);
    // Die Kurve fuer die Oberflaeche: LP24 faellt doppelt so steil wie LP12, Resonanz hebt die Ecke
    float d12 = (float)fltResponseDb(FLT_LP, 500, 0.707f, 4000, 48000), d24 = (float)fltResponseDb(FLT_LP24, 500, 0.707f, 4000, 48000);
    CHECK(d12 < -30 && d24 < d12 * 1.7f, "Kurve LP12/LP24 falsch: %.1f / %.1f dB", d12, d24);
    CHECK(fltResponseDb(FLT_LP, 1000, 8, 1000, 48000) > 15, "Resonanz hebt die Kurve nicht");
    CHECK(fabs(fltResponseDb(FLT_HP24, 500, 0.707f, 8000, 48000)) < 1.0, "HP24 laesst die Hoehen nicht durch");
    // Kurve und Klang passen zusammen: gemessener Pegel gegen berechneten, je Typ bei einer Frequenz
    for (int t = 0; t < FLT_N; t++) {
        if (t == FLT_LADDER) continue;                    // die Ladder saettigt schon bei Vollpegel
        float meas = 20.0f * log10f(fltRms((FltType)t, 800, 3, 1200) * 1.41421f + 1e-6f);
        float calc = (float)fltResponseDb((FltType)t, 800, 3, 1200, 48000);
        if (!fltMulti((FltType)t)) {                       // LP/HP/BP/NOTCH: einstufig ueber Svf
            Svf a; a.set(800, 3, 48000); double e = 0;
            for (int i = 0; i < 48000; i++) { float y = a.run(sinf(6.2831853f * 1200 * i / 48000.0f), (FltType)t); if (i > 4800) e += y * y; }
            meas = 20.0f * log10f((float)sqrt(e / 43199) * 1.41421f + 1e-6f);
        }
        CHECK(fabsf(meas - calc) < 1.5f, "%s: Kurve %.1f dB, gemessen %.1f dB", fltTypeName(t), calc, meas);
    }
}

// Ein Step nimmt NLOCKS verschiedene Locks; der naechste wird abgelehnt (nicht still verschluckt),
// und ein schon vorhandener laesst sich auch auf einem vollen Step weiter aendern.
static void testLockLimit() {
    curCase = "Lock-Grenze";
    CHECK(NLOCKS >= 24, "nur %d Locks je Step", (int)NLOCKS);
    Step st{};
    int n = 0, slot = 0;
    for (; slot < 200 && n < NLOCKS; slot++) if (st.setLock(slot, 10, 1)) n++;
    CHECK(n == NLOCKS, "nur %d von %d Locks gesetzt", n, (int)NLOCKS);
    CHECK(!st.setLock(slot + 1, 10, 1), "ein Lock ueber der Grenze wurde angenommen");
    CHECK(st.setLock(0, 42, 1), "ein vorhandener Lock laesst sich auf einem vollen Step nicht aendern");
}

// Spurnamen: ein geladener Klang heisst wie er heisst, auch nach Speichern und Laden.
static void testTrackNames() {
    curCase = "Spurnamen";
    static Project P; projectInit(P);
    int ns; const FactorySound* fs = factorySounds(ns);
    int kick808 = factorySoundFind("Kick 808");
    CHECK(kick808 >= 0 && factorySoundApply(kick808, P.pat[0].t[0]), "Kick 808 laedt nicht");
    CHECK(!strcmp(P.pat[0].t[0].name, "Kick 808"), "Name nach dem Laden: '%s'", P.pat[0].t[0].name);
    trackSetName(P.pat[0].t[1], "808");                       // steht im Dokument als Zahl
    trackSetName(P.pat[0].t[2], "A very long sound name");     // wird gekuerzt, nicht ueberlaufen
    CHECK(strlen(P.pat[0].t[2].name) == 15, "langer Name nicht gekuerzt");
    P.pat[0].used = 1;
    static Doc d; d.clear(); projectToDoc(P, d);
    const char* path = "/tmp/synthcity-names-test.txt";
    CHECK(d.save(path), "Speichern geht nicht");
    static Doc e; CHECK(e.load(path), "Laden geht nicht");
    static Project Q; projectInit(Q); projectFromDoc(e, Q);
    CHECK(!strcmp(Q.pat[0].t[0].name, "Kick 808"), "nach Laden: '%s'", Q.pat[0].t[0].name);
    CHECK(!strcmp(Q.pat[0].t[1].name, "808"), "Zahlen-Name nach Laden: '%s'", Q.pat[0].t[1].name);
    CHECK(!strcmp(Q.pat[0].t[2].name, P.pat[0].t[2].name), "gekuerzter Name nach Laden: '%s'", Q.pat[0].t[2].name);
    CHECK(Q.pat[0].t[3].name[0] == 0, "Spur ohne Klang hat einen Namen: '%s'", Q.pat[0].t[3].name);
    // Kits: jede Spur bekommt den Namen ihres Klangs
    CHECK(factoryKitApply(0, Q.pat[1]), "Kit 0 laedt nicht");
    int nk; const FactoryKit* k = factoryKits(nk);
    CHECK(!strcmp(Q.pat[1].t[1].name, k[0].sounds[1]), "Kit-Spur 2 heisst '%s'", Q.pat[1].t[1].name);
    // Ein Klang aus einer Datei bringt seinen Namen mit
    static SamplePool pool; pool.clear();
    static Doc sd; sd.clear(); soundToDoc(Q.pat[1].t[1], pool, sd, "");
    static Track tr; uint64_t taken = 0; soundFromDoc(sd, "", tr, pool, taken);
    CHECK(!strcmp(tr.name, Q.pat[1].t[1].name), "Klang aus Datei heisst '%s'", tr.name);
    patternClear(Q, 1);
    CHECK(Q.pat[1].t[1].name[0] == 0, "Leeren laesst den Namen stehen");
    (void)fs; remove(path);
}

int main() {
    testTrackNames();
    testLockLimit();
    testFilters();
    testDoc();
    testDenseProject();
    testWorstCaseProject();
    testNeuerParameter();
    testBlockgroessen();
    testMicro();
    testConditions();
    testPolymetrik();
    testRatchet();
    testScenes();
    testSampleDoc();
    testPresets();
    testCrushMigration();
    testLenKey();
    testScale();
    testQueue();
    printf("%s: %d Pruefungen ok, %d Fehler\n", fail ? "FEHLGESCHLAGEN" : "OK", pass, fail);
    return fail ? 1 : 0;
}
