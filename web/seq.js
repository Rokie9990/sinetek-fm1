  /* SPDX-License-Identifier: MPL-2.0 */
  /* ---- le sequenceur : insere dans ui.js, dont il partage les fonctions ---- */
  const FL = 0, NO = 1, DU = 2, CO = 3, RO = 4, DE = 5, NT = J.pistes.length, NV = P.length + 6, SYNTHE = 8;
  const el = (tag, o, ...k) => { const n = Object.assign(document.createElement(tag), o); n.append(...k); return n; };
  const envoi = (f, ...a) => { if (noeud) noeud.port.postMessage({ f, a }); };             /* la lecture ne concerne que la copie qui joue */
  const lis = (k, s = pasSel, t = piste) => X.seq_step_get(pat, t, s, k);
  const ecris = (k, v, s = pasSel, t = piste) => ordre('seq_step_set', pat, t, s, k, v);
  const long = (t = piste) => X.seq_track_get(pat, t, 0);
  const allonger = (t, n) => { ordre('seq_track_set', pat, t, 0, n); if (n > X.seq_pat_get(pat, 0)) ordre('seq_pat_set', pat, 0, n); };     /* le pattern ne coupe pas ses pistes */
  let vueNotes = true, page = 0, muets = 0, copiePat = -1, source = 1, ligne = 0, etat = [], cases = [], notes = [], bpmLabo = 175;
  let G = { gamme: 1, ton: 0, oct: 0, mode: 1 };
  try { const g = objet(JSON.parse(localStorage.getItem('sinetek1-vue') || '{}')); if (entier(g.gamme, 0, GAMMES.length - 1) && entier(g.ton, 0, 11) && entier(g.oct, -2, 2) && entier(g.mode, 0, 2)) G = g; } catch { /* la vue par defaut */ }
  const garderVue = () => { try { localStorage.setItem('sinetek1-vue', JSON.stringify(G)); } catch { /* sans importance */ } };

  /* le projet, sa sauvegarde et l'annulation : un etat est retenu quand les changements se calment */
  const projet = () => { const n = X.seq_write(), o = X.seq_buffer(); return new Uint8Array(X.memory.buffer).slice(o, o + n); };
  const egal = (a, b) => a.length === b.length && a.every((v, i) => v === b[i]);
  let hist = [], retenu, minuteur;
  const ecrireProjet = () => { try { localStorage.setItem('sinetek1-projet', b64(retenu)); } catch { dire('Le navigateur refuse de garder ton projet. Enregistre-le dans un fichier.'); } };
  const fixer = () => {
    clearTimeout(minuteur); const p = projet();
    if (egal(p, retenu)) return;
    hist.push(retenu); if (hist.length > 40) hist.shift();
    retenu = p, ecrireProjet(), $('sannuler').disabled = false; if (piste >= 0) $('retour').disabled = false;
  };
  const edite = () => { clearTimeout(minuteur), minuteur = setTimeout(fixer, 350); };
  addEventListener('pagehide', fixer);
  const poserProjet = (p) => {
    if (!p || p.length > 140000) return false;
    new Uint8Array(X.memory.buffer).set(p, X.seq_buffer());
    if (!X.seq_read(p.length)) return false;
    if (noeud) noeud.port.postMessage({ projet: p });
    return true;
  };
  const toutVoir = () => { if (piste >= 0) $('bpm').value = X.seq_bpm_get(), sonDePiste(), dessiner(); voirSeq(), voirSong(); };
  const annulerSeq = () => { fixer(); const p = hist.pop(); if (p) poserProjet(p), retenu = p, ecrireProjet(), toutVoir(); $('sannuler').disabled = $('retour').disabled = !hist.length; };

  /* ---- une piste, un pas ---- */
  const sonDePiste = () => {
    const n = lire(X.lab_patch() + 4).trim(), i = PRESETS.findIndex((p) => p.nom === n), ici = copie();
    cour = i, usine = ici;
    if (i >= 0) X.lab_load(i), usine = copie(), new Uint8Array(X.memory.buffer).set(ici, X.lab_buffer()), X.lab_patch_load(N);
  };
  function choisirPiste(t) {
    if (t === piste) return;
    relacher(), piste = t, ordre('lab_sel', t), moteur = -1, sonDePiste(), octaveBase(), dessiner(), voirSeq();
  }
  const enleverVerrous = (t, s) => { for (let i = 0; i < NV; i++) if (X.seq_lock_get(pat, t, s, i) >= 0) ordre('seq_lock', pat, t, s, i, -1); };
  const enlever = (t, s) => { enleverVerrous(t, s); for (const [k, v] of [[FL, 0], [NO, 0], [DU, 5], [CO, 0], [RO, 0], [DE, 0]]) ecris(k, v, s, t); };
  const mettrePas = (t, s, on) => { if (on) ecris(FL, lis(FL, s, t) | 1, s, t); else enlever(t, s); edite(); };
  const choisirPas = (s) => { pasSel = s, page = s >> 4, rafraichir.forEach((f) => f()), voirSeq(); };
  const racine = () => { const e = X.lab_engine(); return e === 1 || (e === 0 && X.lab_family() === 8) ? 31 : e === 0 ? 55 : 57; };
  const nomDe = (n) => { const m = racine() + n; return NOTES[(((m - 55) % 12) + 12) % 12] + ' ' + (Math.floor(m / 12) - 1); };
  const nomReglage = (i) => (i >= P.length ? 'CONNEXION ' + (i - P.length + 1) : i >= J.base.s1 && i < J.base.cablage ? `S${Math.floor((i - J.base.s1) / J.base.parSinus) + 1} ${P[i].label}` : P[i].label);

  /* conditions : le meme codage que core/seq.h */
  const CONDS = [['', [[0, 'Toujours']]], ['Au hasard', [5, 10, 20, 25, 33, 50, 66, 75, 80, 90, 95].map((v) => [v, v + ' % de chances'])],
    ['Moments', [[100, 'Premier tour'], [101, 'Sauf premier tour'], [102, 'Pendant FILL'], [103, 'Sauf pendant FILL']]], ['Un tour sur...', []], ['Tous les tours sauf...', []]];
  { let c = 0; for (let b = 2; b <= 8; b++) for (let a = 1; a <= b; a++, c++) CONDS[3][1].push([110 + c, `${a}:${b}`]), CONDS[4][1].push([150 + c, `sauf ${a}:${b}`]); }
  const nomCond = (c) => { for (const [, l] of CONDS) for (const [v, n] of l) if (v === c) return n; return c + ' % de chances'; };

  /* ---- les lignes de pas ---- */
  J.pistes.forEach((nom, t) => {
    const b = el('button', { className: 'nom', textContent: nom }), m = el('button', { className: 'muet', textContent: 'M', title: 'Couper la piste' }), v = el('input', { type: 'range', min: 0, max: 127 });
    b.onclick = () => choisirPiste(t);
    m.setAttribute('aria-label', 'Couper ' + nom), m.onclick = () => { muets ^= 1 << t, envoi('seq_mute', muets), voirSeq(); };
    v.setAttribute('aria-label', 'Niveau ' + nom), v.title = 'Niveau', v.oninput = () => { ordre('seq_level', t, +v.value), edite(); };
    $('lignes').append(b, m, v);
    cases.push(Array.from({ length: 16 }, (_, i) => { const c = el('i', {}); c.dataset.t = t, c.dataset.i = i; $('lignes').append(c); return c; }));
  });
  const voirCase = (t, i) => {
    const s = 16 * page + i, f = lis(FL, s, t), c = cases[t][i], r = lis(RO, s, t);
    c.className = [f & 1 ? 'on' : i % 4 ? '' : 'temps', f & 2 && 'acc', f & 4 && 'gl', t >= SYNTHE && 'syn', s >= long(t) && 'hors', X.seq_locks(pat, t, s) && 'ver', lis(CO, s, t) && 'cond', t === piste && s === pasSel && 'choisi',
      joue && etat[12] === pat && etat[t] === s && 'joue'].filter(Boolean).join(' ');
    c.textContent = f & 1 && r > 1 ? r : '';
  };
  function voirSeq() {
    if (piste < 0) return;
    const noms = $('lignes').querySelectorAll('.nom'), ms = $('lignes').querySelectorAll('.muet'), vs = $('lignes').querySelectorAll('input');
    for (let t = 0; t < NT; t++) {
      noms[t].setAttribute('aria-pressed', t === piste), ms[t].setAttribute('aria-pressed', !!(muets >> t & 1)), vs[t].value = X.seq_level_get(t);
      for (let i = 0; i < 16; i++) voirCase(t, i);
    }
    voirPatterns();
    [...$('pages').children].forEach((b, i) => { b.setAttribute('aria-pressed', i === page), b.classList.toggle('vide', 16 * i >= long()); });
    $('plong').value = X.seq_pat_get(pat, 0), $('swing').value = X.seq_pat_get(pat, 1), $('tlong').value = long(), $('tvit').value = X.seq_track_get(pat, piste, 1);
    $('nompiste').textContent = J.pistes[piste];
    $('lignes').setAttribute('aria-label', `Pas des 12 pistes. ${J.pistes[piste]}, pas ${pasSel + 1} : ${lis(FL) & 1 ? 'joué' : 'vide'}. Flèches pour se déplacer, Entrée pour mettre ou enlever.`);
    voirDetail(), voirNotes(), voirSmp(), voirLive();
  }
  function voirPatterns() {
    [...$('patterns').children].forEach((b, i) => { b.setAttribute('aria-pressed', i === pat), b.classList.toggle('plein', !!X.seq_used(i)), b.classList.toggle('joue', joue && etat[12] === i), b.classList.toggle('attend', joue && source === 1 && etat[15] === i && etat[12] !== i); });
  }
  function voirDetail() {
    const f = lis(FL), on = !!(f & 1);
    $('nompas').textContent = `Pas ${pasSel + 1}`;
    $('pjoue').setAttribute('aria-pressed', on), $('pacc').setAttribute('aria-pressed', !!(f & 2)), $('pgl').setAttribute('aria-pressed', !!(f & 4));
    for (const i of ['pacc', 'pgl', 'pnote', 'pduree', 'proll', 'pdec']) $(i).disabled = !on;
    if ($('pnote').dataset.r !== String(racine())) { $('pnote').dataset.r = racine(), $('pnote').textContent = ''; for (let n = 36; n >= -24; n--) $('pnote').add(new Option(nomDe(n), n)); }
    const option = (id, v, nom) => { if (![...$(id).options].some((o) => +o.value === v)) $(id).add(new Option(nom, v)); $(id).value = v; };
    option('pnote', lis(NO), nomDe(lis(NO))), option('pcond', lis(CO), nomCond(lis(CO))), option('pduree', lis(DU), lis(DU) / 8 + ' pas');
    $('proll').value = Math.max(1, lis(RO)), $('pdec').value = lis(DE);
    const l = []; for (let i = 0; i < NV; i++) { const v = X.seq_lock_get(pat, piste, pasSel, i); if (v >= 0) l.push(`${nomReglage(i)} ${i >= P.length ? v - 100 : v}`); }
    $('verrous').textContent = (l.length ? `Verrous de ce pas : ${l.join(', ')}. ` : verr ? 'Tourne un potard : le changement ne vaudra que pour ce pas. ' : '') + `Réserve du pattern : ${X.seq_locks(pat, 0, -1)} sur 512.`;
    $('verrouiller').setAttribute('aria-pressed', verr), $('deverrouiller').disabled = !l.length;
    $('titreson').textContent = verr ? `Verrous du pas ${pasSel + 1}` : '';
    document.body.classList.toggle('verrouille', verr && piste >= 0);
  }
  const PINCEAU = $('lignes'); let geste = null;
  const sousPas = (e) => { const c = document.elementFromPoint(e.clientX, e.clientY); return c?.dataset?.t !== undefined && c.parentNode === PINCEAU ? [+c.dataset.t, 16 * page + +c.dataset.i] : null; };
  PINCEAU.onpointerdown = (e) => {
    const c = sousPas(e); if (!c || e.button) return;
    PINCEAU.setPointerCapture(e.pointerId);
    const [t, s] = c, on = lis(FL, s, t) & 1, ici = t === piste && s === pasSel;
    geste = null;
    if (!on && s >= long(t)) allonger(t, 16 * (page + 1)), dire(`${J.pistes[t]} fait maintenant ${16 * (page + 1)} pas.`);
    if (!on) mettrePas(t, s, 1), geste = { t, on: 1 }; else if (ici) mettrePas(t, s, 0), geste = { t, on: 0 };
    choisirPiste(t), choisirPas(s);
  };
  PINCEAU.onpointermove = (e) => {
    const c = geste && sousPas(e); if (!c || c[0] !== geste.t || c[1] === pasSel) return;
    if ((lis(FL, c[1], c[0]) & 1) !== geste.on) mettrePas(c[0], c[1], geste.on), choisirPas(c[1]);
  };
  PINCEAU.onpointerup = PINCEAU.onpointercancel = () => { geste = null; };
  PINCEAU.onkeydown = (e) => {
    if (e.target !== PINCEAU) return;
    const h = { ArrowRight: 1, ArrowLeft: 63 }[e.key], v = { ArrowDown: 1, ArrowUp: NT - 1 }[e.key];
    if (h) choisirPas((pasSel + h) % 64); else if (v) choisirPiste((piste + v) % NT);
    else if (e.key === 'Enter') mettrePas(piste, pasSel, !(lis(FL) & 1)), choisirPas(pasSel);
    else if (e.key === 'Delete' || e.key === 'Backspace') mettrePas(piste, pasSel, 0), choisirPas(pasSel); else return;
    e.preventDefault();
  };

  /* ---- les notes de la piste ---- */
  const gamS = () => GAMMES[G.gamme][1], rangsS = () => 2 * gamS().length + 1;
  const demiS = (d) => { const g = gamS(); return 12 * Math.floor(d / g.length) + g[d % g.length] + (G.ton > 6 ? G.ton - 12 : G.ton) + 12 * G.oct; };
  const rang = (n) => { let r = -1; for (let d = 0; d < rangsS(); d++) if (demiS(d) <= n) r = d; return r < 0 ? 0 : r; };     /* la note de la gamme juste en dessous */
  function voirNotes() {
    const syn = X.lab_engine() === 0, cle = `${G.gamme}/${G.ton}/${G.oct}/${racine()}`;
    $('partition').hidden = !(syn && vueNotes), $('vnotes').disabled = !syn, $('vnotes').setAttribute('aria-pressed', syn && vueNotes), $('vson').setAttribute('aria-pressed', !(syn && vueNotes));
    document.body.classList.toggle('notes-seules', syn && vueNotes); if (!syn || !vueNotes) return;
    if ($('gnotes').dataset.g !== cle) {
      $('gnotes').dataset.g = cle, $('gnotes').textContent = '', notes = Array.from({ length: 16 }, () => []);
      for (let d = rangsS() - 1; d >= 0; d--) {
        $('gnotes').append(el('span', { textContent: nomDe(demiS(d)) }));
        for (let i = 0; i < 16; i++) { const c = el('i', {}); c.dataset.i = i, c.dataset.d = d, notes[i][d] = c, $('gnotes').append(c); }
      }
    }
    for (let i = 0; i < 16; i++) {
      const s = 16 * page + i, f = lis(FL, s), n = lis(NO, s), r = f & 1 ? rang(n) : -1;
      notes[i].forEach((c, d) => { c.className = d === r ? 'on' + (f & 2 ? ' acc' : '') + (f & 4 ? ' gl' : '') + (demiS(d) !== n ? ' faux' : '') : d % gamS().length === 0 ? 'tonique' : i % 4 === 0 ? 'temps' : ''; c.title = d === r && demiS(d) !== n ? nomDe(n) + ', hors de la gamme affichée' : ''; if (joue && etat[12] === pat && etat[piste] === s) c.classList.add('joue'); });
      for (const [id, k] of [['nacc', 2], ['ngl', 4]]) { const b = $(id).children[i + 1]; b.setAttribute('aria-pressed', !!(f & 1 && f & k)), b.disabled = !(f & 1); }
    }
    $('sgamme').value = G.gamme, $('ston').value = G.ton, $('soct').value = G.oct;
    $('gnotes').setAttribute('aria-label', `Notes de ${J.pistes[piste]}, pas ${pasSel + 1} : ${lis(FL) & 1 ? nomDe(lis(NO)) : 'vide'}. Gauche et droite changent de pas, haut et bas changent la note, Suppr efface.`);
  }
  const poserNoteS = (s, d) => { ecris(FL, lis(FL, s) | 1, s), ecris(NO, demiS(d), s); if (s >= long()) allonger(piste, 16 * (page + 1)); edite(); };
  { let g = null; const Z = $('gnotes');
    const sous = (e) => { const c = document.elementFromPoint(e.clientX, e.clientY); return c?.dataset?.d !== undefined && c.parentNode === Z ? [16 * page + +c.dataset.i, +c.dataset.d] : null; };
    const la = ([s, d]) => lis(FL, s) & 1 && rang(lis(NO, s)) === d;
    Z.onpointerdown = (e) => { const c = sous(e); if (!c || e.button) return; Z.setPointerCapture(e.pointerId), g = la(c) ? 'efface' : 'pose'; if (g === 'efface') mettrePas(piste, c[0], 0); else poserNoteS(...c); choisirPas(c[0]); };
    Z.onpointermove = (e) => { const c = g && sous(e); if (!c || !!la(c) === (g === 'pose')) return; if (g === 'efface') mettrePas(piste, c[0], 0); else poserNoteS(...c); choisirPas(c[0]); };
    Z.onpointerup = Z.onpointercancel = () => { g = null; };
    Z.onkeydown = (e) => {
      const h = { ArrowRight: 1, ArrowLeft: 63 }[e.key], v = { ArrowUp: 1, ArrowDown: -1 }[e.key];
      if (h) choisirPas((pasSel + h) % 64);
      else if (v) poserNoteS(pasSel, lis(FL) & 1 ? Math.max(0, Math.min(rangsS() - 1, rang(lis(NO)) + v)) : 0), choisirPas(pasSel);
      else if (e.key === 'Delete' || e.key === 'Backspace') mettrePas(piste, pasSel, 0), choisirPas(pasSel); else return;
      e.preventDefault();
    }; }
  for (const [id, k, nom] of [['nacc', 2, 'Accent'], ['ngl', 4, 'Glissé']]) for (let i = 0; i < 16; i++) {
    const b = el('button', {}); b.setAttribute('aria-label', `${nom}, pas ${i + 1} de la page`);
    b.onclick = () => { const s = 16 * page + i; ecris(FL, lis(FL, s) ^ k, s), edite(), choisirPas(s); };
    $(id).append(b);
  }
  GAMMES.forEach(([n], i) => $('sgamme').add(new Option(n, i))), NOTES.forEach((n, i) => $('ston').add(new Option(n, i)));
  for (const [id, k] of [['sgamme', 'gamme'], ['ston', 'ton'], ['soct', 'oct']]) $(id).onchange = () => { G[k] = +$(id).value, garderVue(), voirNotes(); };
  const auHasard = (n) => {              /* n pas de la page ; les autres restent */
    const ici = Array.from({ length: 16 }, (_, i) => i), L = gamS().length;
    if (n < 16) ici.sort(() => Math.random() - .5);
    for (const i of ici.slice(0, n)) { const s = 16 * page + i, p = pasAcide(i, L); enlever(piste, s); if (p) ecris(FL, 1 + 2 * p[1] + 4 * p[2], s), ecris(NO, demiS(p[0]), s); }
    if (16 * page >= long()) allonger(piste, 16 * (page + 1));
    edite(), voirSeq();
  };
  $('sligne').onclick = () => auHasard(16), $('svarier').onclick = () => auHasard(3);

  /* ---- le detail d'un pas, la piste, le pattern ---- */
  const change = (k, v) => { ecris(k, v), edite(), voirSeq(); };
  $('pjoue').onclick = () => { mettrePas(piste, pasSel, !(lis(FL) & 1)), voirSeq(); };
  $('pacc').onclick = () => change(FL, lis(FL) ^ 2), $('pgl').onclick = () => change(FL, lis(FL) ^ 4);
  for (const [t, l] of CONDS) { const g = t ? el('optgroup', { label: t }) : $('pcond'); l.forEach(([v, n]) => g.append(new Option(n, v))); if (t) $('pcond').append(g); }
  for (const v of [1, 2, 3, 4, 5, 6, 7, 8, 12, 16, 24, 32, 48, 64, 96, 128]) $('pduree').add(new Option(v === 8 ? '1 pas' : v < 8 ? v + '/8 de pas' : v / 8 + ' pas', v));
  for (let v = 1; v <= 8; v++) $('proll').add(new Option(v === 1 ? '1 coup' : v + ' coups', v));
  for (const [id, k] of [['pnote', NO], ['pcond', CO], ['pduree', DU]]) $(id).onchange = () => change(k, +$(id).value);
  $('proll').onchange = () => change(RO, +$('proll').value === 1 ? 0 : +$('proll').value);
  $('pdec').oninput = () => change(DE, +$('pdec').value), $('pdec').ondblclick = () => change(DE, 0);
  $('verrouiller').onclick = () => { verr = !verr; if (verr) vueNotes = false; panneau(), voirSeq(); };
  $('vnotes').onclick = () => { vueNotes = true, voirSeq(); }, $('vson').onclick = () => { vueNotes = false, voirSeq(); };
  $('deverrouiller').onclick = () => { enleverVerrous(piste, pasSel), edite(), panneau(), voirSeq(); };
  const borne = (id, a, b, f) => { $(id).onchange = () => { const v = Math.min(b, Math.max(a, Math.round(+$(id).value) || a)); f(v), edite(), voirSeq(); }; };
  borne('tlong', 1, 64, (v) => allonger(piste, v));
  borne('plong', 1, 64, (v) => ordre('seq_pat_set', pat, 0, v)), borne('swing', 50, 75, (v) => ordre('seq_pat_set', pat, 1, v));
  ['1/8', '1/4', '1/2', '3/4', '1', '3/2', '2'].forEach((n, i) => $('tvit').add(new Option('× ' + n, i))), $('tvit').onchange = () => { ordre('seq_track_set', pat, piste, 1, +$('tvit').value), edite(), voirSeq(); };
  $('doubler').onclick = () => {
    const n = long(); let plein = false;
    if (n > 32) return dire('La piste a déjà plus de 32 pas : le double ne tiendrait pas dans 64.');
    for (let s = 0; s < n; s++) {
      enlever(piste, s + n);
      for (let k = 0; k < 6; k++) ecris(k, lis(k, s), s + n);
      for (let i = 0; i < NV; i++) { const v = X.seq_lock_get(pat, piste, s, i); if (v >= 0 && !ordre('seq_lock', pat, piste, s + n, i, v)) plein = true; }
    }
    allonger(piste, 2 * n), edite(), voirSeq(), dire(plein ? 'Piste doublée, mais la réserve de verrous est pleine : une partie n\'a pas été recopiée.' : `${J.pistes[piste]} fait maintenant ${2 * n} pas.`);
  };
  $('tvider').onclick = () => { for (let s = 0; s < 64; s++) if (lis(FL, s) || X.seq_locks(pat, piste, s)) enlever(piste, s); edite(), panneau(), voirSeq(); };
  for (let i = 0; i < 4; i++) { const b = el('button', { textContent: `${16 * i + 1}-${16 * i + 16}` }); b.onclick = () => { page = i, voirSeq(); }; $('pages').append(b); }
  const choisirPattern = (p) => { pat = p; if (!(joue && source === 2)) envoi('seq_select', p); if (verr) panneau(); voirSeq(); };
  for (let i = 0; i < 16; i++) { const b = el('button', { textContent: i + 1 }); b.setAttribute('aria-label', 'Pattern ' + (i + 1)), b.onclick = () => choisirPattern(i); $('patterns').append(b); }
  $('pcopier').onclick = () => { copiePat = pat, $('pcoller').disabled = false, $('pcoller').textContent = `COLLER LE ${pat + 1}`, dire(`Pattern ${pat + 1} copié. Choisis un autre pattern, puis colle.`); };
  $('pcoller').onclick = () => { if (copiePat === pat) return dire('Choisis d\'abord un autre pattern.'); ordre('seq_copy', copiePat, pat), edite(), panneau(), voirSeq(), dire(`Pattern ${copiePat + 1} collé dans le ${pat + 1}.`); };
  $('pvider').onclick = () => { ordre('seq_clear', pat), edite(), panneau(), voirSeq(), dire(`Pattern ${pat + 1} vidé. ANNULER le ramène.`); };
  $('sannuler').onclick = annulerSeq;
  const remplir = (on) => { envoi('seq_fill', on), $('fill').setAttribute('aria-pressed', !!on); };
  $('fill').onpointerdown = (e) => { $('fill').setPointerCapture(e.pointerId), remplir(1); }, $('fill').onpointerup = $('fill').onpointercancel = () => remplir(0);
  addEventListener('keydown', (e) => { if (piste >= 0 && e.code === 'KeyX' && !e.repeat && !saisie(e) && !e.ctrlKey && !e.metaKey && !e.altKey) remplir(1); });
  addEventListener('keyup', (e) => { if (e.code === 'KeyX' && piste >= 0) remplir(0); }), addEventListener('blur', () => { if (piste >= 0) remplir(0); });

  /* ---- le morceau ---- */
  const lireLignes = () => { const l = []; for (let i = 0; i < 64 && X.seq_song_get(i, 1); i++) l.push([0, 1, 2].map((k) => X.seq_song_get(i, k))); return l; };
  const ecrireLignes = (l) => { for (let i = 0; i < 64; i++) { const v = l[i] || [0, 0, 0]; if (v.some((x, k) => x !== X.seq_song_get(i, k))) ordre('seq_song_set', i, ...v); } edite(), voirSong(); };
  const duree = (l) => l.reduce((s, [p, r]) => s + r * X.seq_pat_get(p, 0) * 15 / X.seq_bpm_get(), 0);
  function voirSong() {
    const l = lireLignes(), z = $('lsong'), d = duree(l); z.textContent = '';
    ligne = Math.min(ligne, Math.max(0, l.length - 1));
    $('duree').textContent = l.length ? `${l.length} ligne${l.length > 1 ? 's' : ''}, ${Math.floor(d / 60)} min ${String(Math.round(d % 60)).padStart(2, '0')} s` : 'vide';
    l.forEach((v, i) => {
      const n = el('button', { textContent: i + 1, title: 'Partir de cette ligne' }), p = menu(Array.from({ length: 16 }, (_, k) => 'Pattern ' + (k + 1)), v[0], `Pattern de la ligne ${i + 1}`, (x) => { l[i][0] = x, ecrireLignes(l); });
      const r = el('input', { type: 'number', min: 1, max: 99, value: v[1] }), m = el('div', { className: 'mutes' }), plus = el('button', { textContent: '+', title: 'Dupliquer la ligne' }), x = el('button', { textContent: '×', title: 'Enlever la ligne' });
      n.setAttribute('aria-pressed', i === ligne), n.setAttribute('aria-label', `Partir de la ligne ${i + 1}`), n.onclick = () => { ligne = i; if (joue && source === 2) envoi('seq_play', 2, ligne); voirSong(); };
      r.setAttribute('aria-label', `Répétitions de la ligne ${i + 1}`), r.onchange = () => { l[i][1] = Math.min(99, Math.max(1, Math.round(+r.value) || 1)), ecrireLignes(l); };
      J.pistes.forEach((nom, t) => { const b = el('button', { textContent: nom }); b.setAttribute('aria-pressed', !(v[2] >> t & 1)), b.title = 'Allumé : la piste joue', b.onclick = () => { l[i][2] ^= 1 << t, ecrireLignes(l); }; m.append(b); });
      plus.setAttribute('aria-label', `Dupliquer la ligne ${i + 1}`), plus.onclick = () => { if (l.length > 63) return dire('Le morceau est plein : 64 lignes au maximum.'); l.splice(i + 1, 0, [...v]), ecrireLignes(l); };
      x.setAttribute('aria-label', `Enlever la ligne ${i + 1}`), x.onclick = () => { l.splice(i, 1), ecrireLignes(l); };
      const li = el('div', { className: 'ligne' }, n, p, el('label', {}, '×', r), m, plus, x); li.classList.toggle('joue', joue && etat[16] === 2 && etat[13] === i); z.append(li);
    });
  }
  $('sajouter').onclick = () => { const l = lireLignes(); if (l.length > 63) return dire('Le morceau est plein : 64 lignes au maximum.'); l.push([pat, 1, 0]), ecrireLignes(l); };

  /* ---- lecture ---- */
  const jouerSeq = () => {
    if (joue && source === 2 && !X.seq_song_get(ligne, 1)) joue = false, dire('Le morceau est vide : ajoute une ligne dans « Morceau ».');
    if (joue) envoi('seq_select', pat);
    envoi('seq_play', joue ? source : 0, ligne);
  };
  const boutonJouer = () => { $('jouer').textContent = joue ? 'STOP' : 'JOUER', $('jouer').setAttribute('aria-pressed', joue); };
  const choisirSource = (s) => { source = s, $('src1').setAttribute('aria-pressed', s === 1), $('src2').setAttribute('aria-pressed', s === 2); if (joue) jouerSeq(), boutonJouer(); };
  $('src1').onclick = () => choisirSource(1), $('src2').onclick = () => choisirSource(2);
  function etatSeq(e) {
    const a = etat; etat = e;
    if (piste < 0) return;
    if (a[16] && !e[16] && joue) joue = false, boutonJouer();        /* le morceau est fini */
    if (joue && source === 2 && a[12] !== e[12] && e[12] !== pat) return choisirPattern(e[12]), marquerLigne();
    if (a[12] !== e[12] || a[15] !== e[15] || a[16] !== e[16]) voirSeq();
    else for (let t = 0; t < NT; t++) if (a[t] !== e[t]) for (const s of [a[t], e[t]]) if (s >> 4 === page && s >= 0) voirCase(t, s & 15);
    if (a[piste] !== e[piste] && !$('partition').hidden) for (const s of [a[piste], e[piste]]) if (s >> 4 === page && s >= 0) notes[s & 15]?.forEach((c) => c.classList.toggle('joue', joue && s === e[piste] && e[12] === pat));
    if (a[13] !== e[13] || a[16] !== e[16]) marquerLigne();
    if (a.slice(16).join() !== e.slice(16).join() || a[13] !== e[13]) voirLive();
  }
  const marquerLigne = () => [...$('lsong').children].forEach((x, i) => x.classList.toggle('joue', joue && etat[16] === 2 && etat[13] === i));

  /* ---- fichiers ---- */
  const donner = (blob, nom) => { const a = el('a', { href: URL.createObjectURL(blob), download: nom }); a.click(), setTimeout(() => URL.revokeObjectURL(a.href), 60000); };
  $('enregistrer').onclick = () => { donner(new Blob([emballer()]), 'projet-sinetek.stk'), dire('Projet et samples enregistrés dans tes téléchargements.'); };
  $('ouvrir').onclick = () => $('fichier').click();
  $('fichier').onchange = async () => {
    const f = $('fichier').files[0]; $('fichier').value = ''; if (!f) return;
    fixer();
    const r = deballer(new Uint8Array(await f.arrayBuffer()));
    if (!r) return dire('Ce fichier n\'est pas un projet SINETEK, ou il est abîmé. Ton projet en cours n\'a pas changé.');
    pat = 0, fixer(), toutVoir(), dire(r === 2 ? 'Projet ouvert, avec ses samples à la place des tiens. ANNULER ramène ton projet, REMETTRE LES SAMPLES ramène ta banque.' : 'Projet ouvert. ANNULER ramène le précédent.');
  };
  $('demo').onclick = () => { fixer(), poserProjet(PROJET0), breakMaison(), fixer(), toutVoir(), dire('Morceau de départ remis. ANNULER ramène ton projet.'); };
  $('neuf').onclick = () => { fixer(); for (let i = 0; i < 16; i++) ordre('seq_clear', i); ecrireLignes([]), pat = 0, pasSel = page = 0, fixer(), toutVoir(), dire('Patterns et morceau vidés, les sons restent. ANNULER ramène tout.'); };
  let export_ = 0;
  $('wav').onclick = async () => {
    if (export_) { export_ = 0; return; }
    const s = lireLignes().length && source === 2 ? duree(lireLignes()) : 4 * X.seq_pat_get(pat, 0) * 15 / X.seq_bpm_get(), moi = export_ = Date.now(), nom = source === 2 ? 'morceau-sinetek.wav' : `pattern-${pat + 1}-sinetek.wav`;
    if (s > 900) { export_ = 0; return dire('Le morceau dépasse 15 minutes : raccourcis-le avant d\'exporter.'); }
    $('wav').textContent = 'ARRÊTER L\'EXPORT';
    try {
      const Y = (await WebAssembly.instantiate(octets, {})).instance.exports, p = projet(), total = Math.ceil((s + 1.5) * 44100 / 128), fin = Math.round(s * 44100 / 128), son = new Int16Array(total * 256);
      const k = banque(); new Uint8Array(Y.memory.buffer).set(k, Y.smp_buf()), Y.smp_load(k.length);
      Y.lab_init(1), new Uint8Array(Y.memory.buffer).set(p, Y.seq_buffer()), Y.seq_read(p.length), Y.seq_mute(muets), Y.seq_select(pat), Y.seq_play(source, 0);
      for (let i = 0; i < total; i++) {
        if (i === fin && source === 1) Y.seq_play(0, 0);
        const f = new Float32Array(Y.memory.buffer, Y.seq_render(128), 256);
        for (let k = 0; k < 128; k++) son[256 * i + 2 * k] = f[k] * 32000, son[256 * i + 2 * k + 1] = f[128 + k] * 32000;
        if (i % 400 === 0) { dire(`Export : ${Math.round(100 * i / total)} %`), await new Promise((r) => setTimeout(r)); if (export_ !== moi) return dire('Export arrêté.'); }
      }
      const t = new DataView(new ArrayBuffer(44)), mot = (o, x) => [...x].forEach((c, i) => t.setUint8(o + i, c.charCodeAt(0)));
      mot(0, 'RIFF'), t.setUint32(4, 36 + son.byteLength, true), mot(8, 'WAVEfmt '), t.setUint32(16, 16, true), t.setUint16(20, 1, true), t.setUint16(22, 2, true), t.setUint32(24, 44100, true), t.setUint32(28, 176400, true), t.setUint16(32, 4, true), t.setUint16(34, 16, true), mot(36, 'data'), t.setUint32(40, son.byteLength, true);
      const b = new Blob([t, son], { type: 'audio/wav' }); window.labo.wav = b, donner(b, nom), dire(`${nom} est dans tes téléchargements (${Math.round(s)} secondes).`);
    } catch (e) { dire('L\'export a échoué : ' + e.message); } finally { if (export_ === moi) export_ = 0; if (!export_) $('wav').textContent = 'EXPORTER EN WAV'; }
  };

  /* ---- passer du labo au sequenceur ---- */
  let pisteAvant = SYNTHE, sonLabo = 0;
  function mode(seq) {
    if (joue) { joue = false; if (piste >= 0) jouerSeq(); else transport(); boutonJouer(); }
    relacher(), fixer(), $('modelabo').setAttribute('aria-pressed', !seq), $('modeseq').setAttribute('aria-pressed', !!seq);
    if (!seq !== piste < 0) { if (seq) bpmLabo = +$('bpm').value; $('bpm').value = seq ? X.seq_bpm_get() : bpmLabo; }
    if (seq) sonLabo = piste < 0 ? cour : sonLabo; else if (piste >= 0) pisteAvant = piste;
    document.querySelectorAll('[data-seq]').forEach((n) => { n.hidden = !seq; }), document.querySelectorAll('[data-labo]').forEach((n) => { n.hidden = !!seq; });
    document.body.classList.toggle('seq', !!seq), document.body.classList.remove('notes-seules');
    ordre('lab_mode', +seq), G.mode = +seq, garderVue(), piste = seq ? -2 : piste;
    if (seq) choisirPiste(pisteAvant), voirSong();
    else { piste = -1, verr = false, document.body.classList.remove('verrouille'), ordre('lab_sel', -1), moteur = -1, choisir(sonLabo); }
  }
  $('modelabo').onclick = () => { if (live) vueLive(0); if (piste >= 0) mode(0); }, $('modeseq').onclick = () => { if (live) vueLive(0); if (piste < 0) mode(1); };
  X.seq_demo(); const PROJET0 = retenu = projet();
  { const g = localStorage.getItem('sinetek1-projet');
    if (g !== null && !poserProjet(de64(g))) { try { localStorage.setItem('sinetek1-projet-abime', g); } catch { /* tant pis */ } dire('Ton projet gardé était abîmé : je remets le morceau de départ.'), ecrireProjet(); }
    retenu = projet(); }
