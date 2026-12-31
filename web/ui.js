// SPDX-License-Identifier: MPL-2.0
// Deux copies du labo : une ici, qui garde les reglages, une dans le worklet, qui fait le son. Chaque ordre va aux deux.
(async () => {
  const $ = (id) => document.getElementById(id);
  const octets = Uint8Array.from(atob(WASM), (c) => c.charCodeAt(0));
  const X = (await WebAssembly.instantiate(octets, {})).instance.exports;
  X.lab_init(1);
  const lire = (p) => { const m = new Uint8Array(X.memory.buffer); let e = p; while (m[e]) e++; return new TextDecoder().decode(m.subarray(p, e)); };
  const J = JSON.parse(lire(X.lab_params_json()));
  const P = J.params, N = J.base.octets, ID = Object.fromEntries(P.map((p, i) => [p.id, i]));
  const PRESETS = Array.from({ length: X.lab_preset_count() }, (_, i) => ({ nom: lire(X.lab_preset_name(i)), fam: X.lab_preset_family(i) }));
  const COUL = ['var(--s1)', 'var(--s2)', 'var(--s3)', 'var(--s4)'], HEX = ['#ff5a30', '#f3bd2f', '#55c795', '#74a9ff'];

  /* ---- le son ---- */
  let ctx, noeud, gain, vu;
  let piste = -1, pat = 0, pasSel = 0, verr = false;       /* piste : -1 dans le labo, 0 a 11 dans le sequenceur ; verr : les potards verrouillent le pas choisi */
  const ordre = (f, ...a) => { const r = X[f](...a); if (noeud) noeud.port.postMessage({ f, a }); return r; };
  const copie = () => new Uint8Array(X.memory.buffer).slice(X.lab_patch(), X.lab_patch() + N);
  const charger = (son) => {
    if (!son || son.length > N) return false;
    new Uint8Array(X.memory.buffer).set(son, X.lab_buffer());
    if (!X.lab_patch_load(son.length)) return false;       /* un son d'avant les samples est plus court : le moteur le complete */
    if (noeud) noeud.port.postMessage({ son });
    return true;
  };
  async function activer() {
    if (ctx) return ctx.resume();
    try {
      ctx = new AudioContext({ sampleRate: 44100 });
      const w = ctx.audioWorklet ? await moteurAudio().catch(() => moteurSecours()) : await moteurSecours();
      gain = ctx.createGain(), vu = ctx.createAnalyser(), vu.fftSize = 2048;
      w.sortie.connect(vu).connect(gain).connect(ctx.destination);
      noeud = w, volume(), synchro();
      await ctx.resume();
      $('activer').hidden = true;
    } catch (e) { ctx?.close(), ctx = noeud = null; $('activer').textContent = 'Le son n\'a pas pu démarrer (' + e.message + '). Clique pour réessayer.'; }
  }
  /* le moteur qui demarre recoit tout : le son du labo, la melodie, le projet */
  function synchro() {
    X.lab_sel(-1); const son = copie(); X.lab_sel(piste);
    noeud.port.postMessage({ banque: banque() }), noeud.port.postMessage({ son }), envoyerMel(), noeud.port.postMessage({ projet: projet() });
    for (const [f, ...a] of [['lab_sel', piste], ['lab_mode', +(piste >= 0)], ['seq_select', pat], ['seq_mute', muets], ['live_filter', filtre]]) noeud.port.postMessage({ f, a });
    if (piste < 0) transport();
  }
  async function moteurAudio() {
    const code = $('worklet').textContent;      /* Chrome refuse le blob quand la page est ouverte depuis un fichier, pas l'adresse data: */
    try { await ctx.audioWorklet.addModule(URL.createObjectURL(new Blob([code], { type: 'text/javascript' }))); }
    catch { await ctx.audioWorklet.addModule('data:text/javascript;charset=utf-8,' + encodeURIComponent(code)); }
    const w = new AudioWorkletNode(ctx, 'labo', { numberOfInputs: 0, outputChannelCount: [2], processorOptions: { wasm: octets.buffer } });
    w.onprocessorerror = () => dire('Le moteur sonore s\'est arrêté. Recharge la page.');
    w.port.onmessage = ({ data }) => (data.seq ? etatSeq(data.seq) : pasJoue(data.pas));
    return { sortie: w, port: w.port };
  }
  /* certains apercus n'ont pas d'AudioWorklet : le son est alors calcule par la page, avec un peu plus de retard */
  async function moteurSecours() {
    const Y = (await WebAssembly.instantiate(octets, {})).instance.exports, w = ctx.createScriptProcessor(2048, 0, 2);
    Y.lab_init(1);
    w.onaudioprocess = ({ outputBuffer: o }) => {
      const g = o.getChannelData(0), d = o.getChannelData(1);
      for (let i = 0; i < g.length; i += 128) {
        const f = new Float32Array(Y.memory.buffer, Y.lab_render(128), 256);
        g.set(f.subarray(0, 128), i), d.set(f.subarray(128), i);
      }
      if (piste < 0) return pasJoue(Y.lab_step());
      const e = Array.from({ length: 22 }, (_, i) => (i < 16 ? Y.seq_now(i) : i < 17 ? Y.seq_mode() : Y.live_now(i - 17)));
      if (e.join() !== etat.join()) etatSeq(e);
    };
    return { sortie: w, port: { postMessage: ({ son, projet: q, banque: k, f, a }) => {
      if (k) return new Uint8Array(Y.memory.buffer).set(k, Y.smp_buf()), Y.smp_load(k.length);
      if (q) return new Uint8Array(Y.memory.buffer).set(q, Y.seq_buffer()), Y.seq_read(q.length);
      if (!son) return Y[f](...a);
      new Uint8Array(Y.memory.buffer).set(son, Y.lab_buffer()), Y.lab_patch_load(son.length);
    } } };
  }
  const volume = () => { if (gain) gain.gain.setTargetAtTime(($('vol').value / 100) ** 2, ctx.currentTime, .02); };
  let joue = false, rythme = 0;
  const transport = () => ordre('lab_play', +joue, Math.min(300, Math.max(40, +$('bpm').value || 175)), +$('ref').checked, rythme);

  /* ---- memoire du navigateur : sons modifies et avis ---- */
  let M = { sons: {}, avis: {}, mel: null };
  const b64 = (u) => { let s = ''; for (let i = 0; i < u.length; i += 8192) s += String.fromCharCode(...u.subarray(i, i + 8192)); return btoa(s); }, de64 = (s) => { try { return Uint8Array.from(atob(s), (c) => c.charCodeAt(0)); } catch { return null; } };
  const objet = (o) => (o && typeof o === 'object' && !Array.isArray(o) ? o : {});
  try { const m = objet(JSON.parse(localStorage.getItem('sinetek1') || '{}')); M = { sons: objet(m.sons), avis: objet(m.avis), mel: m.mel }; } catch { dire('Tes anciens réglages étaient illisibles : je repars des sons d\'usine.'); }
  let attente;
  const garder = () => { clearTimeout(attente); attente = setTimeout(sauver, 250); };
  const sauver = () => { clearTimeout(attente); try { localStorage.setItem('sinetek1', JSON.stringify(M)); } catch { dire('Le navigateur refuse de garder tes réglages. Copie tes avis avant de fermer.'); } };
  addEventListener('pagehide', sauver);
  function dire(t) { $('message').textContent = t; }

  /* ---- le son choisi ---- */
  let cour = 0, usine;
  const passe = [];
  const retenir = () => { if (piste >= 0) return; passe.push({ cour, son: copie() }); if (passe.length > 20) passe.shift(); $('retour').disabled = false; };
  const modifie = () => { if (piste >= 0) return edite(); const s = copie(); if (s.every((v, i) => v === usine[i])) delete M.sons[PRESETS[cour].nom]; else M.sons[PRESETS[cour].nom] = b64(s); garder(); };
  function choisir(i, son) {
    cour = i, ordre('lab_load', i), usine = copie();
    const garde = M.sons[PRESETS[i].nom], g = son || (garde === undefined ? null : de64(garde));
    if ((son || garde !== undefined) && !charger(g)) { dire('Le réglage gardé pour ce son était abîmé : je remets l\'original.'); delete M.sons[PRESETS[i].nom]; garder(); }
    if (son || piste >= 0) modifie();
    octaveBase(), dessiner();
  }
  const avis = () => objet(M.avis[PRESETS[cour]?.nom]);
  const melo = (i) => (i >= 37 && i < 41) || PRESETS[i].fam === 13;              /* les synthes */
  function liste() {
    const n = $('sons'); n.textContent = '';
    const cats = [['SYNTHÉS POUR MÉLODIES', (f, i) => melo(i)], ['NOUVEAUX', (f, i) => i >= 25 && !melo(i)], ['KICKS', (f, i) => i < 25 && f < 8], ['BASSES', (f, i) => i < 25 && f === 8], ['LEADS', (f, i) => i < 25 && f === 9], ['PERCUSSIONS', (f, i) => i < 25 && f === 10], ['CAISSES', (f, i) => i < 25 && f === 11]];
    for (const [t, ok] of cats) {
      const h = document.createElement('h2'); h.textContent = t; n.append(h);
      PRESETS.forEach((p, i) => {
        if (!ok(p.fam, i)) return;
        const b = document.createElement('button'), a = objet(M.avis[p.nom]);
        b.append(p.nom, Object.assign(document.createElement('span'), { textContent: a.v === 'oui' ? '✓' : a.v === 'non' ? '✗' : '' }));
        b.setAttribute('aria-pressed', i === cour);
        b.onclick = () => { dire(''), retenir(), choisir(i); if (piste < 0 && melo(i)) mettreRythme(4); $('sons').querySelector('[aria-pressed=true]')?.focus(); };
        n.append(b);
      });
    }
  }

  /* ---- potards ---- */
  const verrou = () => verr && piste >= 0, tenu = (i) => (verrou() ? X.seq_lock_get(pat, piste, pasSel, i) : -1);
  const lu = (i) => { const v = tenu(i); return v >= 0 ? v : X.lab_get(i); };
  const poser = (i, v) => {                /* change le son, ou pose un verrou sur le pas choisi */
    if (!verrou()) return ordre('lab_set', i, v), modifie(), voirOnde();
    if (ordre('seq_lock', pat, piste, pasSel, i, v)) edite(), voirSeq(); else dire('La réserve de 512 verrous de ce pattern est pleine. Rien n\'est perdu, mais ce verrou n\'est pas posé.');
  };
  const fmt = (i) => {
    const p = P[i], v = X.lab_value(i, lu(i)), k = i - J.base.s1, fixe = k >= 0 && k < 4 * J.base.parSinus && k % J.base.parSinus === 0 && lu(i + 2);
    if (i < J.base.s1) return String(lu(i));
    if (p.id === 'sample') return lire(X.smp_title(lu(i))) || 'absent';
    if (p.id === 'tranche') return String(lu(i) + 1);
    const u = fixe ? 'Hz' : p.unit;
    if (p.id === 'pan') return Math.abs(v) < .01 ? 'centre' : Math.round(Math.abs(v) * 100) + (v < 0 ? ' G' : ' D');
    if (u === 'Hz') return v >= 1000 ? (v / 1000).toFixed(1) + ' kHz' : v.toFixed(v < 10 ? 2 : 0) + ' Hz';
    if (u === 'ms') return v >= 1000 ? (v / 1000).toFixed(1) + ' s' : v.toFixed(v < 10 ? 1 : 0) + ' ms';
    if (u === 'x') return '×' + +v.toFixed(2);
    if (u === 'dt' || u === 'dB') return (v > 0 ? '+' : '') + v.toFixed(u === 'dt' && p.max === 48 ? 0 : 1) + ' ' + u;
    return String(lu(i));
  };
  const arc = (a) => { const t = (-225 + 270 * a) * Math.PI / 180; return [50 + 38 * Math.cos(t), 50 + 38 * Math.sin(t)]; };
  const trace = (a) => { const [x, y] = arc(a), [x0, y0] = arc(0); return `M${x0} ${y0}A38 38 0 ${a > 2 / 3 ? 1 : 0} 1 ${x} ${y}`; };
  let rafraichir = [];
  function potard(i, couleur) {
    const d = document.createElement('div'), p = P[i];
    d.className = 'potard', d.tabIndex = 0;
    d.setAttribute('role', 'slider'), d.setAttribute('aria-label', p.label), d.setAttribute('aria-valuemin', 0), d.setAttribute('aria-valuemax', p.max);
    d.innerHTML = `<svg viewBox="0 0 100 100" fill="none" stroke-width="9" stroke-linecap="round"><path stroke="var(--trait)" d="${trace(1)}"/><path stroke="${couleur}"/><line stroke="var(--texte)" stroke-width="6"/></svg><b></b><span></span>`;
    const [, val, tr] = d.querySelectorAll('path,line'), txt = d.querySelector('span');
    d.querySelector('b').textContent = p.label;
    const voir = () => {
      const v = lu(i), a = v / p.max, [x, y] = arc(a);
      val.setAttribute('d', a ? trace(a) : ''), tr.setAttribute('x1', 50 + (x - 50) * .35), tr.setAttribute('y1', 50 + (y - 50) * .35), tr.setAttribute('x2', 50 + (x - 50) * .7), tr.setAttribute('y2', 50 + (y - 50) * .7);
      txt.textContent = fmt(i), d.setAttribute('aria-valuenow', v), d.setAttribute('aria-valuetext', fmt(i)), d.classList.toggle('verrou', tenu(i) >= 0);
    };
    const mettre = (v) => { v = Math.max(0, Math.min(p.max, Math.round(v))); if (v !== lu(i)) poser(i, v), voir(); };
    let y0, v0;
    d.onpointerdown = (e) => { if (e.button) return; d.setPointerCapture(e.pointerId), y0 = e.clientY, v0 = lu(i); };
    d.onpointermove = (e) => { if (y0 !== undefined) mettre(v0 + (y0 - e.clientY) * (e.shiftKey ? .15 : .7) * Math.max(.35, p.max / 127)); };
    d.onpointerup = d.onpointercancel = () => { y0 = undefined; };
    d.addEventListener('wheel', (e) => { e.preventDefault(), mettre(lu(i) - Math.sign(e.deltaY) * (e.shiftKey || p.max < 60 ? 1 : 3)); }, { passive: false });
    d.ondblclick = () => { if (tenu(i) >= 0) poser(i, -1), voir(); else if (!verrou()) mettre(usine[4 + 16 + 2 + i]); };
    d.onkeydown = (e) => {
      const s = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1, PageUp: 10, PageDown: -10 }[e.key];
      if (s) mettre(lu(i) + s); else if (e.key === 'Home') mettre(0); else if (e.key === 'End') mettre(p.max); else return;
      e.preventDefault();
    };
    rafraichir.push(voir), voir();
    return d;
  }
  const menu = (noms, v, titre, f) => {
    const s = document.createElement('select'); s.setAttribute('aria-label', titre);
    noms.forEach((n, k) => s.add(new Option(n, k))), s.value = v, s.onchange = () => f(+s.value);
    return s;
  };
  function reglage(i, couleur) {
    const p = P[i];
    if (!p.choix && i !== J.base.cablage) return potard(i, couleur);
    const l = document.createElement('label'); l.className = 'choix';
    l.append(p.label, menu(p.choix || J.cablages.map((_, k) => String(k + 1)), lu(i), p.label, (v) => { poser(i, v), rafraichir.forEach((f) => f()); }));
    return l;
  }
  /* les onglets du moteur en cours */
  const SINUS = [['S1', 'S2', 'S3', 'S4'], ['CORPS', 'MOD', 'SUB'], ['CORPS', 'MOD'], ['CORPS 1', 'CORPS 2', 'MOD'], ['SAMPLE', 'ANNEAU']];
  const plage = (a, b) => { const r = []; for (let i = ID[a]; i <= ID[b]; i++) r.push(i); return r; };
  function onglets() {
    const e = X.lab_engine(), t = SINUS[e].map((n, k) => ({ n, c: COUL[k], ids: [...Array.from({ length: J.base.parSinus }, (_, j) => J.base.s1 + k * J.base.parSinus + j), ID[`s${k + 1}_onde`]] }));
    if (e === 0) t.push({ n: 'CÂBLAGE', ids: [ID.cablage, ID.sale] });
    if (e === 1) t.push({ n: 'KICK', ids: [...plage('accord', 'passe_bas'), ID.sale, ID.queue, ID.gonfle] });
    if (e === 4) {                         /* S1 : volume, enveloppe, repli ; S2 : le sinus en anneau. Le reste n'agit pas sur un sample */
      t[0].n = 'ENVELOPPE', t[0].ids = t[0].ids.filter((_, j) => ![0, 2, 9].includes(j)), t[1].ids = t[1].ids.filter((_, j) => j !== 7);
      t.unshift({ n: 'SAMPLE', c: COUL[0], ids: [...plage('sample', 'lecture'), ID.accord, ID.chute1, ID.temps1] });
    } else if (e > 1) t.push({ n: 'FRAPPE', ids: [ID.accord, ID.chute1, ID.temps1, ID.bruit, ID.bruit_dec, ID.bruit_freq, ID.sale] });
    t.push({ n: 'LFO', ids: plage('lfo1_vitesse', 'mod_declin') }, { n: 'CONNEXIONS' }, { n: 'FILTRE', ids: [...plage('coupure', 'glide'), ID.echo, ...plage('filtre', 'reverb'), ...(e ? [] : [ID.mod_declin, ID.accord])] });
    return t;
  }
  let onglet = 0, moteur = -1;
  function panneau() {
    const t = onglets(), z = $('onglets'), r = $('reglages');
    if (onglet >= t.length) onglet = 0;
    z.textContent = r.textContent = '', rafraichir = [];
    $('macros').textContent = '';
    for (let i = 0; i < 4; i++) $('macros').append(potard(i, 'var(--feu)'));
    t.forEach((o, k) => {
      const b = document.createElement('button'); b.textContent = o.n, b.setAttribute('role', 'tab'), b.setAttribute('aria-selected', k === onglet), b.tabIndex = k === onglet ? 0 : -1;
      b.onclick = () => { onglet = k, panneau(), $('onglets').children[k].focus(); };
      b.onkeydown = (ev) => { const s = { ArrowRight: 1, ArrowLeft: -1 }[ev.key]; if (s) onglet = (k + s + t.length) % t.length, panneau(), $('onglets').children[onglet].focus(); };
      z.append(b);
    });
    const o = t[onglet];
    if (o.ids) { for (const i of o.ids) if (P[i].eng >> X.lab_engine() & 1) r.append(reglage(i, o.c || 'var(--texte)')); return; }
    for (let i = 0; i < 6; i++) {
      const c = [0, 1, 2].map((f) => X.lab_conn_get(i, f)), q = tenu(P.length + i), l = document.createElement('div'), a = document.createElement('input'), v = document.createElement('output');
      if (q >= 0) c[2] = q - 100;
      const relier = () => { if (verrou()) poser(P.length + i, c[2] + 100); else ordre('lab_conn', i, ...c), modifie(); v.textContent = c[2]; };
      l.className = 'lien', a.type = 'range', a.min = -100, a.max = 100, a.value = c[2], a.setAttribute('aria-label', `Quantité ${i + 1}`), v.textContent = c[2];
      a.oninput = () => { c[2] = +a.value, relier(); };
      a.ondblclick = () => { a.value = c[2] = 0, relier(); };
      l.append(menu(J.sources, c[0], `Source ${i + 1}`, (x) => { c[0] = x, relier(); }), menu(J.destinations, c[1], `Destination ${i + 1}`, (x) => { c[1] = x, relier(); }), a, v);
      if (verrou()) l.querySelectorAll('select').forEach((s) => { s.disabled = true; });
      r.append(l);
    }
  }
  const nomActuel = () => X.lab_engine() === 4 ? lire(X.smp_title(X.lab_get(ID.sample))) || 'SAMPLE ABSENT' : lire(X.lab_patch() + 4).trim() || PRESETS[cour]?.nom || 'SON';
  function dessiner() {
    if (X.lab_engine() !== moteur) moteur = X.lab_engine(), onglet = 0;
    const n = nomActuel(), a = avis();
    $('nom').textContent = cour < 0 || n === PRESETS[cour].nom ? n : `${n}, depuis ${PRESETS[cour].nom}`;
    $('famille').textContent = `${J.familles[X.lab_family()]}, moteur ${J.moteurs[X.lab_engine()]}`;
    $('refl').hidden = piste >= 0 || X.lab_engine() === 1;
    $('oui').setAttribute('aria-pressed', a.v === 'oui'), $('non').setAttribute('aria-pressed', a.v === 'non');
    $('note').value = typeof a.t === 'string' ? a.t : '';
    $('retour').disabled = piste >= 0 ? !hist.length : !passe.length;
    liste(), panneau();
  }

  /* ---- ecran : le cablage en haut, l'onde en bas ---- */
  const CABLES = { 1: [2, 0, 0, 0, 5, 0], 2: [2, 0, 0, 0, 1, 0], 3: [4, 4, 0, 0, 3, 0], 4: [2, 0, 0, 0, 1, 0] }, onde = new Float32Array(2048);
  function ecran() {
    requestAnimationFrame(ecran);
    const c = $('ecran'), k = devicePixelRatio || 1, w = c.clientWidth, h = c.clientHeight;
    if (c.width !== Math.round(w * k) || c.height !== Math.round(h * k)) c.width = Math.round(w * k), c.height = Math.round(h * k);
    const g = c.getContext('2d'); g.setTransform(k, 0, 0, k, 0, 0), g.clearRect(0, 0, w, h);
    const e = X.lab_engine(), cab = e ? CABLES[e] : J.cablages[X.lab_get(J.base.cablage)], noms = SINUS[e], n = noms.length, y = h * .3, x = (i) => w * (n - i - .5) / n;
    g.font = '600 14px Bahnschrift, sans-serif', g.textAlign = 'center', g.textBaseline = 'middle';
    for (let i = 0; i < n; i++) for (let j = 0; j < n; j++) if (cab[i] >> j & 1) {
      const a = x(j), b = x(i), s = j > i ? -1 : 1, cy = y + s * (18 + 12 * Math.abs(i - j));
      g.strokeStyle = g.fillStyle = HEX[j], g.lineWidth = 2.5, g.beginPath(), g.moveTo(a, y + s * 15), g.quadraticCurveTo((a + b) / 2, cy + s * 14, b - Math.sign(b - a) * 4, y + s * 17), g.stroke();
      g.beginPath(), g.moveTo(b - Math.sign(b - a) * 2, y + s * 15), g.lineTo(b - Math.sign(b - a) * 14, y + s * 17), g.lineTo(b - Math.sign(b - a) * 6, y + s * 26), g.fill();
    }
    for (let i = 0; i < n; i++) {
      const son = cab[5] || cab[4] >> i & 1, l = g.measureText(noms[i]).width / 2 + 12;
      g.fillStyle = son ? HEX[i] : '#0b0a09', g.strokeStyle = HEX[i], g.lineWidth = 2, g.beginPath(), g.roundRect(x(i) - l, y - 14, 2 * l, 28, 5), g.fill(), g.stroke();
      g.fillStyle = son ? '#131210' : HEX[i], g.fillText(noms[i], x(i), y + 1);
      if (cab[5] && !(i & 1)) g.fillStyle = '#efe9dd', g.fillText('×', (x(i) + x(i + 1)) / 2, y);
    }
    g.strokeStyle = '#efe9dd', g.lineWidth = 1.5, g.beginPath();
    const m = h * .74, a = h * .22;
    if (vu) {
      vu.getFloatTimeDomainData(onde);
      let d = 0; while (d < 1024 && !(onde[d] < 0 && onde[d + 1] >= 0)) d++;
      if (d === 1024) d = 0;
      for (let i = 0; i < 1024; i++) g[i ? 'lineTo' : 'moveTo'](i * w / 1023, m - onde[d + i] * a);
    } else g.moveTo(0, m), g.lineTo(w, m);
    g.stroke();
  }

  /* ---- clavier ---- */
  const TOUCHES = ['KeyA', 'KeyW', 'KeyS', 'KeyE', 'KeyD', 'KeyF', 'KeyT', 'KeyG', 'KeyY', 'KeyH', 'KeyU', 'KeyJ', 'KeyK', 'KeyO', 'KeyL', 'KeyP'], AZERTY = 'QZSEDFTGYHUJKOLP';
  let oct = 3; const bas = new Map();
  function octaveBase() { oct = [4, 2, 4, 4, 4][X.lab_engine()]; if (X.lab_family() === 8) oct = 2; octave(0); }
  const octave = (d) => { relacher(), oct = Math.max(0, Math.min(8, oct + d)), $('octave').textContent = 'octave ' + oct; };
  const relacher = () => { bas.clear(), ordre('lab_off'), document.querySelectorAll('#clavier .on').forEach((t) => t.classList.remove('on')); };
  const appuyer = (cle, n) => { activer(), bas.set(cle, n), ordre('lab_note', 12 * (oct + 1) + n, 110), $('clavier').children[n]?.classList.add('on'); };
  const lever = (cle) => {
    if (!bas.has(cle)) return;
    const n = bas.get(cle), derniere = [...bas.keys()].pop() === cle; bas.delete(cle);
    if (![...bas.values()].includes(n)) $('clavier').children[n]?.classList.remove('on');
    if (!bas.size) ordre('lab_off'); else if (derniere && X.lab_engine() === 0) ordre('lab_note', 12 * (oct + 1) + [...bas.values()].pop(), 110);
  };
  { const NOIR = [1, 3, 6, 8, 10]; let b = 0;
    for (let n = 0; n < 24; n++) {
      const t = document.createElement('button'), no = NOIR.includes(n % 12);
      t.className = no ? 'no' : 'bl', t.tabIndex = -1, t.textContent = AZERTY[n] || '', t.setAttribute('aria-label', 'Note ' + (n + 1));
      t.style.width = (no ? 4.4 : 100 / 14) + '%', t.style.left = (no ? b * 100 / 14 - 2.2 : b * 100 / 14) + '%';
      if (!no) b++;
      $('clavier').append(t);
    }
    const sous = (e) => { const t = document.elementFromPoint(e.clientX, e.clientY); return t?.parentNode === $('clavier') ? [...$('clavier').children].indexOf(t) : -1; };
    $('clavier').onpointerdown = (e) => { const n = sous(e); if (n >= 0) $('clavier').setPointerCapture(e.pointerId), appuyer('p' + e.pointerId, n); };
    $('clavier').onpointermove = (e) => { const c = 'p' + e.pointerId, n = sous(e); if (bas.has(c) && n >= 0 && n !== bas.get(c)) { $('clavier').children[bas.get(c)].classList.remove('on'), appuyer(c, n); } };
    $('clavier').onpointerup = $('clavier').onpointercancel = (e) => lever('p' + e.pointerId); }
  const saisie = (e) => /^(INPUT|TEXTAREA|SELECT)$/.test(e.target.tagName) && e.target.type !== 'range' && e.target.type !== 'checkbox';
  addEventListener('keydown', (e) => {
    if (saisie(e) || e.ctrlKey || e.metaKey || e.altKey) return;
    if (e.code === 'Space' && !/^BUTTON$|^INPUT$/.test(e.target.tagName)) return e.preventDefault(), e.repeat || $('jouer').click();
    const n = TOUCHES.indexOf(e.code);
    if (n >= 0 && !e.repeat) appuyer(e.code, n);
  });
  addEventListener('keyup', (e) => lever(e.code));
  addEventListener('blur', relacher);

  /* ---- boutons ---- */
  $('activer').onclick = activer;
  $('jouer').onclick = async () => { await activer(); joue = !joue; if (piste >= 0) jouerSeq(), voirSeq(), marquerLigne(); else transport(); boutonJouer(); };
  $('bpm').onchange = () => { $('bpm').value = Math.min(300, Math.max(40, Math.round(+$('bpm').value) || 175)); if (piste >= 0) ordre('seq_bpm', +$('bpm').value), edite(), voirSong(); else transport(); };
  $('ref').onchange = transport, $('vol').oninput = volume;
  const mettreRythme = (i) => { rythme = i, transport(), $('rythmes').querySelectorAll('button').forEach((o, k) => o.setAttribute('aria-pressed', k === i)); };
  for (let i = 0; i < 5; i++) {
    const b = document.createElement('button'); b.textContent = i < 4 ? i + 1 : 'MÉLODIE', b.setAttribute('aria-pressed', !i), b.setAttribute('aria-label', i < 4 ? 'Rythme ' + (i + 1) : 'Mélodie');
    b.onclick = () => mettreRythme(i);
    $('rythmes').append(b);
  }
  $('hasard').onclick = () => { retenir(), ordre('lab_random', Math.random() * 2 ** 31 | 0), modifie(), dessiner(); };
  $('retour').onclick = () => { if (piste >= 0) return annulerSeq(); const p = passe.pop(); if (p) choisir(p.cour, p.son); };
  $('origine').onclick = () => { if (piste >= 0) return cour < 0 ? dire('Ce son n\'a pas de version d\'usine : ANNULER revient en arrière.') : (ordre('lab_load', cour), edite(), dessiner()); retenir(), delete M.sons[PRESETS[cour].nom], garder(), choisir(cour), dire('Son d\'origine remis.'); };
  $('bas').onclick = () => octave(-1), $('haut').onclick = () => octave(1);
  const juger = (v) => { const a = avis(); M.avis[PRESETS[cour].nom] = { ...a, v: a.v === v ? '' : v }, garder(), $('oui').setAttribute('aria-pressed', avis().v === 'oui'), $('non').setAttribute('aria-pressed', avis().v === 'non'), liste(); };
  $('oui').onclick = () => juger('oui'), $('non').onclick = () => juger('non');
  $('note').oninput = () => { M.avis[PRESETS[cour].nom] = { ...avis(), t: $('note').value }, garder(); };
  function texte() {
    const ici = cour, son = copie(), l = ['Mes avis sur les sons SINETEK'];
    PRESETS.forEach((p, i) => {
      const a = objet(M.avis[p.nom]); let s = M.sons[p.nom] && de64(M.sons[p.nom]);
      if (s && s.length < N) new Uint8Array(X.memory.buffer).set(s, X.lab_buffer()), s = X.lab_patch_load(s.length) ? copie() : null;
      if (!a.v && !a.t && !s) return;
      l.push('', `${p.nom} : ${a.v === 'oui' ? 'ÇA TAPE' : a.v === 'non' ? 'À REVOIR' : 'pas d\'avis'}${a.t ? ', ' + a.t : ''}`);
      if (!s || s.length !== N) return;
      X.lab_load(i); const u = copie(), d = P.map((q, k) => (u[22 + k] === s[22 + k] ? '' : `${q.id} ${u[22 + k]}>${s[22 + k]}`)).filter(Boolean);
      l.push('  modifié : ' + (d.length > 25 ? d.length + ' réglages' : d.join(', ') || 'connexions'), '  code : ' + b64(s));
    });
    X.lab_load(ici); new Uint8Array(X.memory.buffer).set(son, X.lab_buffer()), X.lab_patch_load(N);
    if (M.mel) l.push('', 'Ma mélodie : ' + melTexte());
    return l.length > 1 ? l.join('\n') : '';
  }
  $('copier').onclick = async () => {
    const t = texte();
    if (!t) return dire('Tu n\'as encore rien noté : donne ton avis sur au moins un son.');
    try { await navigator.clipboard.writeText(t); $('texte').hidden = true, dire('Avis copiés. Colle-les dans la conversation avec Claude.'); }
    catch { $('texte').hidden = false, $('texte').value = t, $('texte').select(), dire('Copie ce texte avec Ctrl+C, puis colle-le dans la conversation.'); }
  };

  /* ---- melodie : des degres de la gamme, pour que changer de gamme garde le dessin ---- */
  const GAMMES = [['Mineure', [0, 2, 3, 5, 7, 8, 10]], ['Phrygienne', [0, 1, 3, 5, 7, 8, 10]], ['Orientale', [0, 1, 4, 5, 7, 8, 10]], ['Blues', [0, 3, 5, 6, 7, 10]], ['Mineure harmonique', [0, 2, 3, 5, 7, 8, 11]]];
  const NOTES = ['SOL', 'SOL#', 'LA', 'LA#', 'SI', 'DO', 'DO#', 'RÉ', 'RÉ#', 'MI', 'FA', 'FA#'];
  const DEPART = { gamme: 1, ton: 0, oct: 0, pas: [[0, 1, 0], null, [0, 0, 0], [7, 0, 1], null, [0, 1, 0], [2, 0, 1], [0, 0, 0], null, [0, 0, 0], [1, 1, 0], [4, 0, 1], null, [0, 0, 0], [7, 1, 0], [6, 0, 1]] };
  const entier = (v, a, b) => Number.isInteger(v) && v >= a && v <= b;
  const melValide = (m) => m && typeof m === 'object' && entier(m.gamme, 0, GAMMES.length - 1) && entier(m.ton, 0, 11) && entier(m.oct, -1, 1) && Array.isArray(m.pas) && m.pas.length === 16
    && m.pas.every((p) => p === null || (Array.isArray(p) && p.length === 3 && entier(p[0], 0, 14) && entier(p[1], 0, 1) && entier(p[2], 0, 1)));
  if (M.mel && !melValide(M.mel)) M.mel = null, dire('Ta mélodie gardée était abîmée : je remets celle de départ.');
  let mel = JSON.parse(JSON.stringify(M.mel || DEPART)), curseur = 0, colJoue = -1, cellules = [];
  const passeMel = [], gam = () => GAMMES[mel.gamme][1], rangs = () => 2 * gam().length + 1;
  const demi = (d) => { const g = gam(); return 12 * Math.floor(d / g.length) + g[d % g.length] + (mel.ton > 6 ? mel.ton - 12 : mel.ton) + 12 * mel.oct; };
  const nomNote = (d) => NOTES[((demi(d) % 12) + 12) % 12];
  const envoyerMel = () => mel.pas.forEach((p, i) => ordre('lab_mel', i, p ? demi(p[0]) : 0, p ? 1 + 2 * p[1] + 4 * p[2] : 0));
  const melTexte = () => `${GAMMES[mel.gamme][0]}, tonique ${NOTES[mel.ton]}, octave ${mel.oct} : ` + mel.pas.map((p) => (p ? (p[2] ? '~' : '') + nomNote(p[0]) + (p[0] >= gam().length ? "'".repeat(Math.floor(p[0] / gam().length)) : '') + (p[1] ? '!' : '') : '.')).join(' ') + ' (! accent, ~ glissé)';
  const retenirMel = () => { passeMel.push(JSON.stringify(mel)); if (passeMel.length > 20) passeMel.shift(); $('annuler').disabled = false; };
  const melChange = () => { mel.pas.forEach((p) => { if (p) p[0] = Math.min(p[0], rangs() - 1); }); M.mel = mel, garder(), envoyerMel(), voirMel(); if (rythme !== 4) mettreRythme(4); };
  function batirGrille() {
    const g = $('grille'); g.textContent = '', cellules = Array.from({ length: 16 }, () => []);
    for (let d = rangs() - 1; d >= 0; d--) {
      g.append(Object.assign(document.createElement('span'), { textContent: nomNote(d) }));
      for (let i = 0; i < 16; i++) { const c = document.createElement('i'); c.dataset.i = i, c.dataset.d = d, cellules[i][d] = c, g.append(c); }
    }
  }
  function voirMel() {
    if (cellules[0]?.length !== rangs() || $('grille').dataset.g !== `${mel.gamme}/${mel.ton}`) batirGrille(), $('grille').dataset.g = `${mel.gamme}/${mel.ton}`;
    mel.pas.forEach((p, i) => {
      cellules[i].forEach((c, d) => { const on = p && p[0] === d; c.className = (on ? 'on' + (p[1] ? ' acc' : '') + (p[2] ? ' gl' : '') : d % gam().length === 0 ? 'tonique' : i % 4 === 0 ? 'temps' : '') + (i === colJoue ? ' joue' : ''); });
      for (const [id, k] of [['accents', 1], ['glisses', 2]]) { const b = $(id).children[i + 1]; b.setAttribute('aria-pressed', !!(p && p[k])), b.disabled = !p; }
    });
    const p = mel.pas[curseur];
    $('grille').setAttribute('aria-label', `Grille de la mélodie, pas ${curseur + 1} sur 16 : ${p ? nomNote(p[0]) : 'vide'}. Gauche et droite changent de pas, haut et bas changent la note, Suppr efface.`);
    $('gamme').value = mel.gamme, $('ton').value = mel.ton, $('octmel').value = mel.oct, $('annuler').disabled = !passeMel.length;
  }
  function pasJoue(p) {
    if (p === colJoue) return;
    cellules[colJoue]?.forEach((c) => c.classList.remove('joue'));
    colJoue = p, cellules[p]?.forEach((c) => c.classList.add('joue'));
  }
  const poserNote = (i, d) => { const p = mel.pas[i]; mel.pas[i] = [d, p ? p[1] : 0, p ? p[2] : 0], curseur = i; };
  { let geste = null;
    const sous = (e) => { const c = document.elementFromPoint(e.clientX, e.clientY); return c?.dataset?.d !== undefined && c.parentNode === $('grille') ? [+c.dataset.i, +c.dataset.d] : null; };
    $('grille').onpointerdown = (e) => {
      const c = sous(e); if (!c || e.button) return;
      $('grille').setPointerCapture(e.pointerId), retenirMel();
      geste = mel.pas[c[0]] && mel.pas[c[0]][0] === c[1] ? 'efface' : 'pose';
      if (geste === 'efface') mel.pas[c[0]] = null, curseur = c[0]; else poserNote(...c);
      melChange();
    };
    $('grille').onpointermove = (e) => {
      const c = geste && sous(e); if (!c) return;
      const p = mel.pas[c[0]];
      if (geste === 'efface' ? p && p[0] === c[1] : !p || p[0] !== c[1]) { if (geste === 'efface') mel.pas[c[0]] = null; else poserNote(...c); melChange(); }
    };
    $('grille').onpointerup = $('grille').onpointercancel = () => { geste = null; }; }
  $('grille').onkeydown = (e) => {
    const p = mel.pas[curseur], v = { ArrowUp: 1, ArrowDown: -1 }[e.key], h = { ArrowRight: 1, ArrowLeft: 15 }[e.key];
    if (h) curseur = (curseur + h) % 16, voirMel();
    else if (v) retenirMel(), poserNote(curseur, p ? Math.max(0, Math.min(rangs() - 1, p[0] + v)) : 0), melChange();
    else if (e.key === 'Delete' || e.key === 'Backspace') { if (p) retenirMel(), mel.pas[curseur] = null, melChange(); } else return;
    e.preventDefault();
  };
  for (const [id, k, nom] of [['accents', 1, 'Accent'], ['glisses', 2, 'Glissé']]) for (let i = 0; i < 16; i++) {
    const b = document.createElement('button'); b.setAttribute('aria-label', `${nom}, pas ${i + 1}`);
    b.onclick = () => { if (mel.pas[i]) retenirMel(), mel.pas[i][k] ^= 1, melChange(); };
    $(id).append(b);
  }
  GAMMES.forEach(([n], i) => $('gamme').add(new Option(n, i))), NOTES.forEach((n, i) => $('ton').add(new Option(n, i)));
  for (const [id, k] of [['gamme', 'gamme'], ['ton', 'ton'], ['octmel', 'oct']]) $(id).onchange = () => { retenirMel(), mel[k] = +$(id).value, melChange(); };
  const de = (n) => Math.floor(Math.random() * n), chance = (x) => Math.random() < x;
  const pasAcide = (i, L = gam().length) => {                /* beaucoup de tonique, des sauts d'octave, des accents, des glisses */
    const r = Math.random();
    return i && chance(.2) ? null : [i === 0 || r < .42 ? 0 : r < .58 ? L : r < .64 ? L + 1 + de(2) : 1 + de(L - 1), +chance(.32), +(i > 0 && chance(.32))];
  };
  $('acide').onclick = () => {
    retenirMel();
    do mel.pas = mel.pas.map((_, i) => pasAcide(i)); while (mel.pas.filter((p) => p && p[1]).length < 3 || mel.pas.filter((p, i) => p && p[2] && mel.pas[i - 1]).length < 3);
    melChange();
  };
  $('varier').onclick = () => { retenirMel(); for (let k = 0; k < 3; k++) { const i = 1 + de(15); mel.pas[i] = pasAcide(i); } melChange(); };
  $('vider').onclick = () => { retenirMel(), mel.pas = Array(16).fill(null), melChange(); };
  $('annuler').onclick = () => { const m = passeMel.pop(); if (m) mel = JSON.parse(m), melChange(); };
  envoyerMel(), voirMel();

/*@SEQ@*/
  window.labo = { projet, etat: () => etat, vue: () => ({ pat, piste, pasSel, page, joue, verr }), mel: () => mel, X, P, niveau: () => { if (!vu) return 0; vu.getFloatTimeDomainData(onde); return Math.sqrt(onde.reduce((s, v) => s + v * v, 0) / onde.length); }, copie, texte };
  choisir(0), ecran();
  { const m = G.mode; if (m) mode(1); if (m === 2) vueLive(1); }
})();
