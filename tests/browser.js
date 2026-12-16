// Prueft die Oberflaeche in einem echten Browser: laden, tippen, hoeren.
// Gemessen wird am ERGEBNIS - am Pegel des Audio-Kerns, nicht an der Anzeige.
// Start:  node tests/browser.js [http://localhost:8787/index.html]
const {chromium, devices} = require('playwright');
const fs = require('fs');
const os = require('os');
const path = require('path');

// Eine WAV-Datei zum Auswaehlen bauen - 16 Bit stereo, damit der Test nichts voraussetzt.
// Tempo um n Schritte: am breiten Schirm ueber die Pfeile, am Handy (Pfeile ausgeblendet)
// ueber den Tempo-Regler, der sich beim Antippen der Zahl oeffnet - beides echte Taps.
async function tempoStep(p, n) {
  if (await p.locator('#bpmUp').isVisible()) {
    for (let i = 0; i < Math.abs(n); i++) await p.locator(n > 0 ? '#bpmUp' : '#bpmDn').tap();
    return;
  }
  await p.locator('#bpm').tap(); await p.waitForTimeout(150);
  const t = n > 0 ? /^\+1$/ : /^\u22121$/;
  for (let i = 0; i < Math.abs(n); i++) await p.locator('#fineBtns button', {hasText: t}).tap();
  await p.locator('#fineClose').tap(); await p.waitForTimeout(100);
}

function testWav(datei, rate = 48000, sek = 0.5, hz = 440) {
  const n = Math.round(rate * sek), bl = 4;
  const b = Buffer.alloc(44 + n * bl);
  b.write('RIFF', 0); b.writeUInt32LE(36 + n * bl, 4); b.write('WAVE', 8);
  b.write('fmt ', 12); b.writeUInt32LE(16, 16); b.writeUInt16LE(1, 20);
  b.writeUInt16LE(2, 22); b.writeUInt32LE(rate, 24); b.writeUInt32LE(rate * bl, 28);
  b.writeUInt16LE(bl, 32); b.writeUInt16LE(16, 34);
  b.write('data', 36); b.writeUInt32LE(n * bl, 40);
  for (let i = 0; i < n; i++) {
    const v = Math.round(20000 * Math.sin(2 * Math.PI * hz * i / rate));
    b.writeInt16LE(v, 44 + i * 4);
    b.writeInt16LE(Math.round(v * 0.5), 46 + i * 4);
  }
  fs.writeFileSync(datei, b);
  return datei;
}

let fails = 0, checks = 0;
const chk = (ok, what) => { checks++; if (!ok) { fails++; console.log('  FEHLER: ' + what); } };
const grp = n => console.log('- ' + n);

const pegel = p => p.locator('#meterFill').evaluate(e => parseFloat(e.style.width) || 0);
const hoechsterPegel = async (p, ms = 2000) => {
  let max = 0;
  for (let i = 0; i < ms / 100; i++) { max = Math.max(max, await pegel(p)); await p.waitForTimeout(100); }
  return max;
};
const stummMuster = async p => {
  const r = [];
  for (let k = 0; k < 8; k++)
    r.push(await p.locator('.trk').nth(k).evaluate(e => e.classList.contains('muted') ? 1 : 0));
  return r.join('');
};

// Die Regler stehen auf Reitern: erst den Reiter der gesuchten Zeile waehlen.
async function R(p, id) {
  await p.evaluate(id => {
    const r = [...document.querySelectorAll('.row')].find(r => r.querySelector('small').textContent === id);
    if (r && r.hidden) document.querySelector('.ptab[data-g="' + r.dataset.g + '"]').click();
    if (r && !r.dataset.id) r.dataset.tid = id;   // die Kennung ist unsichtbar - hasText findet sie nicht mehr
  }, id);
  return p.locator('.row[data-id="' + id + '"], .row[data-tid="' + id + '"]');
}

(async () => {
  const url = process.argv[2] || 'http://localhost:8787/index.html';
  console.log('Oberflaechen-Tests (' + url + ')');
  const b = await chromium.launch({args: ['--autoplay-policy=no-user-gesture-required', '--no-sandbox']});
  const p = await b.newPage({viewport: {width: 420, height: 820}, hasTouch: true});
  // Am Handy nimmt die aufgeklappte Pattern-Wahl den Platz der Steps ein und klappt nach
  // der Wahl wieder zu - vor jedem Pattern-Tipp also erst oeffnen.
  const ptOpen = async () => {
    if (await p.locator('#pats').evaluate(e => e.classList.contains('zu'))) { await p.locator('#patToggle').tap(); await p.waitForTimeout(150); }
  };
  const ptTap = async n => { await ptOpen(); await p.locator('.pt').nth(n).tap(); };
  const fehler = [];
  p.on('pageerror', e => fehler.push(e.message));
  p.on('console', m => { if (m.type() === 'error') fehler.push(m.text()); });
  await p.goto(url);
  await p.waitForTimeout(1500);

  grp('Die Oberflaeche baut sich aus dem Kern');
  chk(await p.locator('.pad').count() === 16, 'nicht 16 Steps');
  chk(await p.locator('.trk').count() === 9 && await p.locator('.trk.fxtrk').count() === 1, 'nicht 8 Spuren und die FX-Spur');
  chk(await p.locator('.pt').count() === 16, 'nicht 16 Patterns');
  chk(await p.locator('.row').count() > 15, 'zu wenige Regler');
  // Pattern-Auswahl: zugeklappt, der Knopf sagt, was laeuft; aufgeklappt 16 Patterns
  chk(!(await p.locator('#pats').isVisible()), 'die Pattern-Auswahl ist nicht zugeklappt');
  chk((await p.locator('#patToggle').textContent()).startsWith('P1'), 'der Knopf nennt das Pattern nicht');
  await p.locator('#patToggle').click(); await p.waitForTimeout(150);
  chk(await p.locator('#pats').isVisible(), 'die Pattern-Auswahl klappt nicht auf');
  // Am Handy liegt sie dann ueber den Steps - wieder zuklappen bringt die Steps zurueck.
  chk(!(await p.locator('.pad').first().isVisible()), 'die Pattern-Auswahl steht neben statt anstelle der Steps');
  await p.locator('#patToggle').click(); await p.waitForTimeout(150);
  chk(await p.locator('.pad').first().isVisible(), 'zuklappen bringt die Steps nicht zurueck');
  // SAMPLE nur bei einer Engine, die Samples spielt
  const smpSichtbar = async () => p.evaluate(() => !document.querySelector('.row[data-id="trk.smp"]').hidden);
  await p.locator('.ptab', {hasText: 'SOURCE'}).click(); await p.waitForTimeout(100);
  const mach = (await p.locator('.row[data-id="trk.machine"] .v').textContent()).trim();
  chk((await smpSichtbar()) === (mach === 'SAMPLE'), 'SAMPLE ist bei ' + mach + ' falsch ein- oder ausgeblendet');
  // Reiter: es ist immer nur eine Gruppe zu sehen
  chk(await p.locator('.ptab').count() === 7, 'nicht sieben Reiter: ' + await p.locator('.ptab').count());
  // MOD: zwei LFOs und eine Mod-Huellkurve, Ziel aus einer Liste
  await p.locator('.ptab', {hasText: 'MOD'}).click(); await p.waitForTimeout(100);
  const modIds = await p.evaluate(() => [...document.querySelectorAll('.row')].filter(r => !r.hidden).map(r => r.dataset.id));
  chk(modIds.length === 14 && modIds[0] === 'trk.lfo1.wave', 'der MOD-Reiter zeigt nicht die 14 Regler: ' + modIds.join(','));
  chk((await p.locator('.row[data-id="trk.lfo1.dest"] .nm').textContent()).startsWith('DEST'), 'die Zeile heisst nicht DEST');
  await p.locator('.row[data-id="trk.lfo1.dest"]').click(); await p.waitForTimeout(200);
  chk(await p.locator('#pickList button').count() === 38, 'die Zielliste hat nicht 38 Eintraege (34 + GLIDE, UNISON, UNI DETUNE, UNI SPREAD)');
  chk((await p.locator('#pickList').textContent()).includes('At trig'), 'die Zielliste ist nicht gruppiert');
  await p.locator('#pickList button', {hasText: 'CUTOFF'}).click(); await p.waitForTimeout(150);
  chk((await p.locator('.row[data-id="trk.lfo1.dest"] .v').textContent()).trim() === 'CUTOFF', 'das LFO-Ziel laesst sich nicht waehlen');
  await p.locator('.row[data-id="trk.lfo1.rate"]').click(); await p.waitForTimeout(200);
  await p.locator('#pickList button', {hasText: '1/16T'}).click(); await p.waitForTimeout(150);
  const md = await p.evaluate(() => window.synthcityDoc());
  chk(/\.trk\.0\.lfo1\.dest = 4$/m.test(md) && /\.trk\.0\.lfo1\.rate = 13$/m.test(md), 'LFO-Ziel und -Rate stehen nicht im Dokument');
  await p.locator('.row[data-id="trk.lfo1.dest"]').click(); await p.waitForTimeout(200);
  await p.locator('#pickList button', {hasText: 'NONE'}).click(); await p.waitForTimeout(150);
  // FX: Echo, Hall und Summe sind Projektwerte und lassen sich verstellen
  chk(await p.locator('.ptab', {hasText: 'FX'}).count() === 0, 'die Effekte stehen doppelt: als Reiter jeder Spur');
  await p.locator('.trk.fxtrk').click(); await p.waitForTimeout(150);
  chk((await p.locator('#fxHint').textContent()).includes('BASE VALUES'), 'die FX-Spur sagt nicht, dass hier die Grundwerte stehen');
  const fxIds = await p.evaluate(() => [...document.querySelectorAll('.row')].filter(r => !r.hidden).map(r => r.dataset.id));
  chk(['fx.a.div', 'fx.a.fb', 'fx.b.size', 'fx.b.dec', 'master.vol'].every(i => fxIds.includes(i)), 'der FX-Reiter zeigt nicht alle Effekte: ' + fxIds.join(','));
  const hz = p.locator('.row[data-id="fx.b.dec"]');
  const hzVor = (await hz.locator('.v').textContent()).trim();
  await hz.click(); await p.waitForTimeout(200);
  await p.locator('#fineBtns button').nth(3).click(); await p.waitForTimeout(100);       // +10
  await p.locator('#fineClose').click(); await p.waitForTimeout(150);
  chk((await hz.locator('.v').textContent()).trim() !== hzVor, 'die Hallzeit laesst sich nicht verstellen');
  chk(/^fx\.b\.dec = 102$/m.test(await p.evaluate(() => window.synthcityDoc())), 'die Hallzeit steht nicht im Dokument');
  await p.locator('.row[data-id="fx.a.div"]').click(); await p.waitForTimeout(200);
  chk(await p.locator('#pick').isVisible() && await p.locator('#pickList button').count() === 9, 'ECHO hat keine Auswahlliste der Notenwerte');
  await p.locator('#pickClose').click(); await p.waitForTimeout(100);
  await p.locator('.trk').nth(0).locator('.nm').click(); await p.waitForTimeout(150);
  await p.locator('.ptab', {hasText: 'FILTER'}).click(); await p.waitForTimeout(100);
  const sichtbar = await p.evaluate(() => [...document.querySelectorAll('.row')].filter(r => !r.hidden).map(r => r.querySelector('small').textContent));
  chk(sichtbar.length > 0 && sichtbar.every(id => id.startsWith('trk.flt.') || id.startsWith('trk.bw.')), 'der Reiter FILTER zeigt nicht nur Filter: ' + sichtbar.join(','));
  chk(await p.locator('.ptab', {hasText: 'FILTER'}).evaluate(e => e.classList.contains('cur')), 'der gewaehlte Reiter ist nicht markiert');
  chk((await p.evaluate(() => [...document.querySelectorAll('.row')].filter(r => !r.hidden && r.dataset.g === 'Quelle').length)) === 0, 'QUELLE ist trotzdem zu sehen');
  // SAMPLE steht bei QUELLE, nicht als eigene Gruppe
  chk((await p.evaluate(() => document.querySelector('.row[data-g]') && [...document.querySelectorAll('.row')].find(r => r.querySelector('small').textContent === 'trk.smp').dataset.g)) === 'Quelle', 'SAMPLE steht nicht bei QUELLE');
  chk((await p.locator('.row .v').first().textContent()).trim().length > 0, 'kein Anzeigetext');

  grp('Textfelder: kein Zoom am iPhone, Platz im Sample-Vorrat');
  {
    // Unter 16 px zoomt Safari beim Tippen hinein und nicht wieder heraus.
    const klein = await p.evaluate(() => [...document.querySelectorAll('input:not([type=range]):not([type=file]), select, textarea')]
      .filter(e => parseFloat(getComputedStyle(e).fontSize) < 16).map(e => e.id || e.tagName));
    chk(!klein.length, 'Textfelder unter 16 px: ' + klein.join(','));
  }

  grp('Mute trifft und schaltet - auch bei schnellen Tipps');
  const m = await p.locator('.trk').first().locator('.m').boundingBox();
  chk(m.height >= 40 && m.width >= 28, 'der Mute-Knopf ist zu klein zum Treffen');
  for (let t = 0; t < 6; t++) await p.locator('.trk').nth(t).locator('.m').tap();   // ohne Pause
  await p.waitForTimeout(300);
  chk(await stummMuster(p) === '11111100', 'ein schneller Tipp ging verloren');
  for (let t = 0; t < 6; t++) await p.locator('.trk').nth(t).locator('.m').tap();
  await p.waitForTimeout(300);
  chk(await stummMuster(p) === '00000000', 'das Aufheben ging verloren');
  chk(!(await p.locator('.trk').nth(2).evaluate(e => e.classList.contains('sel'))),
      'der Mute-Knopf waehlt die Spur mit');
  // Kritik F2: die Mitte einer Spurzeile waehlt die Spur - vorher lag dort der Mute-Knopf.
  {
    const r = await p.locator('.trk').nth(3).boundingBox();
    await p.touchscreen.tap(r.x + r.width / 2, r.y + r.height / 2); await p.waitForTimeout(300);
    chk(await p.locator('.trk').nth(3).evaluate(e => e.classList.contains('sel')), 'die Mitte der Spurzeile waehlt die Spur nicht');
    chk(await stummMuster(p) === '00000000', 'die Mitte der Spurzeile schaltet die Spur stumm');
    await p.locator('.trk').first().click(); await p.waitForTimeout(150);
  }
  // Wischen ueber die Spurleiste schaltet nichts: erst beim Loslassen, und nur ohne Bewegung
  {
    const mb = await p.locator('.trk').nth(4).locator('.m').boundingBox();
    await p.locator('.trk').nth(4).locator('.m').dispatchEvent('pointerdown', {clientX: mb.x + 10, clientY: mb.y + 10, pointerId: 7});
    await p.locator('.trk').nth(4).locator('.m').dispatchEvent('pointerup', {clientX: mb.x + 10, clientY: mb.y + 60, pointerId: 7});
    await p.waitForTimeout(200);
    chk(await stummMuster(p) === '00000000', 'ein Wisch ueber M schaltet die Spur stumm');
  }

  grp('Stumm heisst still - gemessen am Audio-Kern');
  for (let t = 0; t < 8; t++) { await p.locator('.trk').nth(t).locator('.m').tap(); await p.waitForTimeout(60); }
  await p.locator('#play').click();                 // vor dem Start stummgeschaltet
  await p.waitForTimeout(2000);
  chk(await p.locator('#klang').evaluate(e => e.classList.contains('on')), 'der Klang-Kern meldet sich nicht');
  chk(await hoechsterPegel(p, 1500) === 0, 'vor dem Start gesetzte Mutes erreichen den Klang nicht');
  for (let t = 0; t < 8; t++) { await p.locator('.trk').nth(t).locator('.m').tap(); await p.waitForTimeout(60); }
  await p.waitForTimeout(500);
  chk(await hoechsterPegel(p, 2000) > 5, 'nach dem Aufheben kommt kein Klang');

  grp('Steps und Zeiger');
  const anVorher = await p.locator('.pad.on').count();
  await p.locator('.pad').nth(1).tap();
  await p.waitForTimeout(200);
  chk(await p.locator('.pad.on').count() === anVorher + 1, 'ein Step laesst sich nicht setzen');
  await p.locator('.pad').nth(1).tap();
  await p.waitForTimeout(200);
  chk(await p.locator('.pad.on').count() === anVorher, 'ein Step laesst sich nicht loeschen');
  chk(await p.locator('.pad.now').count() === 1, 'der Zeiger laeuft nicht mit');

  grp('Filter: Frequenzgang, Huellkurve je einmal, zwoelf Typen');
  {
    await p.locator('.ptab', {hasText: 'FILTER'}).tap(); await p.waitForTimeout(300);
    const bilder = await p.evaluate(() => [...document.querySelectorAll('.graph[data-g="Filter"]')].map(d => d.dataset.graph).join(','));
    chk(bilder === 'fresp,filter', 'FLTR zeigt nicht genau Frequenzgang + Huellkurve: ' + bilder);
    const typ = await R(p, 'trk.flt.type');
    await typ.tap(); await p.waitForTimeout(250);
    chk(await p.locator('#pickList button').count() === 12, 'nicht zwoelf Filtertypen: ' + await p.locator('#pickList button').count());
    chk(await p.locator('#pickList canvas.ficon').count() === 12, 'nicht jeder Filtertyp hat seine Kurve');
    chk(!/trk\./.test(await p.locator('#pickTitle').textContent()), 'die Auswahl zeigt die interne Kennung');
    await p.locator('#pickList button', {hasText: 'LP 12'}).tap(); await p.waitForTimeout(200);
    await p.locator('.ptab', {hasText: 'TRIG'}).tap(); await p.waitForTimeout(200);
  }

  grp('Steps malen: ueber die Pads wischen');
  {
    const an = async () => p.evaluate(() => [...document.querySelectorAll('.pad')].map(e => e.classList.contains('on') ? 1 : 0).join(''));
    const mitte = async i => { const b = await p.locator('.pad').nth(i).boundingBox(); return [b.x + b.width / 2, b.y + b.height / 2]; };
    const wisch = async (von, bis) => {
      const [x0, y0] = await mitte(von), [x1, y1] = await mitte(bis);
      await p.mouse.move(x0, y0); await p.mouse.down();
      for (let k = 1; k <= 12; k++) await p.mouse.move(x0 + (x1 - x0) * k / 12, y0 + (y1 - y0) * k / 12);
      await p.mouse.up(); await p.waitForTimeout(200);
    };
    const vorher = await an();
    chk(vorher.slice(1, 4) === '000', 'Steps 2-4 sind vorher nicht leer: ' + vorher);
    await wisch(1, 3);
    chk((await an()).slice(1, 4) === '111', 'ein Wisch ueber Step 2-4 setzt sie nicht: ' + await an());
    chk(!(await p.locator('#lockbar').isVisible()), 'ein Wisch oeffnet den Lock-Modus');
    await wisch(3, 1);                                    // beginnt auf einem gesetzten Step: loescht
    chk((await an()) === vorher, 'ein Wisch von einem gesetzten Step loescht nicht: ' + await an());
    await p.waitForTimeout(900);                          // eigener Rueckgaengig-Schritt
    await wisch(1, 3);
    await p.waitForTimeout(900);
    await p.locator('#undoBtn').tap(); await p.waitForTimeout(300);
    chk((await an()) === vorher, 'ein Strich ist nicht EIN Rueckgaengig-Schritt: ' + await an());
    // Zittern auf einem Pad bleibt ein Tipp
    const [x, y] = await mitte(2);
    await p.mouse.move(x, y); await p.mouse.down(); await p.mouse.move(x + 4, y + 3); await p.mouse.up();
    await p.waitForTimeout(200);
    chk((await an())[2] === '1', 'ein leicht verwackelter Tipp setzt keinen Step');
    await p.locator('.pad').nth(2).tap(); await p.waitForTimeout(200);
    chk((await an()) === vorher, 'Aufraeumen nach dem Mal-Test ging schief');
  }

  grp('Pattern wechseln im Takt');
  // Der Takt beginnt mit dem Start neu - sonst kann der Wechsel schneller kommen als die
  // Pruefung, und der Test misst nur, wie lange er selbst gebraucht hat.
  await p.locator('#play').click();                 // anhalten
  await p.waitForTimeout(300);
  await p.locator('#play').click();                 // neu starten: der Takt faengt vorn an
  await p.waitForTimeout(200);
  chk((await p.locator('.pt.cur').textContent()).trim() === 'P1', 'es startet nicht auf Pattern 1');
  await ptTap(1);
  await p.waitForTimeout(150);
  chk((await p.locator('.pt.cur').textContent()).trim() === 'P1', 'der Wechsel gilt sofort statt im Takt');
  chk(await p.locator('.pt.next').count() === 1, 'das wartende Pattern wird nicht angezeigt');
  await p.waitForTimeout(2600);                     // ein Takt bei 124 bpm sind 1,94 s
  chk((await p.locator('.pt.cur').textContent()).trim() === 'P2', 'es wurde nicht gewechselt');
  chk(await p.locator('.pt.next').count() === 0, 'es wartet noch etwas');

  grp('Auswahllisten statt Zahlen');
  const eng = (await R(p, 'trk.machine'));
  await eng.scrollIntoViewIfNeeded();
  chk(['POLY', 'FM', 'DRUM', 'SAMPLE'].includes((await eng.locator('.v').textContent()).trim()),
      'ENGINE zeigt keinen Namen');
  await eng.tap();
  await p.waitForTimeout(300);
  const engListe = (await p.locator('#pickList button').allTextContents()).map(t => t.trim());
  chk(engListe.join(',') === 'POLY,FM,DRUM,SAMPLE', 'die Engine-Liste stimmt nicht');
  await p.locator('#pickList button', {hasText: 'FM'}).tap();
  await p.waitForTimeout(300);
  const a = (await R(p, 'trk.src.a'));
  chk((await a.locator('.nm').textContent()).includes('RATIO'), 'der Regler heisst nicht wie die Machine');
  chk((await a.locator('.v').textContent()).includes(':'), 'FM zeigt kein Verhaeltnis');
  chk(await p.evaluate(() => document.querySelector('.row[data-id="trk.smp"]').hidden), 'bei FM steht SAMPLE noch da');
  // FM: ALGO, DETUNE, FEEDBACK und MOD DECAY als Machine-Regler - Verhaeltnis und Pegel stehen
  // je Operator (die doppelten RATIO/LEVEL-Regler sind ausgeblendet)
  chk(await p.evaluate(() => [...document.querySelectorAll('.row')].filter(r => !r.hidden && /^trk\.src\./.test(r.dataset.id)).length) === 4, 'FM zeigt nicht vier Machine-Regler');
  chk((await p.locator('.row[data-id="trk.src.c"] .nm').textContent()).startsWith('ALGO'), 'der dritte FM-Regler heisst nicht ALGO');
  await (await R(p, 'trk.machine')).tap(); await p.waitForTimeout(300);
  await p.locator('#pickList button', {hasText: 'SAMPLE'}).tap(); await p.waitForTimeout(300);
  chk(await p.evaluate(() => !document.querySelector('.row[data-id="trk.smp"]').hidden), 'bei SMPL fehlt SAMPLE');
  chk(await p.evaluate(() => [...document.querySelectorAll('.row')].filter(r => !r.hidden && /^trk\.src\./.test(r.dataset.id)).length) === 7, 'SAMPLE should hide the legacy Beats control');
  chk((await p.locator('.row[data-id="trk.src.f"] .nm').textContent()).startsWith('WARP'), 'der sechste SMPL-Regler heisst nicht WARP');
  await p.locator('.row[data-id="trk.src.f"]').tap(); await p.waitForTimeout(250);
  chk((await p.locator('#pickList button').allTextContents()).map(t => t.trim()).join(',') === 'OFF,REPITCH,TIME', 'WARP hat nicht die Liste OFF/REPITCH/TIME');
  await p.locator('#pickList button', {hasText: 'TIME'}).tap(); await p.waitForTimeout(200);
  chk((await p.locator('.row[data-id="trk.src.f"] .v').textContent()).trim() === 'TIME', 'WARP TIME laesst sich nicht waehlen');
  const bpmRow = await R(p, 'trk.sample.bpm');
  await bpmRow.tap(); await p.waitForTimeout(250);
  await p.locator('#fineBtns button').nth(2).tap();
  chk(/^[0-9]+ BPM$/.test((await p.locator('#fineVal').textContent()).trim()), 'Sample BPM can be entered manually');
  await p.locator('#fineReset').tap();
  chk((await p.locator('#fineVal').textContent()).startsWith('AUTO'), 'Sample BPM can be reset to Auto');
  await p.locator('#fineClose').tap();
  await (await R(p, 'trk.sample.mode')).tap(); await p.waitForTimeout(200);
  await p.locator('#pickList button', {hasText: 'SLICES'}).tap();
  chk(!await p.locator('.row[data-id="trk.sample.slice"]').isHidden(), 'Slice playback exposes the slice selector');
  await (await R(p, 'trk.machine')).tap(); await p.waitForTimeout(300);
  await p.locator('#pickList button', {hasText: 'FM'}).tap(); await p.waitForTimeout(300);

  grp('Samples auswaehlen und laden');
  {
    const feld = p.locator('#smpFile');
    // Auf dem iPhone laesst sich ein mit display:none verstecktes Feld nicht oeffnen,
    // und "audio/*" allein graut .wav-Dateien aus.
    chk(await feld.evaluate(e => getComputedStyle(e).display) !== 'none',
        'das Dateifeld ist mit display:none versteckt');
    const accept = await feld.getAttribute('accept');
    chk(accept.includes('.wav'), 'der Auswaehler nennt .wav nicht ausdruecklich');
    chk(accept.includes('audio/wav'), 'der Auswaehler nennt audio/wav nicht');

    const datei = testWav(path.join(os.tmpdir(), 'sc-test-stereo.wav'));
    await p.locator('#smpBtn').tap();
    await p.waitForTimeout(300);
    await feld.setInputFiles(datei);
    await p.waitForTimeout(1500);
    const eintrag = (await p.locator('#smpList button').first().textContent()).trim();
    chk(eintrag.includes('sc-test-stereo'), 'das Sample steht nicht im Vorrat');
    chk(eintrag.includes('0.50 s'), 'die Laenge stimmt nicht: ' + eintrag);
    chk(eintrag.includes('ST'), 'die Datei wurde nicht als stereo gelesen');
    chk(eintrag.includes('\u25cf'), 'der Klang-Kern hat das Sample nicht bestaetigt');

    await p.locator('#smpUse').tap();
    await p.waitForTimeout(400);
    const eng2 = (await R(p, 'trk.machine'));
    await eng2.scrollIntoViewIfNeeded();
    chk((await eng2.locator('.v').textContent()).trim() === 'SAMPLE', 'die Spur spielt nicht SMPL');
    const sr = (await R(p, 'trk.smp'));
    await sr.scrollIntoViewIfNeeded();
    chk((await sr.locator('.v').textContent()).includes('sc-test-stereo'),
        'der Sample-Platz zeigt den Namen nicht');
  }

  grp('Sample-Editor: Wellenform, Ausschnitt, Schleife');
  {
    // Der Vorrat hat das Stereo-Sample aus der Gruppe davor in Platz 1.
    // Vorher anhalten - das Vorhoeren soll bei stehender Uhr klingen.
    if ((await p.locator('#play').textContent()).trim() === 'STOP') await p.locator('#play').click();
    await p.waitForTimeout(300);
    await p.locator('#smpBtn').tap(); await p.waitForTimeout(250);
    await p.locator('#smpList button').first().tap(); await p.waitForTimeout(150);
    await p.locator('#smpEditBtn').tap(); await p.waitForTimeout(400);
    chk(await p.locator('#smpEdit').isVisible(), 'der Editor oeffnet nicht');
    // Ist eine Wellenform gezeichnet? Pixel in der Mitte des Bildes zaehlen, die nicht Hintergrund sind.
    const gezeichnet = await p.locator('#seWave').evaluate(c => {
      const g = c.getContext('2d'), d = g.getImageData(0, 0, c.width, c.height).data;
      const bg = [d[0], d[1], d[2]]; let n = 0;
      for (let i = 0; i < d.length; i += 4) if (Math.abs(d[i] - bg[0]) + Math.abs(d[i+1] - bg[1]) + Math.abs(d[i+2] - bg[2]) > 40) n++;
      return n / (c.width * c.height);
    });
    chk(gezeichnet > 0.05, 'keine Wellenform zu sehen');
    // PLAY und DONE muessen ohne Blaettern erreichbar sein (am Handy lagen sie unter dem Rand)
    for (const id of ['#sePlay', '#seClose']) {
      const b = await p.locator(id).boundingBox();
      chk(b && b.y >= 0 && b.y + b.height <= p.viewportSize().height, id + ' liegt ausserhalb des Bildes');
    }
    // SLICES: Raster, Tasten je Slice, Linie ziehen, zweimal tippen teilt, MERGE nimmt sie weg
    await p.locator('.setabs button[data-tab=slice]').tap();
    await p.locator('#seGridCount').selectOption('4');
    await p.locator('#seGrid').tap(); await p.waitForTimeout(150);
    chk(await p.locator('#sePads button').count() === 4, 'EVEN GRID 4 ergibt nicht vier Slice-Tasten');
    await p.locator('#sePads button').nth(2).tap(); await p.waitForTimeout(100);
    chk((await p.locator('#seInfo').textContent()).includes('Slice 3 of 4'), 'die Slice-Taste waehlt nicht: ' + await p.locator('#seInfo').textContent());
    const cuts = () => p.evaluate(() => window.synthcityCuts());
    const vorher = await cuts();
    {
      const wb = await p.locator('#seWave').boundingBox();
      const x0 = wb.x + wb.width * vorher.lines[1] / vorher.n, yy = wb.y + wb.height / 2;
      await p.mouse.move(x0, yy); await p.mouse.down(); await p.mouse.move(x0 + 20, yy, {steps: 4}); await p.mouse.up();
      await p.waitForTimeout(150);
      const nach = await cuts();
      chk(nach.lines[1] > vorher.lines[1] && nach.lines.length === vorher.lines.length, 'eine Linie laesst sich nicht ziehen: ' + vorher.lines[1] + ' -> ' + nach.lines[1]);
      // zweimal tippen mitten in Slice 1 teilt sie
      const xs = wb.x + wb.width * vorher.lines[0] / vorher.n * 0.5;
      await p.mouse.click(xs, yy); await p.waitForTimeout(80); await p.mouse.click(xs, yy); await p.waitForTimeout(150);
      chk(await p.locator('#sePads button').count() === 5, 'zweimal tippen teilt die Slice nicht');
      await p.locator('#seRemove').tap(); await p.waitForTimeout(150);
      chk(await p.locator('#sePads button').count() === 4, 'MERGE nimmt die Linie nicht weg');
      await p.locator('#seClearCuts').tap(); await p.waitForTimeout(150);
      chk(await p.locator('#sePads button').count() === 1, 'CLEAR laesst Linien stehen');
    }
    await p.locator('.setabs button[data-tab=trim]').tap(); await p.waitForTimeout(100);
    const info0 = (await p.locator('#seInfo').textContent()).trim();
    chk(info0.includes('Start 0.000 s') && info0.includes('End 0.500 s'), 'der Ausschnitt steht nicht in der Anzeige: ' + info0);
    for (let i = 0; i < 1; i++) await p.locator('#smpEdit .finebtns button[data-d="100"]').tap();
    await p.waitForTimeout(150);
    chk((await p.locator('#seInfo').textContent()).includes('Start 0.100 s'), 'START laesst sich nicht verschieben');
    await p.locator('.semark button[data-m=b]').tap();
    await p.locator('#smpEdit .finebtns button[data-d="-100"]').tap();
    await p.waitForTimeout(150);
    chk((await p.locator('#seInfo').textContent()).includes('End 0.400 s'), 'ENDE laesst sich nicht verschieben');
    // Zwei Druecke ohne Loslassen, dann bricht der Browser ab (iPhone: Textauswahl) - danach
    // darf der Wert nicht von allein weiterlaufen.
    {
      const endVorher = (await p.locator('#seInfo').textContent()).match(/End ([\d.]+)/)[1];
      const fb = p.locator('#smpEdit .finebtns button[data-d="1"]');
      await fb.dispatchEvent('pointerdown', {pointerId: 21});
      await fb.dispatchEvent('pointerdown', {pointerId: 22});
      await p.waitForTimeout(600);
      await fb.dispatchEvent('pointercancel', {pointerId: 22});
      const e1 = (await p.locator('#seInfo').textContent()).match(/End ([\d.]+)/)[1];
      await p.waitForTimeout(700);
      const e2 = (await p.locator('#seInfo').textContent()).match(/End ([\d.]+)/)[1];
      chk(e1 === e2, 'der Wert laeuft nach dem Abbruch weiter: ' + e1 + ' -> ' + e2);
      for (let k = 0; k < 8 && (await p.locator('#seInfo').textContent()).match(/End ([\d.]+)/)[1] !== endVorher; k++) {
        await p.locator('#smpEdit .finebtns button[data-d="-1"]').tap(); await p.waitForTimeout(50);
      }
    }
    await p.locator('#seLoop').tap(); await p.waitForTimeout(150);
    chk((await p.locator('#seInfo').textContent()).includes('Loop from'), 'LOOP laesst sich nicht einschalten');
    // Ziehen im Bild setzt den gewaehlten Punkt (Nulldurchgang an: er rastet ein)
    await p.locator('.semark button[data-m=a]').tap();
    const box = await p.locator('#seWave').boundingBox();
    await p.locator('#seWave').dispatchEvent('pointerdown', {clientX: box.x + box.width * 0.5, clientY: box.y + 40, pointerId: 7});
    await p.locator('#seWave').dispatchEvent('pointerup', {pointerId: 7});
    await p.waitForTimeout(150);
    const startNeu = (await p.locator('#seInfo').textContent()).match(/Start ([\d.]+) s/);
    chk(startNeu && Math.abs(+startNeu[1] - 0.25) < 0.01, 'ein Tipp ins Bild setzt START nicht dorthin');
    // Vorhoeren bei stehender Uhr: der Pegel bewegt sich
    await p.locator('#sePlay').tap();
    chk(await hoechsterPegel(p, 800) > 3, 'Vorhoeren klingt nicht');
    await p.locator('#seClose').tap(); await p.waitForTimeout(200);
    await p.locator('#smpClose').tap(); await p.waitForTimeout(150);
    // Der Ausschnitt steht im Dokument
    const doc = await p.evaluate(() => window.synthcityDoc());
    chk(/smp\.0\.a = \d+/.test(doc) && /smp\.0\.b = 19200/.test(doc) && /smp\.0\.loop = 1/.test(doc),
        'der Ausschnitt steht nicht im Dokument');
  }

  grp('Genaue Werte: antippen statt ziehen');
  {
    // Spur 1 waehlen, NOTE antippen: das Feinwert-Fenster oeffnet sich
    await p.locator('.trk').nth(0).locator('.nm').tap(); await p.waitForTimeout(200);
    const note = (await R(p, 'trk.note'));
    await note.scrollIntoViewIfNeeded();
    await note.tap(); await p.waitForTimeout(250);
    chk(await p.locator('#fine').isVisible(), 'antippen oeffnet kein Feinwert-Fenster');
    const knoepfe = (await p.locator('#fineBtns button').allTextContents()).map(t => t.trim());
    chk(knoepfe.join(' ') === '\u2212OCT \u22121 +1 +OCT', 'NOTE hat keine Halbton- und Oktavschritte: ' + knoepfe.join(' '));
    const vorher = (await p.locator('#fineVal').textContent()).trim();
    await p.locator('#fineBtns button').nth(2).tap(); await p.waitForTimeout(150);      // +1
    const halbton = (await p.locator('#fineVal').textContent()).trim();
    await p.locator('#fineBtns button').nth(0).tap(); await p.waitForTimeout(150);      // -OKT
    const okt = (await p.locator('#fineVal').textContent()).trim();
    const name = n => { const m = n.match(/^([A-G]#?)(-?\d+)$/); return m ? [m[1], +m[2]] : null; };
    const reihe = ['C','C#','D','D#','E','F','F#','G','G#','A','A#','B'];
    const num = n => { const x = name(n); return x ? (x[1] + 1) * 12 + reihe.indexOf(x[0]) : NaN; };
    chk(num(halbton) - num(vorher) === 1, '+1 ist kein Halbton (' + vorher + ' -> ' + halbton + ')');
    chk(num(halbton) - num(okt) === 12, '-OKT ist keine Oktave (' + halbton + ' -> ' + okt + ')');
    await p.locator('#fineReset').tap(); await p.waitForTimeout(150);
    chk((await p.locator('#fineVal').textContent()).trim() === 'C4', 'GRUNDWERT setzt nicht auf C4 zurueck');
    await p.locator('#fineClose').tap(); await p.waitForTimeout(150);
    chk((await note.locator('.v').textContent()).trim() === 'C4', 'die Zeile zeigt den neuen Wert nicht');
    // Ziehen bleibt fuer grobe Wege: ein Tipp darf nichts verstellen
    const vol = (await R(p, 'trk.vol'));
    await vol.scrollIntoViewIfNeeded();
    const v0 = (await vol.locator('.v').textContent()).trim();
    await vol.tap(); await p.waitForTimeout(200);
    chk((await p.locator('#fineVal').textContent()).trim() === v0, 'das Oeffnen verstellt den Wert');
    await p.locator('#fineClose').tap();
  }

  grp('Scenes bearbeiten');
  {
    if ((await p.locator('#play').textContent()).trim() === 'STOP') await p.locator('#play').click();
    await ptTap(0); await p.waitForTimeout(150);
    await p.locator('.trk').nth(3).locator('.nm').tap(); await p.waitForTimeout(150);   // Spur 4 (Bass)
    await p.locator('#scnB').tap(); await p.waitForTimeout(200);
    chk(await p.locator('#scenebar').isVisible(), 'das Scene-Band erscheint nicht');
    chk(+(await p.locator('#morph').inputValue()) === 100, 'der Morph faehrt nicht auf Scene B');
    const fr = (await R(p, 'trk.flt.reso'));
    await fr.scrollIntoViewIfNeeded();
    const grund = (await fr.locator('.v').textContent()).trim();
    await fr.tap(); await p.waitForTimeout(200);
    for (let i = 0; i < 3; i++) await p.locator('#fineBtns button').nth(3).tap();         // +10 dreimal
    await p.locator('#fineClose').tap(); await p.waitForTimeout(200);
    chk(await fr.evaluate(e => e.classList.contains('inscene')), 'der Scene-Wert ist nicht als solcher zu sehen');
    const sceneWert = (await fr.locator('.v').textContent()).trim();
    chk(sceneWert !== grund, 'der Scene-Wert wurde nicht gesetzt');
    // Ausserhalb des Scene-Modus steht der Grundwert unveraendert da
    await p.locator('#sceneDone').tap(); await p.waitForTimeout(200);
    chk((await fr.locator('.v').textContent()).trim() === grund, 'die Scene hat den Grundwert ueberschrieben');
    chk(await p.locator('#scnB').evaluate(e => e.classList.contains('has')), 'B zeigt nicht, dass es etwas enthaelt');
    // Im Dokument
    chk(/pat\.0\.sc\.1\.trk\.3\.flt\.reso = \d+/.test(await p.evaluate(() => window.synthcityDoc())),
        'die Scene steht nicht im Dokument');
    // Lock-Modus und Scene-Modus schliessen einander aus
    await p.locator('#scnA').tap(); await p.waitForTimeout(150);
    await p.locator('.pad').first().dispatchEvent('pointerdown'); await p.waitForTimeout(450);
    await p.locator('.pad').first().dispatchEvent('pointerup'); await p.waitForTimeout(150);
    chk(await p.locator('#lockbar').isVisible() && !(await p.locator('#scenebar').isVisible()),
        'Lock- und Scene-Modus sind gleichzeitig offen');
    await p.locator('#lockDone').tap();
    // Scene leeren braucht zwei Tipps
    await p.locator('#scnB').tap(); await p.waitForTimeout(150);
    await p.locator('#sceneClear').tap(); await p.waitForTimeout(100);
    chk(await p.locator('#scnB').evaluate(e => e.classList.contains('has')), 'ein einziger Tipp leert die Scene');
    await p.locator('#sceneClear').tap(); await p.waitForTimeout(200);
    chk(!(await p.locator('#scnB').evaluate(e => e.classList.contains('has'))), 'zwei Tipps leeren die Scene nicht');
    await p.locator('#sceneDone').tap();
  }

  grp('Skala: Geschwindigkeit, Laenge, Seiten, Tonart');
  {
    if ((await p.locator('#play').textContent()).trim() === 'STOP') await p.locator('#play').click();
    await ptTap(0); await p.waitForTimeout(150);
    await p.locator('.trk').nth(0).locator('.nm').tap(); await p.waitForTimeout(150);
    await p.locator('#padTitle').tap(); await p.waitForTimeout(250);
    chk(await p.locator('#skala').isVisible(), 'ein Tipp auf den Titel oeffnet die Skala nicht');
    const chip = (titel, text) => p.locator('#skBody h4', {hasText: titel}).locator('xpath=following-sibling::div[1]').locator('button', {hasText: text}).first();
    // Swing: eigener des Patterns, sonst der des Projekts
    await chip('SWING', '67%').tap(); await p.waitForTimeout(150);
    chk(await chip('SWING', '67%').evaluate(e => e.classList.contains('cur')), 'Swing 67 % ist nicht gewaehlt');
    chk((await p.locator('#skBody h4', {hasText: 'SWING'}).textContent()).includes('OWN'), 'der Swing gilt nicht als eigener des Patterns');
    await p.locator('#skBody h4', {hasText: 'SWING'}).locator('xpath=following-sibling::div[2]').locator('button', {hasText: '+1'}).tap();
    await p.waitForTimeout(150);
    chk((await p.locator('#skBody h4', {hasText: 'SWING'}).locator('xpath=following-sibling::div[2]').textContent()).includes('68 %'),
        'der Swing laesst sich nicht fein verstellen');
    await chip('SWING', 'PROJECT').tap(); await p.waitForTimeout(150);
    chk((await p.locator('#skBody h4', {hasText: 'SWING'}).textContent()).includes('FROM PROJECT'), 'PROJEKT nimmt den eigenen Swing nicht zurueck');
    await chip('SWING', '58%').tap(); await p.waitForTimeout(150);
    await chip('SPEED', '2x').tap(); await p.waitForTimeout(150);
    chk(await chip('SPEED', '2x').evaluate(e => e.classList.contains('cur')), '2x ist nicht gewaehlt');
    await chip('SPEED', '1x').tap();
    await chip('SCALE', 'MAJOR').tap(); await p.waitForTimeout(150);
    // Spur 1 auf 32 Steps: +16
    const lang = p.locator('#skBody h4', {hasText: 'LENGTH'}).locator('xpath=following-sibling::div[1]').locator('button', {hasText: '+16'});
    await lang.tap(); await p.waitForTimeout(150);
    await chip('DIVISION', '1/8').tap(); await p.waitForTimeout(150);
    chk(await chip('DIVISION', '1/8').evaluate(e => e.classList.contains('cur')), 'der Teiler ist nicht gewaehlt');
    await p.locator('#skClose').tap(); await p.waitForTimeout(250);
    chk((await p.locator('#lenBtn').textContent()).trim().startsWith('32'), 'die Spur ist nicht 32 Steps lang');
    chk((await p.locator('#padTitle').textContent()).toLowerCase().includes('c major'), 'der Titel nennt die Tonart nicht');
    chk(await p.locator('#pages').isVisible() && await p.locator('#pages button').count() === 2, 'keine zwei Seiten');
    chk((await p.locator('#pages button').nth(1).textContent()).trim() === '2', 'Seitenknopf nicht einzeilig "2"');
    await p.locator('#pages button').nth(1).tap(); await p.waitForTimeout(150);
    chk((await p.locator('.pad').first().textContent()).trim().startsWith('17'), 'Seite 2 zeigt nicht Step 17');
    await p.locator('#pages button').nth(0).tap();
    // NOTE in Tonleiterstufen: von C4 eine Stufe hoch ist D4
    const note = (await R(p, 'trk.note'));
    await note.scrollIntoViewIfNeeded(); await note.tap(); await p.waitForTimeout(200);
    await p.locator('#fineReset').tap(); await p.waitForTimeout(100);              // C4
    chk((await p.locator('#fineBtns button').nth(2).textContent()).trim() === '+STEP', 'in einer Tonart heisst die Taste nicht +STUFE');
    await p.locator('#fineBtns button').nth(2).tap(); await p.waitForTimeout(150);
    chk((await p.locator('#fineVal').textContent()).trim() === 'D4', 'eine Stufe ueber C4 ist nicht D4');
    await p.locator('#fineBtns button').nth(2).tap(); await p.waitForTimeout(150);
    chk((await p.locator('#fineVal').textContent()).trim() === 'E4', 'zwei Stufen ueber C4 ist nicht E4');
    await p.locator('#fineClose').tap(); await p.waitForTimeout(150);
    // Akkorde in der Tonart: Stufen statt Halbtoene (NOTE steht hier auf E4: Terz G4, Quarte A4)
    await (await R(p, 'trk.nt2'));
    await p.locator('#chordBtn').tap(); await p.waitForTimeout(200);
    chk(await p.locator('#pickList button', {hasText: 'TRIAD'}).count() === 1, 'in der Tonart gibt es keinen TRIAD');
    await p.locator('#pickList button', {hasText: 'TRIAD'}).tap(); await p.waitForTimeout(200);
    const nt2 = (await p.locator('.row[data-id="trk.nt2"] .v').textContent()).trim();
    chk(nt2.startsWith('+2 3rd') && nt2.includes('G4'), 'NT2 zeigt nicht die Terz der Tonart: ' + nt2);
    await p.locator('.row[data-id="trk.nt2"]').tap(); await p.waitForTimeout(200);
    chk((await p.locator('#fineBtns button').nth(2).textContent()).trim() === '+STEP', 'NT in der Tonart hat keine +STEP-Taste');
    await p.locator('#fineBtns button').nth(2).tap(); await p.waitForTimeout(150);
    chk((await p.locator('#fineVal').textContent()).includes('+3 4th') && (await p.locator('#fineVal').textContent()).includes('A4'), 'eine Stufe weiter ist nicht die Quarte A4: ' + await p.locator('#fineVal').textContent());
    await p.locator('#fineClose').tap(); await p.waitForTimeout(150);
    await p.locator('#chordBtn').tap(); await p.waitForTimeout(200);
    await p.locator('#pickList button', {hasText: 'OFF'}).tap(); await p.waitForTimeout(150);
    // Zuruecksetzen fuer die folgenden Gruppen
    await p.locator('#padTitle').tap(); await p.waitForTimeout(200);
    await chip('SCALE', 'CHROMATIC').tap();
    await p.locator('#skBody h4', {hasText: 'LENGTH'}).locator('xpath=following-sibling::div[1]').locator('button', {hasText: '\u221216'}).tap();
    await chip('DIVISION', '1/16').tap();
    await p.locator('#skClose').tap(); await p.waitForTimeout(200);
    chk(/pat\.0\.swing = 58/.test(await p.evaluate(() => window.synthcityDoc())), 'der Swing des Patterns steht nicht im Dokument');
    await p.locator('#padTitle').tap(); await p.waitForTimeout(200);
    await chip('SWING', 'PROJECT').tap();
    await p.locator('#skClose').tap(); await p.waitForTimeout(200);
  }

  grp('Akkorde und Stimmen je Spur');
  {
    if ((await p.locator('#play').textContent()).trim() === 'STOP') await p.locator('#play').click();
    await ptTap(0); await p.waitForTimeout(150);
    await p.locator('.trk').nth(0).locator('.nm').tap(); await p.waitForTimeout(150);
    await R(p, 'trk.nt2');
    const nt = i => p.locator('.row[data-id="trk.nt' + i + '"]').locator('.v');
    await p.locator('#chordBtn').scrollIntoViewIfNeeded();
    await p.locator('#chordBtn').tap(); await p.waitForTimeout(200);
    chk(await p.locator('#pick').isVisible(), 'AKKORD WAEHLEN oeffnet keine Liste');
    await p.locator('#pickList button', {hasText: 'MAJ 7'}).tap(); await p.waitForTimeout(200);
    chk((await nt(2).textContent()).includes('+4') && (await nt(3).textContent()).includes('+7')
        && (await nt(4).textContent()).includes('+11'), 'MAJ 7 setzt nicht +4 +7 +11');
    // Lock: Step 1 bekommt einen Moll-Akkord, der Grundwert bleibt
    await p.locator('.pad').first().dispatchEvent('pointerdown'); await p.waitForTimeout(450);
    await p.locator('.pad').first().dispatchEvent('pointerup'); await p.waitForTimeout(150);
    await p.locator('#chordBtn').tap(); await p.waitForTimeout(200);
    chk((await p.locator('#pickTitle').textContent()).includes('LOCK STEP 1'), 'die Akkordliste sagt nicht, dass sie lockt');
    await p.locator('#pickList button', {hasText: 'MINOR'}).first().tap(); await p.waitForTimeout(200);
    chk((await nt(2).textContent()).includes('+3') && (await nt(4).textContent()).includes('OFF'),
        'der Moll-Lock steht nicht im Step');
    await p.locator('#lockDone').tap(); await p.waitForTimeout(150);
    chk((await nt(2).textContent()).includes('+4'), 'der Lock hat den Grundakkord ueberschrieben');
    // Feinwert: eine ausgeschaltete Akkordnote beginnt beim Grundton
    await p.locator('#chordBtn').tap(); await p.waitForTimeout(200);
    await p.locator('#pickList button', {hasText: 'OFF'}).tap(); await p.waitForTimeout(200);
    await (await R(p, 'trk.nt2')).tap(); await p.waitForTimeout(200);
    await p.locator('#fineBtns button').nth(3).tap(); await p.waitForTimeout(150);          // +OKT
    chk((await p.locator('#fineVal').textContent()).includes('+12 octave'), 'von AUS aus ist +OKT nicht +12');
    await p.locator('#fineReset').tap(); await p.waitForTimeout(100);
    chk((await p.locator('#fineVal').textContent()).trim() === 'OFF', 'AUS schaltet die Akkordnote nicht ab');
    await p.locator('#fineClose').tap(); await p.waitForTimeout(150);
    // Stimmenmodus als Liste
    const vm = (await R(p, 'trk.vmode'));
    await vm.tap(); await p.waitForTimeout(200);
    await p.locator('#pickList button', {hasText: 'LEGATO'}).tap(); await p.waitForTimeout(200);
    chk((await vm.locator('.v').textContent()).trim() === 'LEGATO', 'der Stimmenmodus laesst sich nicht waehlen');
    const doc = await p.evaluate(() => window.synthcityDoc());
    chk(/pat\.0\.trk\.0\.vmode = 2/.test(doc) && /pat\.0\.trk\.0\.st\.0\.nt2 = 28/.test(doc),
        'Stimmenmodus und Akkord-Lock stehen nicht im Dokument');
    await vm.tap(); await p.waitForTimeout(200);
    await p.locator('#pickList button', {hasText: 'POLY'}).tap(); await p.waitForTimeout(150);
  }

  grp('Tempo je Pattern');
  {
    const bpm = async () => +(await p.locator('#bpm').textContent()).trim();
    if ((await p.locator('#play').textContent()).trim() === 'STOP') await p.locator('#play').click();
    await p.waitForTimeout(200);
    await ptTap(0); await p.waitForTimeout(200);
    const projekt = await bpm();
    chk(!(await p.locator('#bpmPat').evaluate(e => e.classList.contains('on'))), 'Pattern 1 hat schon ein eigenes Tempo');
    await ptTap(1); await p.waitForTimeout(200);
    chk(await p.locator('#bpmPat').isHidden(), 'das P steht in der Kopfzeile, obwohl kein Pattern ein eigenes Tempo hat');
    // Pattern 2 bekommt eigenes Tempo - im Tempo-Fenster, nicht mehr ueber ein einzelnes P oben
    await p.locator('#bpm').tap(); await p.waitForTimeout(200);
    chk((await p.locator('#fineReset').textContent()).includes('OWN TEMPO FOR P2'), 'das Tempo-Fenster bietet kein eigenes Tempo an');
    await p.locator('#fineReset').tap(); await p.waitForTimeout(250);
    await p.locator('#fineClose').tap(); await p.waitForTimeout(150);
    chk((await p.locator('#bpmPat').textContent()).trim() === 'P2', 'die Kopfzeile zeigt nicht, dass P2 ein eigenes Tempo hat');
    chk(await p.locator('#bpmPat').evaluate(e => e.classList.contains('on')), 'P schaltet das eigene Tempo nicht ein');
    await tempoStep(p, 10);
    await p.waitForTimeout(200);
    chk(await bpm() === projekt + 10, 'das Pattern-Tempo laesst sich nicht verstellen');
    await ptTap(0); await p.waitForTimeout(200);
    chk(await bpm() === projekt, 'Pattern 1 hat das Tempo von Pattern 2 uebernommen');
    await ptTap(1); await p.waitForTimeout(200);
    chk(await bpm() === projekt + 10, 'Pattern 2 hat sein Tempo vergessen');
    // Feinwert auch fuer das Tempo
    await p.locator('#bpm').tap(); await p.waitForTimeout(200);
    chk((await p.locator('#fineTitle').textContent()).includes('PATTERN 2'), 'das Fenster sagt nicht, wessen Tempo es ist');
    await p.locator('#fineReset').tap(); await p.waitForTimeout(150);      // zurueck zum Projekttempo
    await p.locator('#fineClose').tap(); await p.waitForTimeout(150);
    chk(await bpm() === projekt && !(await p.locator('#bpmPat').evaluate(e => e.classList.contains('on'))),
        'PROJEKTTEMPO nimmt das eigene Tempo nicht zurueck');
  }

  grp('Song: Patterns nacheinander');
  {
    // Anhalten, damit die Wahl sofort gilt; dann die Kette bauen: P1 einmal, P2 einmal.
    if ((await p.locator('#play').textContent()).trim() === 'STOP') await p.locator('#play').click();
    await p.waitForTimeout(300);
    await p.locator('#songBtn').tap(); await p.waitForTimeout(250);
    chk((await p.locator('#songList').textContent()).includes('Empty'), 'der leere Song sagt nicht, was zu tun ist');
    chk(await p.locator('#songPlay').isDisabled(), 'ein leerer Song laesst sich einschalten');
    await p.locator('#songClose').tap();
    await ptTap(0); await p.waitForTimeout(200);
    await p.locator('#songBtn').tap(); await p.waitForTimeout(200);
    await p.locator('#songAdd').tap();
    await p.locator('#songClose').tap();
    await ptTap(1); await p.waitForTimeout(200);
    await p.locator('#songBtn').tap(); await p.waitForTimeout(200);
    await p.locator('#songAdd').tap();
    const zeilen = await p.evaluate(() => [...document.querySelectorAll('.songrow:not(.songhead)')].map(r =>
      r.querySelector('.nr').textContent + '. ' + r.querySelector('.pp').textContent + ' ' + r.querySelector('.rr').textContent));
    chk(zeilen.join(' | ') === '1. P1 \u00d71 | 2. P2 \u00d71', 'die Kette stimmt nicht: ' + zeilen.join(' | '));
    chk(await p.locator('.songrow:not(.songhead)').first().locator('.cell').count() === 8, 'die Zeile hat keine acht Spur-Zellen');

    await p.locator('#songPlay').tap(); await p.waitForTimeout(200);
    chk((await p.locator('#songPlay').textContent()).trim() === 'SONG OFF', 'der Song laesst sich nicht einschalten');
    await p.locator('#songClose').tap();
    await p.locator('#play').click();                  // der Song beginnt vorn: P1
    await p.waitForTimeout(500);
    const t0 = (await p.locator('.pt.cur').textContent()).trim();
    await p.waitForTimeout(1950);                      // ein Takt bei 124 bpm sind 1,94 s
    const t1 = (await p.locator('.pt.cur').textContent()).trim();
    await p.waitForTimeout(1950);
    const t2 = (await p.locator('.pt.cur').textContent()).trim();
    chk(t0 === 'P1', 'der Song beginnt nicht mit P1 (' + t0 + ')');
    chk(t1 === 'P2', 'nach einem Takt kommt nicht P2 (' + t1 + ')');
    chk(t2 === 'P1', 'am Ende geht es nicht vorn weiter (' + t2 + ')');
    chk(await p.locator('#songBtn').evaluate(e => e.classList.contains('on')), 'der Song-Knopf zeigt nicht, dass er laeuft');

    // Ein Tipp auf ein Pattern verlaesst den Song.
    await ptTap(2); await p.waitForTimeout(300);
    chk(!(await p.locator('#songBtn').evaluate(e => e.classList.contains('on'))),
        'ein Tipp auf ein Pattern laesst den Song weiterlaufen');

    // Clip-Matrix: Zelle = Spur in dieser Zeile stumm; Zeilen-Editor: Start, Laenge, Tempo, Scene
    if ((await p.locator('#play').textContent()).trim() === 'STOP') await p.locator('#play').click();
    await p.locator('#songBtn').tap(); await p.waitForTimeout(250);
    const z2 = p.locator('.songrow:not(.songhead)').nth(1);
    await z2.locator('.cell').nth(0).tap(); await p.waitForTimeout(150);
    chk(await z2.locator('.cell').nth(0).evaluate(e => e.classList.contains('stumm')), 'die Zelle schaltet die Spur in der Zeile nicht stumm');
    const z1 = p.locator('.songrow:not(.songhead)').nth(0);
    await z1.locator('.nr').tap(); await p.waitForTimeout(200);
    chk(await p.locator('#songEdit').isVisible(), 'die Zeilennummer oeffnet keinen Editor');
    const se = k => p.locator('#songEdit .se', {hasText: k});
    await se('START').locator('button', {hasText: /^\+1$/}).tap(); await p.waitForTimeout(120);
    await se('LENGTH').locator('button', {hasText: /^\+16$/}).tap(); await p.waitForTimeout(120);
    await se('TEMPO').locator('button', {hasText: /^\+10$/}).tap(); await p.waitForTimeout(120);
    await se('SCENE').locator('button', {hasText: /^B$/}).tap(); await p.waitForTimeout(120);
    const meta = (await p.locator('.songrow:not(.songhead)').nth(0).locator('.meta').textContent());
    chk(meta.includes('LEN 16') && meta.includes('START 2') && /\d+ BPM/.test(meta) && meta.includes('SCENE B'),
        'die Zeile zeigt Laenge, Start, Tempo und Scene nicht: ' + meta);
    await p.locator('#songAddLoop').tap(); await p.waitForTimeout(150);
    chk((await p.locator('.songrow:not(.songhead)').nth(2).textContent()).includes('LOOP'), 'eine LOOP-Zeile laesst sich nicht anlegen');
    await se('TIMES').locator('button', {hasText: /^\+$/}).tap(); await p.waitForTimeout(120);
    await p.locator('#songAddHalt').tap(); await p.waitForTimeout(150);
    chk((await p.locator('.songrow:not(.songhead)').nth(3).textContent()).includes('HALT'), 'eine HALT-Zeile laesst sich nicht anlegen');
    await p.locator('#songClose').tap();
    const sd = await p.evaluate(() => window.synthcityDoc());
    chk(/^song\.0\.start = 1$/m.test(sd) && /^song\.0\.len = 16$/m.test(sd) && /^song\.0\.morph = 101$/m.test(sd)
        && /^song\.1\.mute = 1$/m.test(sd) && /^song\.2\.type = 1$/m.test(sd) && /^song\.2\.rep = 2$/m.test(sd) && /^song\.3\.type = 2$/m.test(sd),
        'die Song-Zeilen stehen nicht im Dokument');

    // Song aufnehmen: EXPORT WAV (offline) von Zeile 1 bis 1, ohne Ausklang -> genau 1 Zeile lang
    await p.locator('#songBtn').tap(); await p.waitForTimeout(200);
    const rp = p.locator('#recPanel');
    await rp.locator('button', {hasText: /^none$/}).tap(); await p.waitForTimeout(100);
    // TO: von "end" auf Zeile 1 herunter
    for (let i = 0; i < 4; i++) { await rp.locator('button', {hasText: '\u2212'}).nth(1).tap(); await p.waitForTimeout(60); }
    chk((await rp.textContent()).includes('TOrow 1') || (await rp.textContent()).includes('TO\u2212row 1'), 'TO laesst sich nicht auf Zeile 1 stellen: ' + await rp.textContent());
    await p.locator('#songExport').tap();
    await p.locator('#songSave').waitFor({state: 'visible', timeout: 30000});
    chk((await p.locator('#recState').textContent()).includes('24-bit'), 'nach dem Rechnen steht nicht bereit zum Speichern (24 Bit)');
    const [dl] = await Promise.all([p.waitForEvent('download', {timeout: 15000}), p.locator('#songSave').tap()]);
    const datei = await dl.path();
    const fs = require('fs');
    const groesse = fs.statSync(datei).size;
    chk(dl.suggestedFilename().startsWith('synthcity-song-') && dl.suggestedFilename().endsWith('.wav'), 'der Export heisst nicht synthcity-song-...wav');
    chk(groesse > 44 + 48000 * 6 * 0.3, 'die exportierte WAV ist zu kurz: ' + groesse);
    const kopf = fs.readFileSync(datei);
    chk(kopf.subarray(0, 4).toString('latin1') === 'RIFF' && kopf.subarray(8, 12).toString('latin1') === 'WAVE', 'der Export ist keine WAV-Datei');
    chk(kopf.readUInt16LE(34) === 24 && kopf.readUInt16LE(22) === 2 && (groesse - 44) % 6 === 0, 'der Export ist kein 24-Bit-Stereo');
    // REC LIVE: aufnehmen, was klingt
    await p.locator('#songLive').tap(); await p.waitForTimeout(1500);
    chk(await p.locator('#songLive').evaluate(e => e.classList.contains('on')), 'REC LIVE zeigt nicht, dass es aufnimmt');
    await p.locator('#songLive').tap();
    await p.waitForFunction(() => document.getElementById('songSave').textContent.includes('SAVE WAV (1'), null, {timeout: 10000});
    const [dl2] = await Promise.all([p.waitForEvent('download', {timeout: 15000}), p.locator('#songSave').tap()]);
    const k2 = fs.readFileSync(await dl2.path());
    chk(dl2.suggestedFilename().startsWith('synthcity-live-') && k2.length > 44 + 48000 * 6 * 1.0 && k2.readUInt16LE(34) === 24,
        'die Live-Aufnahme fehlt, ist zu kurz oder nicht 24 Bit: ' + k2.length);
    await p.locator('#songClose').tap();
  }

  grp('Kopieren, Einfuegen, Trigless wird Trig, benutzte Patterns');
  {
    if ((await p.locator('#play').textContent()).trim() === 'STOP') await p.locator('#play').click();
    await p.waitForTimeout(200);
    const halten = async (loc, ms = 600) => { await loc.dispatchEvent('pointerdown'); await p.waitForTimeout(ms); await loc.dispatchEvent('pointerup'); await p.waitForTimeout(200); };
    const ons = async () => p.evaluate(() => [...document.querySelectorAll('.pad')].map(e => e.classList.contains('on') ? 1 : 0).join(''));
    const docText = async () => await p.evaluate(() => window.synthcityDoc());

    // Ein leeres Pattern bekommt einen Trig: danach gilt es als benutzt und steht im Dokument
    await ptTap(12); await p.waitForTimeout(250);
    await p.locator('.trk').nth(0).locator('.nm').tap(); await p.waitForTimeout(150);
    chk(!(await p.locator('.pt').nth(12).evaluate(e => e.classList.contains('used'))), 'Pattern 13 ist schon vorher benutzt');
    await p.locator('.pad').nth(0).tap(); await p.waitForTimeout(200);
    chk(await p.locator('.pt').nth(12).evaluate(e => e.classList.contains('used')), 'Pattern 13 zeigt nach einem Trig nicht, dass es benutzt ist');
    chk(/pat\.12\.trk\.0\.st\.0 = 1/.test(await docText()), 'der Trig in Pattern 13 fehlt im Dokument');

    // Trigless Lock, dann Trig drauf: die Locks bleiben
    const pad = p.locator('.pad').nth(2);
    await halten(pad);
    const fr = (await R(p, 'trk.flt.freq'));
    await fr.scrollIntoViewIfNeeded(); await fr.tap(); await p.waitForTimeout(200);
    await p.locator('#fineBtns button').nth(0).tap(); await p.waitForTimeout(100);       // -10
    await p.locator('#fineClose').tap(); await p.waitForTimeout(150);
    await p.locator('#lockDone').tap(); await p.waitForTimeout(150);
    chk(/pat\.12\.trk\.0\.st\.2 = 2/.test(await docText()), 'der trigless Lock ist nicht angelegt');
    await pad.tap(); await p.waitForTimeout(200);
    let d = await docText();
    chk(/pat\.12\.trk\.0\.st\.2 = 1/.test(d), 'der trigless Step wird kein Trig');
    chk(/pat\.12\.trk\.0\.st\.2\.flt\.freq = \d+/.test(d), 'der Trig hat den trigless Lock geloescht');
    await pad.tap(); await p.waitForTimeout(200);                                   // Trig aus: Locks gehen mit
    chk(!/pat\.12\.trk\.0\.st\.2\./.test(await docText()), 'ein ausgeschalteter Trig behaelt seine Locks');

    // Step kopieren und einfuegen (im Lock-Modus ueber ...)
    await halten(p.locator('.pad').nth(0));
    await p.locator('#lockMore').tap(); await p.waitForTimeout(200);
    await p.locator('#pickList button', {hasText: 'copy'}).tap(); await p.waitForTimeout(150);
    await p.locator('.pad').nth(5).tap(); await p.waitForTimeout(150);                 // im Lock-Modus: Step 6 waehlen
    await p.locator('#lockMore').tap(); await p.waitForTimeout(200);
    await p.locator('#pickList button', {hasText: 'paste'}).tap(); await p.waitForTimeout(150);
    await p.locator('#lockDone').tap(); await p.waitForTimeout(150);
    chk((await ons()).slice(0, 6) === '100001', 'der Step wurde nicht eingefuegt: ' + await ons());

    // Spur kopieren: Spur 1 -> Spur 5, nur Trigs
    const muster = await ons();
    await halten(p.locator('.trk').nth(0).locator('.nm'));
    chk(await p.locator('#pick').isVisible(), 'langes Druecken auf die Spur oeffnet kein Menue');
    await p.locator('#pickList button', {hasText: 'copy'}).tap(); await p.waitForTimeout(150);
    await halten(p.locator('.trk').nth(4).locator('.nm'));
    await p.locator('#pickList button', {hasText: 'paste trigs'}).tap(); await p.waitForTimeout(150);
    await p.locator('.trk').nth(4).locator('.nm').tap(); await p.waitForTimeout(200);
    chk(await ons() === muster, 'die Trigs von Spur 1 sind nicht in Spur 5');

    // Pattern kopieren: 13 -> 14
    await ptOpen(); await halten(p.locator('.pt').nth(12));
    await p.locator('#pickList button', {hasText: 'copy'}).tap(); await p.waitForTimeout(150);
    await ptOpen(); await halten(p.locator('.pt').nth(13));
    await p.locator('#pickList button', {hasText: 'paste'}).tap(); await p.waitForTimeout(200);
    chk(await p.locator('.pt').nth(13).evaluate(e => e.classList.contains('used')), 'Pattern 14 ist nach dem Einfuegen nicht benutzt');
    await ptTap(13); await p.waitForTimeout(250);
    await p.locator('.trk').nth(4).locator('.nm').tap(); await p.waitForTimeout(200);
    chk(await ons() === muster, 'Pattern 14 hat nicht die Trigs von Pattern 13');
    await p.locator('.trk').nth(0).locator('.nm').tap();
    await ptTap(0); await p.waitForTimeout(250);
  }

  grp('FX-Spur: Effekte je Step locken');
  {
    if ((await p.locator('#play').textContent()).trim() === 'STOP') await p.locator('#play').click();
    await ptTap(0); await p.waitForTimeout(200);
    await p.locator('.trk.fxtrk').tap(); await p.waitForTimeout(200);
    chk((await p.locator('#padTitle').textContent()).startsWith('FX'), 'der Titel nennt die FX-Spur nicht');
    chk(await p.locator('#ptabs').isHidden(), 'auf der FX-Spur stehen noch die Spur-Reiter');
    const ids = await p.evaluate(() => [...document.querySelectorAll('.row')].filter(r => !r.hidden).map(r => r.dataset.id));
    chk(ids.length === 9 && ids.every(i => /^(fx\.|master\.)/.test(i)), 'die FX-Spur zeigt nicht nur die Effekte: ' + ids.join(','));
    // Ein Tipp auf einen Pad ist auf der FX-Spur ein Lock
    await p.locator('.pad').nth(4).tap(); await p.waitForTimeout(200);
    chk(await p.locator('#lockbar').isVisible(), 'ein Tipp auf der FX-Spur oeffnet keinen Lock');
    const fb = p.locator('.row[data-id="fx.a.fb"]');
    await fb.tap(); await p.waitForTimeout(200);
    await p.locator('#fineBtns button').nth(3).tap(); await p.waitForTimeout(100);       // +10
    await p.locator('#fineClose').tap(); await p.waitForTimeout(150);
    chk(await fb.evaluate(e => e.classList.contains('locked')), 'der FX-Wert ist nicht gelockt');
    await p.locator('#lockDone').tap(); await p.waitForTimeout(150);
    chk(!(await fb.evaluate(e => e.classList.contains('locked'))), 'ausserhalb des Lock-Modus steht der Lock statt des Grundwerts');
    chk(await p.locator('.pad').nth(4).evaluate(e => e.classList.contains('trigless')), 'der FX-Step zeigt seinen Lock nicht');
    chk(/^pat\.0\.fx\.st\.4\.fx\.a\.fb = \d+$/m.test(await p.evaluate(() => window.synthcityDoc())), 'der FX-Lock steht nicht im Dokument');
    // Leeren ueber langes Druecken auf FX
    await p.locator('.trk.fxtrk').dispatchEvent('pointerdown'); await p.waitForTimeout(600);
    await p.locator('.trk.fxtrk').dispatchEvent('pointerup'); await p.waitForTimeout(200);
    await p.locator('#pickList button', {hasText: 'clear all FX locks'}).tap(); await p.waitForTimeout(200);
    chk(await p.locator('#pick').evaluate(d => d.open), 'Loeschen braucht keinen zweiten Tipp mehr');
    chk(await p.locator('.pad').nth(4).evaluate(e => e.classList.contains('trigless')), 'der erste Tipp loescht schon');
    await p.locator('#pickList button.arm').tap(); await p.waitForTimeout(200);
    chk(!(await p.locator('.pad').nth(4).evaluate(e => e.classList.contains('trigless'))), 'FX-Locks lassen sich nicht leeren');
    await p.locator('.trk').nth(0).locator('.nm').tap(); await p.waitForTimeout(200);
    chk(!(await p.locator('#ptabs').isHidden()), 'zurueck auf Spur 1 fehlen die Reiter');
  }

  // Am schmalen Schirm stehen Wiederholen und KIT in den Einstellungen.
  const redoTap = async () => {
    if (await p.locator('#redoBtn').isVisible()) return p.locator('#redoBtn').tap();
    await p.locator('#setBtn').tap(); await p.waitForTimeout(150);
    await p.locator('#setRedo').tap(); await p.locator('#setClose').tap();
  };
  const libTap = async () => {
    if (await p.locator('#libBtn').isVisible()) return p.locator('#libBtn').tap();
    await p.locator('#setBtn').tap(); await p.waitForTimeout(150);
    await p.locator('#setLib').tap();
  };
  grp('Rueckgaengig / Wiederholen');
  {
    if ((await p.locator('#play').textContent()).trim() === 'STOP') await p.locator('#play').click();
    const bpm = async () => +(await p.locator('#bpm').textContent()).trim();
    await p.waitForTimeout(1200);
    const v0 = await bpm();
    await tempoStep(p, 5);
    await p.waitForTimeout(1200);
    chk(await bpm() === v0 + 5, 'Tempo nicht erhoeht');
    await p.locator('#undoBtn').tap(); await p.waitForTimeout(300);
    chk(await bpm() === v0, 'UNDO nimmt fuenf Tempo-Tipps nicht als einen Schritt zurueck: ' + await bpm());
    await redoTap(); await p.waitForTimeout(300);
    chk(await bpm() === v0 + 5, 'REDO stellt das Tempo nicht wieder her');
    await p.keyboard.press('Control+z'); await p.waitForTimeout(300);
    chk(await bpm() === v0, 'Strg+Z macht nichts');
    await p.keyboard.press('Control+Shift+z'); await p.waitForTimeout(300);
    chk(await bpm() === v0 + 5, 'Strg+Umschalt+Z macht nichts');
    chk(await p.locator('#redoBtn').isDisabled(), 'REDO bleibt aktiv, obwohl nichts mehr da ist');
    await tempoStep(p, -5);      // Tempo wie vorher fuer die naechsten Tests
    await p.waitForTimeout(1000);
  }

  grp('Klaenge und Kits');
  {
    const engine = async () => (await (await R(p, 'trk.machine')).locator('.v').textContent()).trim();
    const setEngine = async name => {
      await (await R(p, 'trk.machine')).tap(); await p.waitForTimeout(250);
      await p.locator('#pickList button', {hasText: name}).first().tap(); await p.waitForTimeout(250);
    };
    const spur = async k => { await p.locator('.trk').nth(k).locator('.nm').tap(); await p.waitForTimeout(200); };
    await spur(0);
    await setEngine('FM');
    chk(await engine() === 'FM', 'Spur 1 ist nicht FM');
    await libTap(); await p.waitForTimeout(200);
    chk(await p.locator('#lib').evaluate(d => d.open), 'KIT oeffnet die Bibliothek nicht');
    await p.locator('#libName').fill('test fm');
    await p.locator('#libSave').tap(); await p.waitForTimeout(150);
    chk(await p.locator('#libList .libRow', {hasText: 'test fm'}).count() === 1, 'gespeicherter Klang fehlt in der Liste');
    await p.locator('#libClose').tap();
    await spur(2);
    await setEngine('POLY');
    await libTap(); await p.waitForTimeout(200);
    await p.locator('#libList .libRow', {hasText: 'test fm'}).locator('button').first().tap(); await p.waitForTimeout(300);
    chk(!(await p.locator('#lib').evaluate(d => d.open)), 'Laden schliesst die Bibliothek nicht');
    chk(await engine() === 'FM', 'der Klang landet nicht auf Spur 3');
    // Kit: alle Spuren
    await libTap(); await p.waitForTimeout(150);
    await p.locator('#libKit').tap(); await p.waitForTimeout(150);
    await p.locator('#libName').fill('test kit');
    await p.locator('#libSave').tap(); await p.waitForTimeout(150);
    await p.locator('#libClose').tap();
    await setEngine('DRUM');
    await spur(0); await setEngine('SAMPLE');
    await libTap(); await p.waitForTimeout(150);
    await p.locator('#libList .libRow', {hasText: 'test kit'}).locator('button').first().tap(); await p.waitForTimeout(300);
    chk(await engine() === 'FM', 'das Kit stellt Spur 1 nicht wieder her');
    await spur(2);
    chk(await engine() === 'FM', 'das Kit stellt Spur 3 nicht wieder her');
    // Laden ist rueckgaengig zu machen
    await p.waitForTimeout(1000);
    await p.locator('#undoBtn').tap(); await p.waitForTimeout(300);
    chk(await engine() === 'DRUM', 'UNDO nimmt das Kit nicht zurueck: ' + await engine());
    await redoTap(); await p.waitForTimeout(300);
    // Loeschen braucht zwei Tipps; die Liste ueberlebt ein Neuladen
    await libTap(); await p.waitForTimeout(150);
    const del = p.locator('#libList .libRow', {hasText: 'test kit'}).locator('button').last();
    await del.tap(); await p.waitForTimeout(100);
    chk(await p.locator('#libList .libRow', {hasText: 'test kit'}).count() === 1, 'ein Tipp loescht schon');
    await del.tap(); await p.waitForTimeout(100);
    chk(await p.locator('#libList .libRow', {hasText: 'test kit'}).count() === 0, 'zwei Tipps loeschen nicht');
    await p.locator('#libClose').tap();
    await spur(0);
  }

  grp('Das Projekt ueberlebt ein Neuladen (Update der Seite)');
  {
    if ((await p.locator('#play').textContent()).trim() === 'STOP') await p.locator('#play').click();
    const bpm = async () => +(await p.locator('#bpm').textContent()).trim();
    await ptTap(0); await p.waitForTimeout(200);
    const vorher = await bpm();
    await tempoStep(p, 7);
    await p.waitForTimeout(2200);                                      // Autosave alle 1,5 s
    const doc = await p.evaluate(() => window.synthcityDoc());
    await p.reload(); await p.waitForTimeout(1800);
    chk(await bpm() === vorher + 7, 'nach dem Neuladen ist das Tempo wieder ' + await bpm() + ' statt ' + (vorher + 7));
    const sortiert = t => t.split('\n').sort().join('\n');
    chk(sortiert(await p.evaluate(() => window.synthcityDoc())) === sortiert(doc), 'nach dem Neuladen ist das Projekt nicht dasselbe');
    chk((await p.locator('#saveState').textContent()).includes('loaded'), 'die Anzeige sagt nicht, woher das Projekt kommt');
    // NEU braucht zwei Tipps und bringt die Demo zurueck - auch nach dem naechsten Neuladen
    await p.locator('#setBtn').tap(); await p.waitForTimeout(150);
    await p.locator('#setDemo').tap(); await p.waitForTimeout(150);
    chk(await bpm() === vorher + 7, 'ein einziger Tipp auf NEU setzt schon zurueck');
    await p.locator('#setDemo').tap(); await p.waitForTimeout(2200);
    chk(!(await p.locator('#set').evaluate(d => d.open)), 'die Einstellungen bleiben nach LOAD DEMO offen');
    chk(await bpm() === vorher, 'NEU bringt die Demo nicht zurueck');
    await p.reload(); await p.waitForTimeout(1800);
    chk(await bpm() === vorher, 'nach NEU und Neuladen ist das alte Projekt wieder da');
  }

  grp('POLY, FM und Werksklaenge');
  {
    const D = () => p.evaluate(() => window.synthcityDoc());
    if ((await p.locator('#play').textContent()).trim() === 'STOP') await p.locator('#play').click();
    const sichtbar = () => p.evaluate(() => [...document.querySelectorAll('#params .row')].filter(r => !r.hidden && r.offsetParent).map(r => r.dataset.id + '=' + r.querySelector('.v').textContent));
    await p.locator('.trk').nth(6).locator('.nm').tap(); await p.waitForTimeout(150);
    await p.locator('.ptab', {hasText: 'SOURCE'}).tap(); await p.waitForTimeout(150);
    await p.locator('.row[data-id="trk.machine"]').tap(); await p.waitForTimeout(200);
    await p.locator('#pick button', {hasText: /^POLY$/}).first().tap(); await p.waitForTimeout(250);
    let r = await sichtbar();
    chk(r.includes('trk.poly1.wave=SINE') && r.includes('trk.poly2.level=0 %'), 'POLY beginnt nicht mit einem Sinus: ' + r.slice(0, 6).join(', '));
    chk(!r.some(x => /^trk\.src\.[bcd]=/.test(x)), 'POLY zeigt noch die doppelten Regler SHAPE/PW/OSC2');
    chk(r.indexOf('trk.poly1.wave=SINE') < r.findIndex(x => x.startsWith('trk.src.a=')), 'die Oszillatoren stehen nicht vor DETUNE');
    await p.locator('.row[data-id="trk.machine"]').tap(); await p.waitForTimeout(200);
    await p.locator('#pick button', {hasText: /^FM$/}).first().tap(); await p.waitForTimeout(250);
    r = await sichtbar();
    chk(!r.some(x => /LINKED/.test(x)), 'FM zeigt noch LINKED: ' + r.filter(x => /LINKED/.test(x)).join(', '));
    chk(!r.some(x => /^trk\.src\.[abef]=/.test(x)) && r.some(x => x.startsWith('trk.fm2.ratio=')), 'FM zeigt die alten RATIO/LEVEL-Regler statt der Operatoren');
    chk(!r.some(x => x.startsWith('trk.fm2.atk=')), 'FM zeigt die Operator-Huellkurve, obwohl ENV aus ist');
    // Werksklang auf diese Spur, Werks-Kit auf alle
    await p.locator('#setBtn').tap(); await p.waitForTimeout(150);
    await p.locator('#setLib').tap(); await p.waitForTimeout(200);
    if (await p.locator('#libKit').evaluate(b => b.classList.contains('cur'))) { await p.locator('#libSnd').tap(); await p.waitForTimeout(150); }
    chk(await p.locator('#libList [data-factory]').count() >= 20, 'die Werksklaenge fehlen in der Liste');
    await p.locator('#libList button', {hasText: /^Acid$/}).tap(); await p.waitForTimeout(250);
    chk(/^pat\.0\.trk\.6\.flt\.reso = 104$/m.test(await D()), 'der Werksklang Acid liegt nicht auf Spur 7');
    await p.locator('#undoBtn').tap(); await p.waitForTimeout(300);
    chk(!/^pat\.0\.trk\.6\.flt\.reso = 104$/m.test(await D()), 'Rueckgaengig nimmt den Werksklang nicht zurueck');
  }

  grp('Kritik 2: Lock-Band, Laenge, Hilfe, Tasten');
  {
    if ((await p.locator('#play').textContent()).trim() === 'STOP') await p.locator('#play').click();
    await p.locator('.trk').first().locator('.nm').tap(); await p.waitForTimeout(150);
    if (!(await p.locator('#pats').evaluate(e => e.classList.contains('zu')))) { await p.locator('#patToggle').tap(); await p.waitForTimeout(150); }
    // Das Lock-Band schiebt die Pads nicht unter den Daumen, und die Stepnummer bleibt lesbar
    const y0 = (await p.locator('.pad').first().boundingBox()).y;
    const pad = p.locator('.pad').nth(6);
    await pad.dispatchEvent('pointerdown'); await p.waitForTimeout(700); await pad.dispatchEvent('pointerup'); await p.waitForTimeout(250);
    chk(await p.locator('#lockbar').isVisible(), 'langer Druck oeffnet den Lock-Modus nicht');
    chk(Math.abs((await p.locator('.pad').first().boundingBox()).y - y0) < 1, 'das Lock-Band verschiebt die Pads');
    const lt = await p.locator('#lockTxt').evaluate(e => ({t: e.innerText.trim(), w: e.getBoundingClientRect().width, sw: e.scrollWidth}));
    chk(lt.t.endsWith('7') && lt.w >= lt.sw - 1, 'die Stepnummer im Lock-Band ist abgeschnitten: ' + JSON.stringify(lt));
    await p.locator('#lockDone').tap(); await p.waitForTimeout(200);
    // Laenge ueber den Knopf: 32 Steps, dann zurueck auf 16
    await p.locator('#lenBtn').tap(); await p.waitForTimeout(200);
    await p.locator('#pickList button', {hasText: '32 steps'}).first().tap(); await p.waitForTimeout(200);
    chk((await p.locator('#lenBtn').textContent()).trim().startsWith('32'), 'der Laengen-Knopf setzt 32 Steps nicht');
    await p.locator('#lenBtn').tap(); await p.waitForTimeout(200);
    await p.locator('#pickList button', {hasText: '16 steps'}).first().tap(); await p.waitForTimeout(200);
    // Patterns sehen nicht aus wie Steps
    await p.locator('#patToggle').tap(); await p.waitForTimeout(150);
    chk((await p.locator('.pt').first().textContent()).trim() === 'P1' && await p.locator('#pats .ph').isVisible(),
        'die Pattern-Liste traegt keine P-Namen oder keine Ueberschrift');
    await p.locator('#patToggle').tap(); await p.waitForTimeout(150);
    // Hilfe ueber die Einstellungen, und Tasten
    await p.locator('#setBtn').tap(); await p.waitForTimeout(150);
    await p.locator('#setHelp').tap(); await p.waitForTimeout(150);
    chk(await p.locator('#help').evaluate(d => d.open) && (await p.locator('#help').textContent()).includes('Hold a step'),
        'die Hilfe zu den Gesten fehlt');
    await p.locator('#helpClose').tap(); await p.waitForTimeout(150);
    await p.locator('body').focus?.();
    await p.evaluate(() => document.activeElement && document.activeElement.blur());
    await p.keyboard.press('2'); await p.waitForTimeout(150);
    chk(await p.locator('.trk').nth(1).evaluate(e => e.classList.contains('sel')), 'Taste 2 waehlt Spur 2 nicht');
    await p.keyboard.press('1'); await p.waitForTimeout(150);
    // Tastatur auf einem Step: Enter schaltet, aria-pressed folgt
    const p3 = p.locator('.pad').nth(2);
    const vor = await p3.getAttribute('aria-pressed');
    await p3.focus(); await p.keyboard.press('Enter'); await p.waitForTimeout(150);
    chk(await p3.getAttribute('aria-pressed') !== vor, 'Enter auf einem Step schaltet ihn nicht');
    await p.keyboard.press('Enter'); await p.waitForTimeout(150);
    chk(await p3.getAttribute('aria-pressed') === vor, 'zweites Enter schaltet den Step nicht zurueck');
  }

  grp('Einstellungen');
  {
    const D = () => p.evaluate(() => window.synthcityDoc());
    await p.locator('#setBtn').tap(); await p.waitForTimeout(150);
    chk(await p.locator('#set').evaluate(d => d.open), 'das Zahnrad oeffnet die Einstellungen nicht');
    chk(await p.locator('#doc').count() === 0 && await p.locator('#docText').count() === 0, 'das alte DOC-Fenster gibt es noch');
    // Lautstaerke: der Regler schreibt master.vol
    await p.locator('#setVol').evaluate(e => { e.value = 60; e.dispatchEvent(new Event('input')); });
    chk(/^master\.vol = 60$/m.test(await D()), 'der Lautstaerke-Regler schreibt master.vol nicht');
    chk((await p.locator('#setVolV').textContent()).trim() !== '', 'die Lautstaerke zeigt keinen Wert');
    // Neues leeres Projekt: zwei Tipps, keine Trigs mehr, Rueckgaengig holt das alte zurueck
    const vorher = await D();
    await p.locator('#setEmpty').tap(); await p.waitForTimeout(100);
    chk(await D() === vorher, 'ein einziger Tipp auf NEW EMPTY ersetzt schon das Projekt');
    await p.locator('#setEmpty').tap(); await p.waitForTimeout(300);
    const leer = await D();
    chk(!/\.st\.\d+ = 1$/m.test(leer), 'das neue Projekt hat noch Trigs');
    chk(/^pat\.0\.trk\.0\.name = Kick$/m.test(leer), 'das neue Projekt startet nicht mit dem Grund-Kit');
    chk(await p.locator('#padHint').isVisible() && /hold it to tweak/.test(await p.locator('#padHint').textContent()),
        'leere Spur zeigt keinen Hinweis auf Tippen/Halten');
    chk(!(await p.locator('#set').evaluate(d => d.open)), 'die Einstellungen bleiben nach NEW EMPTY offen');
    await p.locator('#undoBtn').tap(); await p.waitForTimeout(300);
    chk(/^master\.vol = 60$/m.test(await D()), 'Rueckgaengig holt das alte Projekt nach NEW EMPTY nicht zurueck');
    await p.locator('#setBtn').tap(); await p.waitForTimeout(150);
    await p.locator('#setVol').evaluate(e => { e.value = 100; e.dispatchEvent(new Event('input')); });
    await p.locator('#setClose').tap();
  }
  // Am Handy muss jeder Knopf der Einstellungen zu treffen sein.
  for (const name of ['iPhone SE', 'iPhone 13 landscape']) {
    const c2 = await b.newContext({...devices[name]});
    const q = await c2.newPage();
    await q.goto(url); await q.waitForTimeout(1000);
    await q.locator('#setBtn').tap(); await q.waitForTimeout(200);
    const r = await q.evaluate(async () => {
      const W = document.documentElement.clientWidth, bad = [];
      for (const e of document.querySelectorAll('#set button:not([hidden]), #set input[type=range]')) {
        if (e.closest('[hidden]')) continue;
        e.scrollIntoView({block: 'center'});
        await new Promise(r => requestAnimationFrame(r));
        const b = e.getBoundingClientRect();
        const t = document.elementFromPoint(b.left + b.width / 2, b.top + b.height / 2);
        if (b.right > W + 1 || b.height < 30 || !(t === e || e.contains(t))) bad.push(e.id || e.textContent.trim());
      }
      return {bad, breit: document.getElementById('set').scrollWidth > document.getElementById('set').clientWidth + 1};
    });
    chk(!r.bad.length, name + ': in den Einstellungen nicht zu treffen: ' + r.bad.join(', '));
    chk(!r.breit, name + ': die Einstellungen sind breiter als der Schirm');
    await c2.close();
  }

  grp('Auf echten Handygroessen ist alles zu treffen');
  // Gemeldet am iPhone: M-Knoepfe verdeckt, Seite breiter als der Schirm. Geprueft wird,
  // ob in der Mitte jedes Bedienelements auch wirklich DIESES Element liegt.
  for (const name of ['iPhone SE', 'iPhone SE (3rd gen)', 'iPhone 13', 'iPhone 15 Pro Max', 'Pixel 7',
                      'iPhone SE landscape', 'iPhone SE (3rd gen) landscape', 'iPhone 13 Mini landscape',
                      'iPhone 13 landscape', 'iPhone 15 Pro Max landscape']) {
    const ctx = await b.newContext({...devices[name]});
    const q = await ctx.newPage();
    await q.goto(url);
    await q.waitForTimeout(1000);
    // Zuerst zugeklappt (Steps sichtbar), dann aufgeklappt: am Handy liegt die Pattern-Wahl
    // anstelle der Steps, also werden Pads und Patterns je in ihrem Zustand geprueft.
    const pruefen = async (liste) => q.evaluate(liste => {
      const W = document.documentElement.clientWidth;
      const fehlt = [];
      for (const s of liste)
        for (const el of document.querySelectorAll(s)) {
          const b = el.getBoundingClientRect();
          // Die Tempo-Pfeile weichen am Handy absichtlich (die Zahl oeffnet den Regler).
          if (b.width === 0 && (s === '#bpmUp' || s === '#bpmDn')) continue;
          // Die Spurleiste scrollt im Querformat (44-pt-Zeilen): erst hinscrollen, dann pruefen.
          if (s === '.trk .m') { el.scrollIntoView({block: 'nearest'}); Object.assign(b, {}); }
          const bb = el.getBoundingClientRect();
          const t = document.elementFromPoint(bb.left + bb.width / 2, bb.top + bb.height / 2);
          if (!(bb.width > 0 && (t === el || el.contains(t)))) fehlt.push(s);
        }
      // Apple: 44 pt Mindestmass fuer alles, was man antippt. Ausnahme Querformat: neun
      // Spuren uebereinander passen dort nicht in 9 x 44 pt, die M-Knoepfe sind dafuer breit.
      const quer = innerWidth > innerHeight;
      const klein = [];
      for (const el of document.querySelectorAll('header button, .main button, .pad, .pt, footer button')) {
        const b = el.getBoundingClientRect();
        if (b.width === 0) continue;
        // Auf dem ersten iPhone SE (320 pt hoch im Querformat) reichen 4 x 44 pt fuer Pads
        // bzw. Patterns neben Kopf- und Fussleiste nicht - dort duerfen sie etwas niedriger sein.
        const ausnahme = quer && (el.matches('.trk .m') || innerHeight < 330 && el.matches('.pad, .pt'));
        if (b.height < 43.5 && !ausnahme || b.width < 43.5)
          klein.push((el.id || el.className.split(' ')[0] || el.textContent.trim().slice(0, 8)) + ' ' + Math.round(b.width) + 'x' + Math.round(b.height));
      }
      const reihen = document.querySelectorAll('.row');
      let sichtbar = 0;
      for (const row of reihen) { const b = row.getBoundingClientRect(); if (b.top < innerHeight - 60 && b.bottom > 0) sichtbar++; }
      return {W, scroll: document.documentElement.scrollWidth, fehlt: [...new Set(fehlt)], sichtbar, klein: [...new Set(klein)]};
    }, liste);
    const r = await pruefen(['.trk .m', '#play', '#fill', '#songBtn', '#smpBtn', '#setBtn',
                             '#bpmUp', '#bpmDn', '#bpm', '#patToggle', '#morph', '.pad']);
    await q.locator('#patToggle').click(); await q.waitForTimeout(150);
    const r2 = await pruefen(['.pt', '#patToggle']);
    r.fehlt.push(...r2.fehlt); r.klein.push(...r2.klein);
    chk(r.scroll <= r.W, name + ': die Seite ist breiter als der Schirm (' + r.scroll + ' > ' + r.W + ')');
    chk(r.fehlt.length === 0, name + ': nicht zu treffen: ' + r.fehlt.join(', '));
    chk(r.sichtbar >= 2, name + ': fuer die Regler bleibt kein Platz');
    chk(r.klein.length === 0, name + ': kleiner als 44 pt: ' + r.klein.slice(0, 8).join(', '));
    // Die Kennung (trk.note ...) ist fuer Spieler unsichtbar
    chk(await q.evaluate(() => [...document.querySelectorAll('.row .nm small')].every(e => e.getBoundingClientRect().height === 0)), name + ': interne Kennungen sind sichtbar');
    // Auch jedes Fenster muss auf den Schirm passen, samt allem, was darin ist.
    const dlg = await q.evaluate(() => {
      const W = document.documentElement.clientWidth, out = [];
      for (const d of document.querySelectorAll('dialog')) {
        d.showModal();
        const br = d.getBoundingClientRect();
        if (br.right > W + 1 || br.left < -1) out.push(d.id + ' breiter als der Schirm');
        if (d.scrollWidth > d.clientWidth + 1) out.push(d.id + ' laeuft quer ueber');
        for (const el of d.querySelectorAll('button')) {
          const b = el.getBoundingClientRect();
          if (b.width > 0 && b.height > 0 && b.height < 43.5 && !el.closest('[hidden]')) out.push(d.id + ': ' + (el.id || el.textContent.trim().slice(0, 14)) + ' nur ' + Math.round(b.height) + ' pt hoch');
        }
        for (const el of d.querySelectorAll('button, canvas, label')) {
          const b = el.getBoundingClientRect();
          if (b.width > 0 && (b.right > br.right + 1 || b.left < br.left - 1)) out.push(d.id + ': ' + (el.id || el.textContent.trim().slice(0, 14)));
        }
        d.close();
      }
      // Keine Escape-Schreibweise als sichtbarer Text
      if (/\\u[0-9a-f]{4}/i.test(document.body.innerText + [...document.querySelectorAll('dialog')].map(d => d.textContent).join(' ')))
        out.push('\\u... steht als Text da');
      return out;
    });
    chk(dlg.length === 0, name + ': ' + dlg.slice(0, 4).join(' | '));
    if (!name.includes('landscape')) { await ctx.close(); continue; }
    chk(await q.locator('.trk').nth(7).locator('.m').isVisible(), name + ': Spur 8 ist nicht zu sehen');
    chk(await q.locator('.trk.fxtrk').isVisible(), name + ': die FX-Spur ist nicht zu sehen');
    await ctx.close();
  }

  grp('Lock-Modus am Handy: Halten, DONE, wieder Halten');
  // Gemeldet: der Lock-Modus ging "manchmal nicht mehr". Das Halten oeffnet das Lock-Band, das
  // schiebt alles nach unten, und der Klick nach dem Abheben traf dann SEL - ab da waehlte jedes
  // Halten Steps aus, statt zu locken. Darum echte Touch-Ereignisse, wie am Handy.
  for (const name of ['iPhone 13', 'iPhone SE', 'iPhone 13 landscape']) {
    const c3 = await b.newContext({...devices[name]});
    const q = await c3.newPage();
    await q.goto(url); await q.waitForTimeout(1000);
    const cdp = await c3.newCDPSession(q);
    const halte = async (sel, ms) => {
      const bb = await q.locator(sel).first().boundingBox(); const pt = {x: bb.x + bb.width / 2, y: bb.y + bb.height / 2};
      await cdp.send('Input.dispatchTouchEvent', {type: 'touchStart', touchPoints: [pt]}); await q.waitForTimeout(ms);
      await cdp.send('Input.dispatchTouchEvent', {type: 'touchEnd', touchPoints: []}); await q.waitForTimeout(400);
    };
    const st = () => q.evaluate(() => window.synthcityLock());
    for (let i = 2; i < 6; i++) {
      await halte('.pad >> nth=' + i, 600);
      const z = await st();
      chk(z.step === i && !z.sel, name + ': Halten auf Step ' + (i + 1) + ' oeffnet den Lock-Modus nicht: ' + JSON.stringify(z));
      if (z.step !== i) break;
      if (i === 2) {
        const bar = await q.evaluate(() => { const l = document.getElementById('lockbar'), r = l.getBoundingClientRect();
          return {over: l.scrollWidth - l.clientWidth, right: r.right, vw: innerWidth,
                  klein: [...l.querySelectorAll('button')].filter(x => x.offsetParent && x.getBoundingClientRect().height < 43.5).map(x => x.id)}; });
        chk(bar.over <= 1 && bar.right <= bar.vw + 0.5, name + ': das Lock-Band ragt ueber den Rand: ' + JSON.stringify(bar));
        chk(bar.klein.length === 0, name + ': zu kleine Knoepfe im Lock-Band: ' + bar.klein.join(','));
      }
      await halte('#lockDone', 60);
      const y = await st();
      chk(y.step === -1 && !y.sel, name + ': DONE schliesst nicht sauber: ' + JSON.stringify(y));
    }
    await c3.close();
  }

  grp('Im Stillstand wird nicht neu gezeichnet');
  // Audit: vorher 60 Layouts und ~135 ms Skript je Sekunde, obwohl nichts lief (Akku, Waerme).
  {
    const c4 = await b.newContext({...devices['iPhone 13']});
    const q = await c4.newPage();
    await q.goto(url); await q.waitForTimeout(1500);
    const cdp = await c4.newCDPSession(q); await cdp.send('Performance.enable');
    const m = async () => Object.fromEntries((await cdp.send('Performance.getMetrics')).metrics.map(x => [x.name, x.value]));
    const a0 = await m(); await q.waitForTimeout(3000); const a1 = await m();
    const lay = (a1.LayoutCount - a0.LayoutCount) / 3;
    chk(lay < 5, 'im Stillstand ' + lay.toFixed(1) + ' Layouts je Sekunde');
    // Eine Eingabe wird trotzdem sofort gezeigt
    const vor = await q.locator('.pad').nth(6).evaluate(e => e.classList.contains('on'));
    await q.locator('.pad').nth(6).tap(); await q.waitForTimeout(120);
    chk(await q.locator('.pad').nth(6).evaluate(e => e.classList.contains('on')) !== vor, 'ein Tipp auf ein Pad zeigt sich nicht sofort');
    await c4.close();
  }

  grp('Keine Fehler in der Konsole');
  chk(fehler.length === 0, 'Fehler: ' + fehler.join(' | '));

  await b.close();
  console.log(fails ? `\nFEHLGESCHLAGEN: ${fails} von ${checks} Pruefungen`
                    : `\nOK: ${checks} Pruefungen ok, 0 Fehler`);
  process.exit(fails ? 1 : 0);
})();
