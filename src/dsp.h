// DSP-Bausteine. Alles ohne Zuweisung von Speicher, alles zustandsbehaftet in kleinen structs.
// Hier steht NUR Signalverarbeitung - kein Wissen ueber Sequencer, Parameter oder Dateien.
#pragma once
#include <math.h>
#include <stdint.h>

// --- Skalen: aus 0..127 werden musikalisch sinnvolle Groessen -------------------------------
// Die Tabelle in param.h kennt nur ganze Zahlen; die Bedeutung bekommen sie erst hier.
// Sie nehmen Fliesskomma, weil Werte zwischen zwei Steps GLEITEN koennen (Slides).
inline float pBip(float v)  { return (v - 64.0f) / 63.0f; }                 // -1 .. +1, Mitte 64
inline float pUni(float v)  { return v / 127.0f; }                          // 0 .. 1
inline float pTime(float v) { return 0.001f * powf(10.0f, 4.0f * v / 127.0f); } // 1 ms .. 10 s
inline float pFreq(float v) { return 20.0f * powf(900.0f, v / 127.0f); }    // 20 Hz .. 18 kHz
inline float dbToLin(float db) { return db <= -60.0f ? 0.0f : powf(10.0f, db / 20.0f); }
// 100 = 0 dB (Einheitsverstaerkung), 0 = Stille, 127 = +6 dB.
inline float pLevel(float v) {
    if (v <= 0.0f) return 0.0f;
    float db = v <= 100.0f ? (v - 100.0f) * (60.0f / 99.0f) : (v - 100.0f) * (6.0f / 27.0f);
    return dbToLin(db);
}
// Unisono: DETUNE 0..127 -> groesste Verstimmung 0..50 Cent (die aeusseren Stimmen)
inline float uniDetuneCents(float v) { return v * 50.0f / 127.0f; }
inline float noteHz(float n) { return 440.0f * powf(2.0f, (n - 69.0f) / 12.0f); }

// Winzige Werte kosten auf manchen Kernen sehr viel Zeit - sie werden hart auf null gesetzt.
inline float undenorm(float x) { return (x > -1e-20f && x < 1e-20f) ? 0.0f : x; }

// Weiche Begrenzung am Ausgang: bis -3 dB voellig unveraendert, darueber sanft bis genau 1.0.
// Hardware klingt an der Grenze gnaedig; hartes Abschneiden erzeugt scharfe Obertoene.
inline float softClip(float x) {
    float a = x < 0.0f ? -x : x;
    if (a <= 0.7f) return x;
    float y = 0.7f + 0.3f * tanhf((a - 0.7f) / 0.3f);
    return x < 0.0f ? -y : y;
}

// --- Oszillator mit PolyBLEP ------------------------------------------------------------------
// Ein naiver Sprung erzeugt Aliasing bis hinunter in den hoerbaren Bereich. PolyBLEP glaettet
// genau die zwei Samples um jeden Sprung und ist dabei billig genug fuer viele Stimmen.
struct Osc {
    float ph = 0.0f, inc = 0.0f;
    void setHz(float hz, float sr) { inc = hz / sr; if (inc > 0.49f) inc = 0.49f; }
    void reset(float p = 0.0f) { ph = p; }
    static float blep(float t, float dt) {
        if (t < dt)          { t /= dt;      return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt)   { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }
    void advance() { ph += inc; if (ph >= 1.0f) ph -= 1.0f; }
    float saw() const  { return 2.0f * ph - 1.0f - blep(ph, inc); }
    float pulse(float width) const {   // width 0.02 .. 0.98
        float p2 = ph + (1.0f - width); if (p2 >= 1.0f) p2 -= 1.0f;
        return (ph < width ? 1.0f : -1.0f) - blep(ph, inc) + blep(p2, inc);
    }
    float sine() const { return sinf(6.2831853f * ph); }
    // Saege und Puls zusammen: der Sprung bei Phase 0 (blep) gehoert zu beiden und wird nur
    // einmal gerechnet. Gleiche Rechnung wie saw()/pulse() einzeln - bitgleiches Ergebnis.
    void sawPulse(float width, float& sw, float& pu) const {
        float b0 = blep(ph, inc);
        float p2 = ph + (1.0f - width); if (p2 >= 1.0f) p2 -= 1.0f;
        sw = 2.0f * ph - 1.0f - b0;
        pu = (ph < width ? 1.0f : -1.0f) - b0 + blep(p2, inc);
    }
};

// --- Filter: TPT/ZDF-State-Variable (Zavalishin) -----------------------------------------------
// Bleibt auch bei schneller Modulation der Eckfrequenz stabil und liefert LP/BP/HP gleichzeitig.
// Reihenfolge = Reihenfolge in der Auswahl: Tiefpaesse, Hochpaesse, Bandpaesse, dann die Formenden.
enum FltType : uint8_t { FLT_LP = 0, FLT_LP24, FLT_LADDER, FLT_HP, FLT_HP24, FLT_BP, FLT_BP24,
                         FLT_PEAK, FLT_NOTCH, FLT_COMBP, FLT_COMBN, FLT_VOWEL, FLT_N };
// Typen, die MultiFlt rechnet (der Rest: eine Svf-Stufe bzw. die Ladder)
inline bool fltMulti(FltType t) {
    return t == FLT_LP24 || t == FLT_HP24 || t == FLT_BP24 || t == FLT_PEAK
        || t == FLT_COMBP || t == FLT_COMBN || t == FLT_VOWEL;
}
// Die Koeffizienten werden NICHT je Sample berechnet (tanf ist teuer), sondern auf der
// Steuerrate - set() aufrufen, dann viele Samples lang run().
struct Svf {
    float ic1 = 0.0f, ic2 = 0.0f;
    float a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, k = 1.0f;
    void reset() { ic1 = ic2 = 0.0f; }
    // Nur die Koeffizienten uebernehmen, den Zustand des anderen Kanals behalten.
    Svf coefOnly(const Svf& z) const { Svf r = z; r.a1 = a1; r.a2 = a2; r.a3 = a3; r.k = k; return r; }
    void set(float fc, float q, float sr) {
        if (fc < 20.0f) fc = 20.0f;
        float nyq = sr * 0.49f; if (fc > nyq) fc = nyq;
        float g = tanf(3.14159265f * fc / sr);
        k = 1.0f / (q < 0.5f ? 0.5f : q);
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    float run(float x, FltType type) {
        float v3 = x - ic2;
        float v1 = a1 * ic1 + a2 * v3;
        float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = undenorm(2.0f * v1 - ic1);
        ic2 = undenorm(2.0f * v2 - ic2);
        float hp = x - k * v1 - v2;
        switch (type) {
        case FLT_LP:    return v2;
        case FLT_BP:    return v1;
        case FLT_HP:    return hp;
        case FLT_PEAK:  return v2 - hp;         // Resonanzspitze, Bass und Hoehen bleiben
        default:        return hp + v2;         // Notch
        }
    }
};

// --- Huellkurve ------------------------------------------------------------------------------
// Analoge Bauart: jedes Segment laeuft auf ein Ziel zu (einpolig). Das klingt natuerlicher als
// gerade Rampen und braucht pro Sample nur eine Multiplikation.
struct Env {
    enum Stage : uint8_t { OFF, ATK, DEC, SUS, REL };
    Stage st = OFF;
    float v = 0.0f, ca = 0.0f, cd = 0.0f, cr = 0.0f, sus = 0.0f;
    static float coef(float sec, float sr) {
        if (sec < 0.0002f) sec = 0.0002f;
        return expf(-1.0f / (sec * sr));
    }
    void setup(float a, float d, float s, float r, float sr) {
        ca = coef(a * 0.4f, sr); cd = coef(d * 0.4f, sr); cr = coef(r * 0.4f, sr); sus = s;
    }
    void gate()    { st = ATK; }
    void release() { if (st != OFF) st = REL; }
    void kill()    { st = OFF; v = 0.0f; }
    bool done() const { return st == OFF; }
    float tick() {
        switch (st) {
        case ATK: v = 1.3f + (v - 1.3f) * ca; if (v >= 1.0f) { v = 1.0f; st = DEC; } break;
        // Auch nach OBEN (SUS ueber 0 dB): gleiten statt springen - der Sprung war ein Knacks je Note.
        case DEC: v = sus + (v - sus) * cd;   if (v <= sus + 0.0005f && v >= sus - 0.0005f) { v = sus; st = SUS; } break;
        case SUS: v = sus; break;
        case REL: v *= cr; if (v < 0.0001f) { v = 0.0f; st = OFF; } break;
        default:  v = 0.0f;
        }
        return v;
    }
};

// --- Ladder: der analoge 24-dB-Tiefpass ---------------------------------------------------
// Vier TPT-Einpoler hintereinander, Rueckkopplung vom Ausgang an den Eingang, und eine weiche
// Saettigung im Eingang - so wie die Transistorkette im Original. Bei viel Resonanz pfeift er,
// laut wird er dabei nicht: die Saettigung haelt ihn im Zaum. Bass wird bei Resonanz leiser,
// auch das wie im Original - ein Teil wird zurueckgegeben (Kompensation).
struct Ladder {
    float s[4] = {0, 0, 0, 0};
    float G = 0.0f, k = 0.0f;
    void reset() { s[0] = s[1] = s[2] = s[3] = 0.0f; }
    void set(float fc, float q, float sr) {
        if (fc < 20.0f) fc = 20.0f;
        float nyq = sr * 0.45f; if (fc > nyq) fc = nyq;
        float g = tanf(3.14159265f * fc / sr);
        G = g / (1.0f + g);
        k = (q - 0.7f) / 11.0f * 3.9f;                    // RESO 0..127 -> 0 .. knapp Selbstoszillation
        if (k < 0.0f) k = 0.0f;
    }
    static float sat(float x) {
        if (x > 3.0f) return 1.0f;
        if (x < -3.0f) return -1.0f;
        float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }
    float run(float x) {
        // Rueckkopplung aus dem letzten Zustand (eine Probe Verzoegerung - bei 48 kHz unhoerbar)
        float u = sat((x * (1.0f + 0.5f * k)) - k * s[3]);
        for (int i = 0; i < 4; i++) {
            float v = (u - s[i]) * G;
            float y = v + s[i];
            s[i] = undenorm(y + v);
            u = y;
        }
        return u;
    }
};

// --- Die uebrigen Filtertypen: alle aus SVF-Stufen oder einem Kamm --------------------------
// Je Kanal eine Instanz. set() auf der Steuerrate, run() je Sample - wie Svf.
//  LP24/HP24/BP24: zwei SVF hintereinander, die Resonanz nur in der zweiten (sonst pfeift es
//                  doppelt); BP24 normiert, damit die Mitte nicht mit der Resonanz lauter wird
//  PEAK:          Spitze bei FREQ, alles andere bleibt (gut fuer Drums und Formanten von Hand)
//  COMB+ / COMB-: Kammfilter, FREQ = Tonhoehe des Kamms, RESO = Rueckkopplung (gesaettigt)
//  VOWEL:         drei Formanten (A-E-I-O-U ueber FREQ), RESO macht sie schmaler
struct MultiFlt {
    enum { CN = 4096 };
    Svf a, b, c;
    float ka = 1.0f, kb = 1.0f, kc = 1.0f;     // Normierung der Bandpaesse (k der Stufe)
    float ga = 1.0f, gb = 0.0f, gc = 0.0f;     // Formant-Pegel
    float* cb = nullptr; int cw = 0;           // Kamm-Puffer (vom Besitzer gestellt)
    float cd = 1.0f, cg = 0.0f, cn = 1.0f;     // Verzoegerung (Samples), Rueckkopplung, Ausgangspegel
    void reset() { a.reset(); b.reset(); c.reset(); if (cb) for (int i = 0; i < CN; i++) cb[i] = 0.0f; cw = 0; }
    // Koeffizienten eines anderen Kanals uebernehmen, eigener Zustand bleibt.
    void coefFrom(const MultiFlt& o) {
        a = a.coefOnly(o.a); b = b.coefOnly(o.b); c = c.coefOnly(o.c);
        a.k = o.a.k; ka = o.ka; kb = o.kb; kc = o.kc; ga = o.ga; gb = o.gb; gc = o.gc;
        cd = o.cd; cg = o.cg; cn = o.cn;
    }
    static void formants(float pos, float f[3]) {
        static const float V[5][3] = {{730, 1090, 2440}, {530, 1840, 2480}, {270, 2290, 3010},
                                      {570, 840, 2410}, {300, 870, 2240}};       // A E I O U
        if (pos < 0.0f) pos = 0.0f;
        if (pos > 4.0f) pos = 4.0f;
        int i = (int)pos; if (i > 3) i = 3;
        float t = pos - (float)i;
        for (int k = 0; k < 3; k++) f[k] = V[i][k] + (V[i + 1][k] - V[i][k]) * t;
    }
    void set(FltType t, float fc, float q, float sr) {
        switch (t) {
        case FLT_LP24: case FLT_HP24: case FLT_BP24:
            a.set(fc, t == FLT_BP24 ? 0.7f + (q - 0.7f) * 0.35f : 0.707f, sr);
            b.set(fc, q, sr); ka = a.k; break;
        case FLT_PEAK:
            a.set(fc, q, sr); break;
        case FLT_COMBP: case FLT_COMBN: {
            float lo = sr / (float)(CN - 4);
            if (fc < lo) fc = lo;
            float hi = sr * 0.45f; if (fc > hi) fc = hi;
            cd = sr / fc;
            cg = (q - 0.7f) / 11.0f * 0.96f; if (cg < 0.0f) cg = 0.0f;
            cn = 1.0f - 0.6f * cg;
            break; }
        case FLT_VOWEL: {
            // FREQ 20 Hz .. 20 kHz -> Vokal A .. U (logarithmisch)
            float pos = log2f((fc < 20.0f ? 20.0f : fc) / 20.0f) / 9.97f * 4.0f;
            float f[3]; formants(pos, f);
            float qq = 4.0f + (q - 0.7f) * 1.6f;
            a.set(f[0], qq, sr); b.set(f[1], qq, sr); c.set(f[2], qq, sr);
            ka = a.k; kb = b.k; kc = c.k; ga = 1.0f; gb = 0.6f; gc = 0.35f;
            break; }
        default: break;
        }
    }
    float run(float x, FltType t) {
        switch (t) {
        case FLT_LP24: return b.run(a.run(x, FLT_LP), FLT_LP);
        case FLT_HP24: return b.run(a.run(x, FLT_HP), FLT_HP);
        case FLT_BP24: return b.run(ka * a.run(x, FLT_BP), FLT_BP);
        case FLT_PEAK: return a.run(x, FLT_PEAK);
        case FLT_COMBP: case FLT_COMBN: {
            if (!cb) return x;
            float rp = (float)cw - cd; if (rp < 0.0f) rp += (float)CN;
            int i0 = (int)rp; float fr = rp - (float)i0; int i1 = i0 + 1; if (i1 >= CN) i1 = 0;
            float d = cb[i0] + (cb[i1] - cb[i0]) * fr;
            float y = x + (t == FLT_COMBP ? cg : -cg) * Ladder::sat(d);
            cb[cw] = undenorm(y); if (++cw >= CN) cw = 0;
            return y * cn; }
        case FLT_VOWEL:
            return 2.2f * (ga * ka * a.run(x, FLT_BP) + gb * kb * b.run(x, FLT_BP) + gc * kc * c.run(x, FLT_BP));
        default: return x;
        }
    }
};

// --- Frequenzgang: fuer die Kurven in den Oberflaechen ------------------------------------------
// Aus genau den Koeffizienten, die set() ausrechnet - die Kurve zeigt, was man hoert (ohne die
// Saettigung, die nur bei grossen Pegeln greift). Ergebnis in dB.
struct Cx { double re, im; };
inline Cx cxMul(Cx a, Cx b) { return {a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re}; }
inline Cx cxDiv(Cx a, Cx b) { double d = b.re * b.re + b.im * b.im; if (d < 1e-30) d = 1e-30;
                              return {(a.re * b.re + a.im * b.im) / d, (a.im * b.re - a.re * b.im) / d}; }
inline Cx cxAdd(Cx a, Cx b) { return {a.re + b.re, a.im + b.im}; }
inline Cx cxScale(Cx a, double k) { return {a.re * k, a.im * k}; }
// SVF-Stufe bei der vorverzerrten Frequenz w = tan(pi*hz/sr): LP, BP (roh, wie run()) und HP
inline void svfResp(const Svf& f, double w, Cx& lp, Cx& bp, Cx& hp) {
    double g = f.a1 > 0.0f ? (double)f.a2 / f.a1 : 1.0;
    double x = w / g;                                   // s = j*x
    Cx d = {1.0 - x * x, f.k * x};
    lp = cxDiv({1, 0}, d); bp = cxDiv({0, x}, d); hp = cxDiv({-x * x, 0}, d);
}
inline double fltResponseDb(FltType t, float fc, float q, float hz, float sr) {
    const double w = tanf((float)(3.14159265358979 * (hz < sr * 0.4999f ? hz : sr * 0.4999f) / sr));
    Cx h = {1, 0}, lp, bp, hp;
    if (t == FLT_LADDER) {
        Ladder l; l.set(fc, q, sr);
        double g = l.G / (1.0 - l.G), x = w / g;
        Cx h1 = cxDiv({1, 0}, {1, x}), h4 = cxMul(cxMul(h1, h1), cxMul(h1, h1));
        h = cxDiv(cxScale(h4, 1.0 + 0.5 * l.k), cxAdd({1, 0}, cxScale(h4, l.k)));
    } else if (!fltMulti(t)) {
        Svf f; f.set(fc, q, sr); svfResp(f, w, lp, bp, hp);
        h = t == FLT_LP ? lp : t == FLT_HP ? hp : t == FLT_BP ? bp : cxAdd(lp, hp);   // NOTCH = LP + HP
    } else {
        MultiFlt m; m.set(t, fc, q, sr);
        Cx l2, b2, h2;
        switch (t) {
        case FLT_LP24: svfResp(m.a, w, lp, bp, hp); svfResp(m.b, w, l2, b2, h2); h = cxMul(lp, l2); break;
        case FLT_HP24: svfResp(m.a, w, lp, bp, hp); svfResp(m.b, w, l2, b2, h2); h = cxMul(hp, h2); break;
        case FLT_BP24: svfResp(m.a, w, lp, bp, hp); svfResp(m.b, w, l2, b2, h2); h = cxMul(cxScale(bp, m.ka), b2); break;
        case FLT_PEAK: svfResp(m.a, w, lp, bp, hp); h = {lp.re - hp.re, lp.im - hp.im}; break;
        case FLT_COMBP: case FLT_COMBN: {
            double ph = 2.0 * 3.14159265358979 * hz / sr * m.cd, sg = t == FLT_COMBP ? m.cg : -m.cg;
            h = cxDiv({m.cn, 0}, {1.0 - sg * cosf((float)ph), sg * sinf((float)ph)}); break; }
        case FLT_VOWEL: {
            Cx sum = {0, 0};
            const Svf* st[3] = {&m.a, &m.b, &m.c}; const float kk[3] = {m.ka, m.kb, m.kc}, gg[3] = {m.ga, m.gb, m.gc};
            for (int i = 0; i < 3; i++) { svfResp(*st[i], w, lp, bp, hp); sum = cxAdd(sum, cxScale(bp, kk[i] * gg[i])); }
            h = cxScale(sum, 2.2); break; }
        default: break;
        }
    }
    float mag = sqrtf((float)(h.re * h.re + h.im * h.im));
    return mag < 1e-6 ? -120.0 : 20.0 * log10f(mag);
}

// --- Glaettung fuer Parameter, die sich waehrend eines Tons aendern ---------------------------
struct Smooth {
    float v = 0.0f, c = 0.0f;
    void setup(float ms, float sr) { c = expf(-1.0f / (0.001f * ms * sr)); }
    void jump(float x) { v = x; }
    float run(float x) { v = x + (v - x) * c; return undenorm(v); }
};
