  /* SPDX-License-Identifier: MPL-2.0 */
  /* ---- les samples et le projet vers la FM-1 : insere dans ui.js, apres smp.js. Par Web MIDI, le protocole de fichiers de fm1-base (docs/COMPANION.md) ---- */
  const U32 = (v) => [v & 255, v >>> 8 & 255, v >>> 16 & 255, v >>> 24 & 255], L32 = (b, o) => (b[o] | b[o + 1] << 8 | b[o + 2] << 16 | b[o + 3] << 24) >>> 0;
  function crc32(d) { let c = -1; for (const b of d) { c ^= b; for (let k = 0; k < 8; k++) c = c & 1 ? c >>> 1 ^ 0xEDB88320 : c >>> 1; } return ~c >>> 0; }
  function trame(cmd, corps) {                             /* des octets de 8 bits dans un message MIDI, 7 par 7 */
    const o = [0xF0]; let a = 0, n = 0, s = 0; for (const b of corps) s += b;
    for (const b of [0, 0x59, cmd, corps.length & 255, corps.length >> 8, 0, ...corps, ~s & 255]) { a |= b << n, n += 8; while (n >= 7) o.push(a & 127), a >>= 7, n -= 7; }
    if (n) o.push(a & 127);
    return o.push(0xF7), o;
  }
  function detrame(m) {
    const u = []; let a = 0, n = 0, s = 0;
    for (let i = 1; i < m.length - 1; i++) { a |= m[i] << n, n += 7; if (n >= 8) u.push(a & 255), a >>= 8, n -= 8; }
    const l = u[3] | u[4] << 8 | u[5] << 16; if (u[0] || u[1] !== 0x59 || u.length !== 7 + l) return null;
    for (let i = 0; i < l; i++) s += u[6 + i];
    return (~s & 255) === u[6 + l] ? { cmd: u[2], c: u.slice(6, 6 + l) } : null;
  }
  function lien(entree, sortie) {                          /* une question, une reponse ; reposee si elle se perd */
    let attend = null;
    const oreille = (e) => { const r = e.data[0] === 0xF0 && detrame(e.data); if (r && attend) attend(r); };
    entree.addEventListener('midimessage', oreille);
    return {
      fermer: () => entree.removeEventListener('midimessage', oreille),
      async demande(cmd, corps, ms, bonne = () => true, essais = 3) {
        const q = trame(cmd, corps);
        for (let k = 0; k < essais; k++) {
          const r = await new Promise((ok) => {
            const t = setTimeout(() => { attend = null, ok(null); }, ms);
            attend = (x) => { if (x.cmd === cmd && bonne(x.c)) clearTimeout(t), attend = null, ok(x.c); };
            try { sortie.send(q); } catch { clearTimeout(t), attend = null, ok(null); }
          });
          if (r) return r;
        }
        throw new Error('La FM-1 ne répond plus. Vérifie le câble, puis recommence l\'envoi.');
      },
      fichier(i, op, corps, ms = 2000, bonne) { return this.demande(0x61, [op, i, 0, ...corps], ms, (c) => c[0] === op && c.length >= 4 && c[2] === i && (!bonne || bonne(c))); },
    };
  }
  async function trouverFm1() {
    if (!navigator.requestMIDIAccess) throw new Error('Ce navigateur ne sait pas parler à la FM-1. Ouvre la page dans Chrome ou Edge.');
    let a; try { a = await navigator.requestMIDIAccess({ sysex: true }); } catch { throw new Error('Le navigateur bloque l\'accès MIDI. Autorise-le pour cette page, puis recommence.'); }
    const nu = (s) => (s || '').replace(/\s+\d+$/, ''), sorties = [...a.outputs.values()].filter((p) => p.state !== 'disconnected'); let autre = false;
    for (const e of a.inputs.values()) {                   /* aucun autre appareil ne recoit de message */
      if (e.state === 'disconnected' || !/sinetek|fm-?1/i.test(e.name || '') || /bluetooth/i.test(e.name)) continue;
      const s = sorties.find((o) => o.name === e.name) || sorties.find((o) => nu(o.name) === nu(e.name)); if (!s) continue;
      let l; try { await e.open(), await s.open(), l = lien(e, s); } catch { continue; }
      try { const c = await l.demande(0x60, [], 400, (x) => x.length > 13, 2), t = String.fromCharCode(...c.slice(13)).split('\0'); if (t[1] === 'SINETEK' && c[1] & 2) return l; autre = true; } catch { autre = true; }
      l.fermer();
    }
    throw new Error(autre ? 'Cette FM-1 ne répond pas comme SINETEK : installe d\'abord le firmware, ou ferme les autres logiciels qui l\'utilisent.' : 'Aucune FM-1 trouvée. Branche-la en USB, allume-la, puis recommence.');
  }
  let envoiFm1 = null;                                     /* l'envoi en cours : { stop } */
  const etatFm1 = (c, quoi) => { if (c[1]) throw new Error(c[1] === 1 ? 'La FM-1 joue : appuie sur PLAY pour l\'arrêter, puis recommence.' : `La FM-1 a refusé ${quoi} (code ${c[1]}). Recommence l'envoi.`); return c; };
  /* un fichier entier : 0 les samples, 1 le projet ; commence : appele quand l'ancien contenu disparait */
  async function pousser(l, i, b, quoi, moi, commence = () => {}) {
    const n = b.length, crc = crc32(b), pareil = (s) => !s[1] && L32(s, 4) === n && L32(s, 8) === crc, f = await l.fichier(i, 0, []);
    if (f[1] === 2) throw new Error('Le firmware de cette FM-1 est trop ancien pour recevoir un projet : mets-le à jour.');
    if (n > L32(etatFm1(f, 'la demande'), 12)) throw new Error(`${quoi[0].toUpperCase() + quoi.slice(1)} : trop gros pour cette FM-1.`);
    if (!i && pareil(await l.fichier(0, 2, [], 5000))) return false;           /* le projet, lui, part toujours : il a pu changer sur la machine */
    let at = L32(etatFm1(await l.fichier(i, 3, [...U32(n), ...U32(crc)], 3000), quoi), 4); commence();
    while (at < n) {
      if (moi.stop) throw new Error('Envoi arrêté.');
      const m = b.subarray(at, at + 512), ici = at, c = await l.fichier(i, 4, [...U32(at), ...m], 3000, (x) => x.length >= 8 && (x[1] || L32(x, 4) === ici + m.length));
      if (c[1] === 1) { dire('La FM-1 joue : appuie sur PLAY pour l\'arrêter, l\'envoi reprendra.'), await new Promise((r) => setTimeout(r, 500)); continue; }
      if (c[1] !== 7 || L32(c, 4) >= at) etatFm1(c, quoi);
      at = L32(c, 4), dire(`Envoi à la FM-1, ${quoi} : ${Math.round(at / n * 100)} %`);
    }
    const fin = await l.fichier(i, 5, [], 8000);
    if (fin[1] && !pareil(await l.fichier(i, 2, [], 5000))) etatFm1(fin, quoi);                    /* pareil : seule la reponse s'etait perdue */
    return true;
  }
  async function envoyerFm1(bouton, tout) {
    fixer();
    const b = banque(), p = projet(), moi = envoiFm1 = { stop: false }, titre = bouton.textContent, autre = $(tout ? 'sfm1' : 'pfm1'); let l = null, efface = false, neuf = false;
    if (b.length < 5 && !tout) return envoiFm1 = null, dire('Il n\'y a aucun sample à envoyer.');
    if (X.smp_room() < 0) return envoiFm1 = null, dire(`Il y a ${secondes(-X.smp_room())} de samples en trop pour la FM-1 : supprime-en un, puis recommence.`);
    bouton.textContent = 'ARRÊTER L\'ENVOI', autre.disabled = true, dire('Je cherche la FM-1...');
    try {
      l = await trouverFm1();
      if (b.length > 4) neuf = await pousser(l, 0, b, 'les samples', moi, () => { efface = true; });
      efface = false;
      if (tout) await pousser(l, 1, p, 'le projet', moi), dire('Tout est sur la FM-1. Appuie sur SAVE, sur la machine, pour garder ce projet.');
      else dire(neuf ? 'Samples envoyés. Sur la FM-1, choisis-les avec le potard PRESETS, après les sons d\'usine.' : 'La FM-1 a déjà ces samples.');
    } catch (e) { dire(e.message + (efface ? ' En attendant, la FM-1 joue ses samples maison.' : tout && l ? ' Le projet ouvert sur la FM-1 n\'a pas changé.' : '')); }
    finally { if (l) l.fermer(); envoiFm1 = null, bouton.textContent = titre, autre.disabled = false; }
  }
  for (const [id, tout] of [['sfm1', false], ['pfm1', true]]) $(id).onclick = () => { if (envoiFm1) envoiFm1.stop = true; else envoyerFm1($(id), tout); };
