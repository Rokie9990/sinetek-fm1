  /* SPDX-License-Identifier: MPL-2.0 */
  /* ---- le live : insere dans ui.js, apres smp.js. etat[17..21] : drop, pas restants, mutes, stutter, mutes demandes ---- */
  let live = false, calage = 1, montee = true, filtre = 64, longDrop = 0, cartes = [];
  const STUT = ['1/8', '1/16', '1/32', '1/64'], TOUCHES_STUT = ['KeyC', 'KeyV', 'KeyB', 'KeyN'], TOUCHES_MUTE = ['Digit1', 'Digit2', 'Digit3', 'Digit4', 'Digit5', 'Digit6', 'Digit7', 'Digit8', 'Digit9', 'Digit0', 'Minus', 'Equal'];
  function vueLive(on) {
    if (live && !on) lacher();
    live = !!on, vueNotes = !on; if (on) verr = false;
    document.body.classList.toggle('live', live), $('live').hidden = !live;
    $('modelive').setAttribute('aria-pressed', live), $('modeseq').setAttribute('aria-pressed', piste >= 0 && !live);
    G.mode = live ? 2 : piste >= 0 ? 1 : 0, garderVue(); if (piste >= 0) panneau(), voirSeq();
  }
  const couper = (t) => { muets ^= 1 << t, envoi('live_mute', muets, joue ? calage : 0), voirSeq(); };
  const dropper = (n) => {
    if (!joue) return dire('Lance d\'abord la lecture : le drop part à la mesure suivante.');
    const annule = etat[17] === 2 || (etat[17] === 1 && longDrop === n); longDrop = annule ? 0 : n;
    envoi('live_drop', annule ? 0 : n, +montee), dire('');
  };
  let tenuStut = 0;
  const begayer = (d) => { tenuStut = d, envoi('live_stutter', d), [...$('lstut').children].forEach((b, i) => b.setAttribute('aria-pressed', i + 1 === d)); };
  const lacher = () => { if (tenuStut) begayer(0); };
  const filtrer = (v) => { filtre = Math.abs(v - 64) < 3 ? 64 : v, envoi('live_filter', filtre), $('lfiltre').value = filtre; $('lfiltreval').textContent = filtre === 64 ? 'neutre' : filtre < 64 ? `aigus coupés, ${Math.round((64 - filtre) / .64)} %` : `graves coupés, ${Math.round((filtre - 64) / .63)} %`; };

  J.pistes.forEach((nom, t) => {
    const n = el('button', { className: 'lnom', textContent: nom, title: 'Montrer ses réglages' }), p = el('button', { className: 'lpad' }), s = el('input', { type: 'range', min: 0, max: 127, title: 'Combien le kick creuse cette piste. Double-clic : zéro' }), c = el('button', { className: 'lcut', textContent: 'DROP', title: 'Allumé : le drop coupe cette piste' });
    n.onclick = () => choisirPiste(t), p.onclick = () => couper(t);
    s.setAttribute('aria-label', 'Sidechain ' + nom), s.disabled = t < 2, s.oninput = () => { ordre('seq_side', t, +s.value), edite(); }, s.ondblclick = () => { ordre('seq_side', t, 0), edite(), voirLive(); };
    c.setAttribute('aria-label', 'Le drop coupe ' + nom), c.onclick = () => { ordre('seq_cut', X.seq_cut_get() ^ 1 << t), edite(), voirLive(); };
    cartes.push({ n, p, s, c }), $('lpistes').append(el('div', { className: 'lcarte' }, n, p, el('label', {}, el('span', { textContent: t < 2 ? 'commande' : 'sidechain' }), s), c));
  });
  for (const n of [1, 2, 4, 8]) { const b = el('button', { textContent: n }); b.setAttribute('aria-label', `Drop de ${n} mesure${n > 1 ? 's' : ''}`), b.onclick = () => dropper(n), $('ldrops').append(b); }
  STUT.forEach((nom, i) => {
    const b = el('button', { textContent: nom, title: 'Tiens le bouton, ou la touche ' + TOUCHES_STUT[i].slice(3) }); b.setAttribute('aria-pressed', false);
    b.onpointerdown = (e) => { if (e.button) return; b.setPointerCapture(e.pointerId), begayer(i + 1); }, b.onpointerup = b.onpointercancel = lacher; $('lstut').append(b);
  });
  $('lmontee').onclick = () => { montee = !montee, voirLive(); };
  $('lcalage').onclick = () => { calage ^= 1, voirLive(); };
  $('lrien').onclick = () => { muets = 0, envoi('live_mute', 0, joue ? calage : 0), voirSeq(); };
  $('lfiltre').oninput = () => filtrer(+$('lfiltre').value), $('lfiltre').ondblclick = () => filtrer(64);
  $('modelive').onclick = () => { if (piste < 0) mode(1); if (!live) vueLive(1); };
  addEventListener('keydown', (e) => {
    if (!live || saisie(e) || e.repeat || e.ctrlKey || e.metaKey || e.altKey) return;
    const s = TOUCHES_STUT.indexOf(e.code), m = TOUCHES_MUTE.indexOf(e.code);
    if (s >= 0) begayer(s + 1); else if (m >= 0) couper(m); else return;
    e.preventDefault();
  });
  addEventListener('keyup', (e) => { if (TOUCHES_STUT.indexOf(e.code) + 1 === tenuStut) lacher(); }), addEventListener('blur', lacher);

  function voirLive() {
    if (!live) return;
    const vrai = joue && etat[19] !== undefined ? etat[19] : muets, song = joue && etat[16] === 2 ? X.seq_song_get(etat[13], 2) : 0, d = joue ? etat[17] : 0, reste = etat[18], coupe = X.seq_cut_get();
    cartes.forEach(({ n, p, s, c }, t) => {
      const mu = vrai >> t & 1, veut = muets >> t & 1, sous = d === 2 && coupe >> t & 1;
      n.setAttribute('aria-pressed', t === piste), s.value = X.seq_side_get(t), c.setAttribute('aria-pressed', !!(coupe >> t & 1));
      p.className = 'lpad' + (mu ? ' muet' : '') + (mu !== veut ? ' attend' : '') + (sous || song >> t & 1 ? ' sous' : '');
      p.textContent = mu !== veut ? (veut ? 'COUPE À LA MESURE' : 'REVIENT À LA MESURE') : mu ? 'COUPÉ' : song >> t & 1 ? 'COUPÉ PAR LE MORCEAU' : sous ? 'DROP' : 'JOUE';
      p.setAttribute('aria-label', `${J.pistes[t]} : ${p.textContent}. Touche ${t + 1 < 10 ? t + 1 : ['0', 'moins', 'égal'][t - 9]}`);
    });
    [...$('ldrops').children].forEach((b, i) => { b.className = d && [1, 2, 4, 8][i] === longDrop ? (d === 1 ? 'attend' : 'actif') : ''; });
    $('letat').textContent = d === 1 ? `part dans ${reste} pas` : d === 2 ? (reste > 16 ? `retour dans ${Math.ceil(reste / 16)} mesures` : `retour dans ${reste} pas`) : '';
    $('lmontee').setAttribute('aria-pressed', montee), $('lcalage').setAttribute('aria-pressed', !!calage), $('lcalage').textContent = calage ? 'À LA MESURE' : 'TOUT DE SUITE';
  }