#include "../web/bridge.cpp"

static int failures = 0;
#define CHECK(condition) do { if (!(condition)) { printf("FAIL %d: %s\n", __LINE__, #condition); failures++; } } while (0)

static void testSlices() {
    scInit(48000);
    scLoad("");
    static float ones[4800] = {};
    for (int i = 960; i < 1200; i++) ones[i] = 0.7f;
    for (int i = 2880; i < 3120; i++) ones[i] = 0.9f;
    CHECK(scSmpSet(0, ones, 4800, 48000, "break", 0, 1));
    CHECK(scSmpSliceTransients(0) >= 1);
    scSmpSliceGrid(0, 4);
    CHECK(scSmpCutCount(0) == 3 && scSmpCut(0, 0) == 1200);
    CHECK(scSmpCutMove(0, 0, 960));
    CHECK(!scSmpCutMove(0, 0, 2450));
    CHECK(scSmpSliceAt(0, 960) == 1);
    CHECK(scSmpCutRemove(0, 1) && scSmpCutCount(0) == 2);
    CHECK(scSmpCutAdd(0, 2700) == 1);

    const int slice = knobSlot(MachChop::C_SLICE);
    const int follow = knobSlot(MachChop::C_FOLLOW);
    scSetMachine(0, 4);
    scSet(0, MachSmpl::slotSmp(), 0);
    scSet(0, follow, 127);
    scStepSet(0, 0, 1);
    scStepSet(0, 2, 2);
    scStepSet(0, 5, 1);
    scStepSet(0, 9, 1);
    scLockSet(0, 5, slice, 2, 1);
    CHECK(scSliceLocks(0, 0) == 3);
    CHECK(scLockGet(0, 0, slice) == 0 && scLockGet(0, 5, slice) == 1 && scLockGet(0, 9, slice) == 2);
    CHECK(scLockGet(0, 2, slice) == -32768 && scLockGet(0, 9, follow) == 0);
    CHECK(scSliceLocksUndo(0) && scLockGet(0, 5, slice) == 2 && scLockSlide(0, 5, 0));
    CHECK(scSliceLocks(0, 987654321u) == 3);
    int random = scLockGet(0, 5, slice);
    CHECK(random >= 0 && random < 4 && scSliceLocksUndo(0));
    CHECK(scSliceLocks(0, 987654321u) == 3 && scLockGet(0, 5, slice) == random);

    float snap[64] = {};
    snap[slice] = 1;
    snap[knobSlot(MachChop::C_TUNE)] = 64;
    MState state{};
    MachChop machine;
    machine.start(state, 261.63f, 1, snap, 48000, gEng.pool);
    CHECK(state.as<MachSmpl::St>().s == 960);
    CHECK(state.as<MachSmpl::St>().e == 2700);

    const char* saved = scSave();
    CHECK(saved != nullptr);
    scSmpClear();
    CHECK(saved && scLoad(saved) && scSmpWanted(0));
    CHECK(scSmpSet(0, ones, 4800, 48000, "break", 0, 1));
    CHECK(scSmpCutCount(0) == 3 && scSmpCut(0, 1) == 2700);
    CHECK(scLockGet(0, 5, slice) == random && !scSliceLocksUndo(0));
}

static void testSampleModeAndBpm() {
    scSmpClear();
    scLoad("pat.0.used=1\npat.0.trk.0.machine=4\npat.0.trk.0.src.d=80\n");
    CHECK(scMachCount() == 4 && scTrackMachine(0) == MACHINE_LEGACY_CHOP);
    CHECK(scGet(0, sampleModeSlot()) == 1 && scGet(0, MachSmpl::slotBpm()) == SAMPLE_BPM_LEGACY);
    scLockSet(0, 0, MachChop::sliceSlot(true), 3, 1);
    scLockSet(0, 0, knobSlot(MachChop::C_SLICES), 21, 0);
    scSetSampleMode(0, 0);
    CHECK(scTrackMachine(0) == MACHINE_SAMPLE && scGet(0, knobSlot(MachSmpl::K_TUNE)) == 80);
    CHECK(scLockGet(0, 0, MachChop::sliceSlot(false)) == 3);
    CHECK(scLockGet(0, 0, knobSlot(MachSmpl::K_START)) == -32768);
    scSet(0, knobSlot(MachSmpl::K_START), 37);
    scSetSampleMode(0, 1);
    CHECK(scTrackMachine(0) == MACHINE_SLICE);
    CHECK(scGet(0, machineSlot()) == MACHINE_SAMPLE && scGet(0, knobSlot(MachSmpl::K_START)) == 37);
    scSet(0, MachSmpl::slotBpm(), 135);
    scSet(0, MachSmpl::slotSmp(), 4);

    // A non-120 BPM pulse train verifies rhythmic analysis, not duration rounding.
    enum { PERIOD = 30000, FRAMES = 5 * PERIOD };
    static float pulses[FRAMES] = {};
    for (int start = 0; start < FRAMES; start += PERIOD)
        for (int i = 0; i < 960; i++) pulses[start + i] = 0.8f * (1.0f - i / 960.0f);
    const int estimate = scSmpEstimateBpm(pulses, FRAMES, 48000, 1);
    CHECK(abs(estimate - 96) <= 2);
    CHECK(scSmpSet(4, pulses, FRAMES, 48000, "pulse", 0, 1));
    scSmpSetEstimate(4, estimate);
    CHECK(scSmpEstimatedBpm(4) == estimate && scTrackSliceCount(0, 4, -1) == 1);
    scSmpSliceGrid(4, 4);
    CHECK(scTrackSliceCount(0, 4, -1) == 4);
    scStepSet(0, 0, 1); scStepSet(0, 4, 1);
    CHECK(scSliceLocks(0, 0) == 2 && scLockGet(0, 4, MachChop::sliceSlot(false)) == 1);
    CHECK(scSliceLocksUndo(0) && scLockGet(0, 0, MachChop::sliceSlot(false)) == 3);
    CHECK(scLoad(scSave()));
    CHECK(scTrackMachine(0) == MACHINE_SLICE && scGet(0, MachSmpl::slotBpm()) == 135);
    CHECK(scGet(0, MachSmpl::slotSmp()) == 4 && scTrackSliceCount(0, 4, -1) == 4);
    scSetSampleMode(0, 0);
    CHECK(scGet(0, knobSlot(MachSmpl::K_START)) == 37);
}

static void testRecorder() {
    static Engine engine;
    engine.prepare(48000);
    static float out[512 * 2], input[512 * 2];
    for (float& value : input) value = 0.25f;
    CHECK(engine.recStart(1, 0, "input", 2, Engine::REC_INPUT) > 0);
    engine.recWrite(input, 512);
    engine.recStop();
    CHECK(engine.pool.s[1].n == 512 && engine.pool.used == 1024);
    CHECK(engine.pool.data[engine.pool.s[1].at] == 0.25f);
    CHECK(!engine.recStart(1, 0, "duplicate", 2, Engine::REC_INPUT));

    engine.P.pat[0].t[0].s[1].on = 1;
    engine.start();
    CHECK(engine.recStart(2, 0.1f, "trig", 2, 0) == 4800);
    engine.recArmTrig(0, 1);
    engine.render(out, 512);
    CHECK(engine.recWaiting() && engine.pool.s[2].n == 0);
    for (int i = 0; i < 40 && engine.recOn; i++) engine.render(out, 512);
    CHECK(!engine.recOn && engine.pool.s[2].n == 4800);
    const float* take = engine.pool.data + engine.pool.s[2].at;
    float peak = 0;
    for (int i = 0; i < 9600; i++) if (fabsf(take[i]) > peak) peak = fabsf(take[i]);
    CHECK(peak > 0.001f);

    CHECK(engine.recStart(3, 0.01f, "armed", 2, Engine::REC_MASTER, true) == 480);
    engine.render(out, 512);
    CHECK(engine.recWaiting() && engine.pool.s[3].n == 0);
    engine.recStop();
    CHECK(!engine.pool.wanted(3) && engine.pool.used == 10624);
}

// Ein voller Vorrat holt die Reste ersetzter Klaenge zurueck, statt "voll" zu melden.
static void testPoolCompact() {
    scSmpClear();
    const int big = SMP_POOL / 3;
    static float a[SMP_POOL / 3], b[SMP_POOL / 3];
    for (int i = 0; i < big; i++) { a[i] = 0.25f; b[i] = -0.5f; }
    CHECK(scSmpSet(0, a, big, 48000, "a", 0, 1));
    CHECK(scSmpSet(1, b, big, 48000, "b", 0, 1));
    // Platz 0 dreimal neu belegen: ohne Zurueckholen waere spaetestens das dritte Mal voll.
    for (int k = 0; k < 3; k++) CHECK(scSmpSet(0, a, big, 48000, "a", 0, 1));
    CHECK(scSmpPoolLive() == 2 * big);
    // Platz 1 hat seinen Inhalt behalten, auch wenn er dabei verschoben wurde.
    CHECK(scSmpFrames(1) == big && scSmpData(1)[0] == -0.5f && scSmpData(1)[big - 1] == -0.5f);
    CHECK(scSmpData(0)[0] == 0.25f);
    // Was wirklich nicht passt, bleibt draussen.
    static float c[SMP_POOL / 2];
    CHECK(!scSmpSet(2, c, SMP_POOL / 2, 48000, "c", 0, 1));
    scSmpClear();
}

// Vorhoeren meldet, wo der Lesekopf steht - fuer den Zeiger im Editor.
static void testPreviewPos() {
    scSmpClear();
    static float d[48000];
    for (int i = 0; i < 48000; i++) d[i] = 0.3f;
    CHECK(scSmpSet(0, d, 48000, 48000, "pv", 0, 1));
    CHECK(scSmpPreviewPos() == -1);
    scSmpPreview(0);
    static float out[4800 * 2];
    scRender(out, 4800);
    const int p1 = scSmpPreviewPos();
    CHECK(p1 > 4000 && p1 <= 4800);
    scRender(out, 4800);
    CHECK(scSmpPreviewPos() > p1);
    for (int k = 0; k < 12; k++) scRender(out, 4800);       // ueber das Ende hinaus
    CHECK(scSmpPreviewPos() == -1);
    scSmpPreviewStop();
    scSmpClear();
}

// Eine freie Aufnahme holt sich vorher den Platz ersetzter Klaenge zurueck.
static void testRecordReclaims() {
    scSmpClear();
    static float big[SMP_POOL / 4];
    for (int k = 0; k < 3; k++) CHECK(scSmpSet(0, big, SMP_POOL / 4, 48000, "a", 0, 1));   // 3/4 belegt, 1/4 lebt
    CHECK(gEng.pool.freeFrames() == SMP_POOL / 4);
    const int frames = scRecStartSrc(1, 0.0f, "rec", 1, -1);
    CHECK(frames >= SMP_POOL / 2);                          // ohne Zurueckholen: nur ein Viertel
    scRecStop();
    scSmpClear();
}

int main() {
    testPreviewPos();
    testRecordReclaims();
    testPoolCompact();
    testSlices();
    testSampleModeAndBpm();
    testRecorder();
    if (!failures) puts("OK: sample mode, BPM, slice editor, locks, project round trip and recorder");
    return failures != 0;
}
