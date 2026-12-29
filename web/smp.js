  /* SPDX-License-Identifier: MPL-2.0 */
  /* ---- les samples : insere dans ui.js, apres seq.js ---- */
  const SHZ = 22050, secondes = (n) => (n / SHZ).toFixed(n < 10 * SHZ ? 2 : 1).replace('.', ',') + ' s';
  const banque = () => { const n = X.smp_save(), o = X.smp_buf(); return new Uint8Array(X.memory.buffer).slice(o, o + n); };
  const lireBanque = (b) => { if (!b || b.length > 300000) return false; new Uint8Array(X.memory.buffer).set(b, X.smp_buf()); return !!X.smp_load(b.length); };
  let dessin = {}, avant = null;                           /* avant : la banque d'avant une suppression ou une ouverture */
  const ranger = (cle, b) => { try { if (b) localStorage.setItem(cle, b64(b)); else localStorage.removeItem(cle); return true; } catch { return false; } };
  const banqueChangee = (retour) => {
    dessin = {}, avant = retour || null;
    if (noeud) noeud.port.postMessage({ banque: banque() });
    if (!ranger('sinetek1-banque', banque()) | !ranger('sinetek1-banque-avant', avant)) dire('Le navigateur refuse de garder tes samples. Enregistre ton projet dans un fichier.');
  };
  const trouver = (nom) => { for (let i = 0; i < 32; i++) if (X.smp_len(i) && lire(X.smp_title(i)) === nom) return i; return -1; };
  /* le morceau de depart a besoin de son break, ou qu'il soit dans la banque */
  function breakMaison() {
    let i = trouver('BREAK MAISON');
    if (i < 0) { i = X.smp_house(); if (i < 0) return dire('Pas de place pour le break du morceau de départ : supprime un sample.'); banqueChangee(); }
    ordre('lab_sel', 7), ordre('lab_set', ID.sample, i), ordre('lab_sel', piste);
  }

  /* un fichier de projet : "SQP1", la taille du projet, le projet, la banque */
  function emballer() {
    const p = projet(), b = banque(), o = new Uint8Array(8 + p.length + b.length);
    o.set([83, 81, 80, 49]), new DataView(o.buffer).setUint32(4, p.length, true), o.set(p, 8), o.set(b, 8 + p.length);
    return o;
  }
  function deballer(o) {                                   /* 0 refuse, 1 projet seul, 2 projet et samples */
    if (o.length < 9 || String.fromCharCode(...o.subarray(0, 4)) !== 'SQP1') return +poserProjet(o);
    const n = new DataView(o.buffer, o.byteOffset).getUint32(4, true), ici = banque();
    if (n > o.length - 8 || !lireBanque(o.slice(8 + n))) return 0;
    if (!poserProjet(o.slice(8, 8 + n))) return lireBanque(ici), 0;
    if (egal(ici, banque())) return 1;
    return banqueChangee(ici), 2;
  }

  /* ---- fabriquer un sample ---- */
  const nomSur = (s) => s.replace(/\.[^.]*$/, '').normalize('NFD').replace(/[^\x20-\x7e]/g, '').replace(/[<>&"'\\_]/g, ' ').replace(/\s+/g, ' ').trim().toUpperCase().slice(0, 15).trim() || 'SAMPLE';
  /* x : mono, 22050 Hz. Le silence du debut part, le niveau monte ; rend [numero, coupe] ou le refus */
  function encoder(x, nom) {
    let pic = 0, a = 0, n; for (const v of x) if (Math.abs(v) > pic) pic = Math.abs(v);
    if (!(pic > 1e-4)) return 'ce son est vide ou muet';
    while (Math.abs(x[a]) < pic * .01) a++;
    a = Math.max(0, a - 8), n = Math.min(x.length - a, 20 * SHZ, X.smp_room());
    if (X.smp_room() < 2000) return 'la banque est pleine : supprime un sample';
    if (n < 16) return 'ce son est trop court';
    const coupe = n < x.length - a, d = new Int16Array(X.memory.buffer, X.smp_in(), n), m = new Uint8Array(X.memory.buffer, X.smp_name(), 16);
    for (let i = 0; i < n; i++) d[i] = x[a + i] * 30000 / pic * (coupe ? Math.min(1, (n - i) / 200) : 1);
    m.fill(0), [...nom].forEach((c, i) => { m[i] = c.charCodeAt(0); });
    const r = X.smp_add(n);
    return r >= 0 ? [r, coupe] : r === -1 ? 'la banque a déjà 32 samples : supprimes-en un' : 'la banque est pleine : supprime un sample';
  }
  function installer(r, nom) {
    if (typeof r === 'string') return dire(`${nom} : ${r}.`);
    banqueChangee(), prendre(r[0]);
    dire(`${nom} est sur la piste ${J.pistes[piste]}.${r[1] ? ' Il était trop long : la fin est coupée.' : ''} ANNULER remet l'ancien son de la piste.`);
  }
  const prendre = (i) => { fixer(), ordre('lab_sample', i), verr = false, moteur = -1, edite(), sonDePiste(), octaveBase(), dessiner(), voirSeq(); };
  async function importer(f) {
    if (!f || piste < 0) return;
    if (f.size > 60e6) return dire('Ce fichier dépasse 60 Mo : coupe d\'abord le passage que tu veux.');
    dire(`Import de ${f.name}...`);
    const nom = nomSur(f.name), t = piste; let b;
    try { b = await new OfflineAudioContext(1, 1, SHZ).decodeAudioData(await f.arrayBuffer()); } catch { return dire('Le navigateur ne sait pas lire ce fichier. Essaie en WAV ou en MP3.'); }
    if (piste !== t) return dire('Import abandonné : tu as changé de piste. Recommence.');
    const x = new Float32Array(b.length);
    for (let c = 0; c < b.numberOfChannels; c++) { const v = b.getChannelData(c); for (let i = 0; i < x.length; i++) x[i] += v[i] / b.numberOfChannels; }
    installer(encoder(x, nom), nom);
  }
  $('simport').onclick = () => $('sfichier').click();
  $('sfichier').onchange = () => { const f = $('sfichier').files[0]; $('sfichier').value = ''; importer(f); };
  addEventListener('dragover', (e) => e.preventDefault()), addEventListener('drop', (e) => { e.preventDefault(), importer(e.dataTransfer?.files[0]); });
  $('sresample').onclick = async () => {
    const t = piste, nom = 'PATTERN ' + (pat + 1), n = Math.round(X.seq_pat_get(pat, 0) * 15 / X.seq_bpm_get() * 44100), p = projet(), k = banque();
    dire('Le pattern devient un sample...');
    try {
      const Y = (await WebAssembly.instantiate(octets, {})).instance.exports, c = new OfflineAudioContext(1, Math.max(1, n >> 1), SHZ), b = c.createBuffer(1, n, 44100), d = b.getChannelData(0);
      new Uint8Array(Y.memory.buffer).set(k, Y.smp_buf()), Y.smp_load(k.length), Y.lab_init(1), new Uint8Array(Y.memory.buffer).set(p, Y.seq_buffer()), Y.seq_read(p.length), Y.seq_mute(muets), Y.seq_select(pat), Y.seq_play(1, 0);
      for (let i = 0; i < n; i += 128) { const f = new Float32Array(Y.memory.buffer, Y.seq_render(128), 256); for (let j = 0; j < 128 && i + j < n; j++) d[i + j] = .5 * (f[j] + f[j + 128]); }
      const s = c.createBufferSource(); s.buffer = b, s.connect(c.destination), s.start();
      const x = (await c.startRendering()).getChannelData(0);
      if (piste !== t) return dire('Abandonné : tu as changé de piste. Recommence.');
      installer(encoder(x, nom), nom);
    } catch (e) { dire('Le pattern n\'a pas pu devenir un sample : ' + e.message); }
  };
  $('sremettre').onclick = () => { const ici = banque(), b = avant; if (lireBanque(b)) banqueChangee(ici), dessiner(), voirSeq(), dire('Samples remis.'); };
  $('ssupprimer').onclick = () => {
    const i = lu(ID.sample), nom = lire(X.smp_title(i)); if (!X.smp_len(i)) return;
    const ici = banque(); X.smp_del(i), banqueChangee(ici), dessiner(), voirSeq(), dire(`${nom} est supprimé : les pistes qui le jouaient se taisent. REMETTRE LES SAMPLES le ramène.`);
  };

  /* ---- la liste, l'onde et les tranches ---- */
  function voirSmp() {
    const z = $('sliste'), actif = X.lab_engine() === 4, i0 = actif ? lu(ID.sample) : -1; z.textContent = '';
    for (let i = 0; i < 32; i++) {
      const n = X.smp_len(i); if (!n) continue;
      const nom = lire(X.smp_title(i)), b = el('button', { textContent: nom, title: secondes(n) });
      b.setAttribute('aria-pressed', i === i0);
      b.onclick = () => { if (X.lab_engine() === 4) poser(ID.sample, i), dessiner(), voirSeq(), ecouter(lu(ID.tranche)); else prendre(i), ecouter(0), dire(`${nom} est sur la piste ${J.pistes[piste]}. ANNULER remet l'ancien son.`); };
      z.append(b);
    }
    $('splace').textContent = X.smp_room() < 0 ? `Trop pour la FM-1 : ${secondes(-X.smp_room())} à enlever` : `Reste ${secondes(X.smp_room())} sur ${secondes(2724 * 128)}`;
    $('sremettre').hidden = !avant, $('sonde').hidden = !actif;
    if (actif) $('stranches').value = lu(ID.tranches), $('ssupprimer').disabled = !X.smp_len(i0), voirOnde();
  }
  const bornes = () => { const a = lu(ID.depart) / 127, b = lu(ID.arrivee) / 127; return a < b ? [a, b] : [b, a]; };
  function voirOnde() {
    if (piste < 0 || X.lab_engine() !== 4) return;
    const c = $('songraphe'), k = devicePixelRatio || 1, w = c.clientWidth, h = c.clientHeight, i = lu(ID.sample); if (!w) return;
    c.width = Math.round(w * k), c.height = Math.round(h * k);
    const g = c.getContext('2d'); g.setTransform(k, 0, 0, k, 0, 0);
    g.font = '600 13px Bahnschrift, sans-serif', g.textBaseline = 'middle';
    if (!X.smp_len(i)) return g.fillStyle = '#a59d8f', g.fillText('Ce sample n\'est plus dans la banque : choisis-en un autre.', 12, h / 2);
    const n = Math.min(1024, Math.round(w)), cle = i + '/' + n;
    if (dessin.cle !== cle) dessin = { cle, d: new Float32Array(X.memory.buffer, X.smp_draw(i, n), n).slice() };
    const [a, b] = bornes(), m = 1 << lu(ID.tranches), t = lu(ID.tranche) & m - 1, l = (b - a) / m;
    if (m > 1) g.fillStyle = '#37322b', g.fillRect((a + t * l) * w, 0, l * w, h);
    for (let x = 0; x < n; x++) { const q = x / n; g.fillStyle = q < a || q > b ? '#4a443b' : HEX[0]; const y = Math.max(1, dessin.d[x] * h * .46); g.fillRect(q * w, h / 2 - y, Math.max(1, w / n - .3), 2 * y); }
    for (let j = 0; j < m; j++) { const x = (a + j * l) * w; g.fillStyle = '#efe9dd', g.globalAlpha = .55, g.fillRect(x, 0, 1, h), g.globalAlpha = 1; if (l * w > 18 && m > 1) g.fillText(j + 1, x + 4, 10); }
    g.fillStyle = '#f3bd2f'; for (const x of [a * w, b * w]) g.fillRect(Math.min(w - 3, Math.max(0, x - 1.5)), 0, 3, h);
  }
  const ecouter = async (t) => {                           /* joue une tranche sans changer le reglage */
    await activer();
    for (const i of [ID.sample, ID.tranches, ID.depart, ID.arrivee]) envoi('lab_set', i, lu(i));
    envoi('lab_set', ID.tranche, t), envoi('lab_note', 57, 110);
    for (const i of [ID.sample, ID.tranches, ID.depart, ID.arrivee, ID.tranche]) envoi('lab_set', i, X.lab_get(i));
    if (X.lab_get(ID.lecture)) setTimeout(() => envoi('lab_off'), 400);
  };
  { let bord = null; const C = $('songraphe'), ou = (e) => { const r = C.getBoundingClientRect(); return [Math.min(1, Math.max(0, (e.clientX - r.left) / r.width)), 9 / r.width]; };
    const tirer = (e) => { poser(bord, Math.round(ou(e)[0] * 127)), rafraichir.forEach((f) => f()), voirOnde(); };
    C.onpointerdown = (e) => {
      if (e.button || !X.smp_len(lu(ID.sample))) return;
      const [x, p] = ou(e), [a, b] = bornes(), m = 1 << lu(ID.tranches);
      const da = Math.abs(x - lu(ID.depart) / 127), db = Math.abs(x - lu(ID.arrivee) / 127);
      if (Math.min(da, db) < p) return C.setPointerCapture(e.pointerId), bord = da < db ? ID.depart : ID.arrivee, tirer(e);
      if (x < a || x > b) return;
      const t = Math.min(m - 1, Math.floor((x - a) / (b - a) * m)); if (m > 1) poser(ID.tranche, t), rafraichir.forEach((f) => f()), voirOnde();
      ecouter(t);
    };
    C.onpointermove = (e) => { if (bord !== null) tirer(e); }, C.onpointerup = C.onpointercancel = () => { bord = null; }; }
  ['Aucune', '2', '4', '8', '16', '32'].forEach((n, i) => $('stranches').add(new Option(n, i)));
  $('stranches').onchange = () => { poser(ID.tranches, +$('stranches').value), panneau(), voirOnde(); };
  $('sposer').onclick = () => {
    if (!X.smp_len(X.lab_get(ID.sample))) return;
    fixer(); if (!X.lab_get(ID.tranches)) ordre('lab_set', ID.tranches, 4);
    const m = 1 << X.lab_get(ID.tranches), a = X.lab_get(ID.depart), b = X.lab_get(ID.arrivee), d = X.smp_len(X.lab_get(ID.sample)) / SHZ * Math.abs(b - a) / 127 / 2 ** (X.lab_value(ID.accord, X.lab_get(ID.accord)) / 12) * X.seq_bpm_get() / 15;
    const n = Math.max(m, [4, 8, 16, 32, 64].reduce((u, v) => (Math.abs(Math.log(v / d)) < Math.abs(Math.log(u / d)) ? v : u))); let plein = false;
    for (let s = 0; s < 64; s++) if (lis(FL, s) || X.seq_locks(pat, piste, s)) enlever(piste, s);
    for (let j = 0; j < m; j++) { ecris(FL, 1, j * n / m); if (!ordre('seq_lock', pat, piste, j * n / m, ID.tranche, j)) plein = true; }
    ordre('seq_track_set', pat, piste, 0, n); if (n > X.seq_pat_get(pat, 0)) ordre('seq_pat_set', pat, 0, n);
    pasSel = page = 0, edite(), panneau(), voirSeq(), dire(plein ? 'La réserve de verrous du pattern est pleine : certaines tranches manquent.' : `${m} tranches posées sur ${n} pas. Déplace, enlève ou mélange-les.`);
  };
  $('smelanger').onclick = () => {
    const m = 1 << X.lab_get(ID.tranches); let k = 0, plein = false;
    if (m < 2) return dire('Choisis d\'abord un nombre de tranches.');
    fixer(); for (let s = 0; s < long(); s++) if (lis(FL, s) & 1 && s % 16 && chance(.6)) { if (ordre('seq_lock', pat, piste, s, ID.tranche, de(m))) k++; else plein = true; }
    edite(), panneau(), voirSeq(), dire(plein ? 'La réserve de verrous du pattern est pleine : certaines tranches n\'ont pas bougé.' : k ? 'Tranches mélangées. ANNULER revient en arrière.' : 'Aucun pas à mélanger : pose d\'abord les tranches sur les pas.');
  };
  addEventListener('resize', () => voirOnde());

  { const g = localStorage.getItem('sinetek1-banque'), v = localStorage.getItem('sinetek1-banque-avant');
    if (g === null || !lireBanque(de64(g))) {
      if (g !== null) { try { localStorage.setItem('sinetek1-banque-abimee', g); } catch { /* tant pis */ } dire('Tes samples gardés étaient abîmés : je remets le break maison.'); }
      X.smp_house(); if (g !== null) ranger('sinetek1-banque', banque());
    }
    if (v !== null) avant = de64(v); }
