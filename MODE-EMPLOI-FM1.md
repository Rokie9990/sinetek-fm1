# SINETEK sur la FM-1 : mode d'emploi

SINETEK a été essayé avec succès sur une vraie FM-1 récente (nouvelle puce). Les FM-1 plus anciennes n'ont pas été essayées. **Avant de l'installer, fais une sauvegarde complète de la machine et vérifie que ton chargeur de secours marche.**

## L'essayer

1. Ouvre https://joakimeriksson.github.io/fm1-emu/ dans Chrome.
2. Clique sur **Open .fwsc…** et choisis `sinetek-site.fwsc`, la version légère faite pour l'émulateur. L'autre, `sinetek.fwsc`, est pour la vraie machine : dans l'émulateur, elle joue au ralenti.
3. Mets **Clock** sur 160 MHz, puis clique sur **Start**.
4. Clique sur **PLAY**, un vrai appui, pas un effleurement.

Avec ton projet ou tes samples, passe plutôt par l'émulateur de ton PC (voir plus bas) : celui du site ne les reçoit pas.

## Le démarrage

L'animation joue trois secondes. N'importe quel bouton ou touche la passe. Pour la changer : remplace `fm1/demarrage.gif` et refabrique le firmware.

Une FM-1 neuve démarre sur un **projet vide**. Le morceau NUIT MENTALE (2 minutes, 172 BPM) est rangé derrière `SEL` + `SEQ`, deux fois ; `SEL` + `PLAY` le joue en entier. Le charger remplace le projet ouvert : fais `SAVE` avant, et pas après si tu veux garder ta sauvegarde.

## Les bases

**Tiens un bouton** (`EDIT`, `FX`, `ARP`…) : l'écran dit à quoi il sert.

| Geste | Effet |
|---|---|
| `PLAY` | lance et arrête le pattern |
| `SEL` + `PLAY` | joue le song |
| potard `SELECT` | change de piste |
| `SEL` + touche blanche 1 à 12 | va à la piste |
| `SEL` + touche blanche 13 à 16 | pas 1-16, 17-32, 33-48, 49-64 |
| `OCT-` / `OCT+` | page de pas précédente / suivante |
| potard `PRESETS` | change le son de la piste : kicks, synthés, leads, basses, caisses, percussions, puis les samples |
| `SEL` + `REC`, ou noire 5 | **annule** le dernier changement (pas, pattern ou son), jusqu'à 4 fois |
| `SEL` + `ARP` | refait ce qui vient d'être annulé |
| `HOME` tenu + touche blanche | va à un pattern, sans quitter la page |
| `GLO` tenu + touche blanche | coupe ou remet une piste, sans quitter la page |
| `SAVE` | sauve le projet, à l'arrêt |
| `SEL` + `SAVE`, deux fois | relit la dernière sauvegarde |
| `SEL` + `GLO`, deux fois | nouveau projet vide (ta sauvegarde reste jusqu'au prochain `SAVE`) |
| `SEL` + `SEQ`, deux fois | charge le morceau NUIT MENTALE ; recommence pour l'ancienne démo hardtek |

L'annulation ne couvre pas le tempo, les niveaux, le sidechain ni le song.

## Les patterns

`SEQ` affiche les 16 patterns, un par touche blanche. Pour voir et changer les pas d'un pattern : choisis-le, puis `HOME`.

- **Appuyer sur une touche** : choisit ce pattern. Pendant la lecture, il part à la fin de celui qui joue.
- **Rappuyer sur le pattern choisi** : l'enlève. Tu passes sur un pattern vide, `PLAY` continue sans rien jouer. Le pattern enlevé n'est pas effacé.
- **Rappuyer sur un pattern qui attend son tour** : annule le changement.
- `REC` deux fois : vide le pattern choisi.
- `SEL` + touche blanche : copie le pattern choisi sur cette touche.

## Les pas
Les 16 touches blanches sont les 16 pas.

- **Appui court** : pose ou enlève un pas.
- **Plus de 16 pas** : `OCT+` montre les pas 17 à 32, puis 33 à 48 et 49 à 64 ; `OCT-` revient. Touche une blanche sur une de ces pages : la piste s'allonge jusque-là et recopie ce qu'elle jouait. Les autres pistes continuent de se répéter (petits points gris). Avec `ARP` allumé, `OCT` change l'octave du clavier.
- Pour raccourcir : `GLO`, longueur du pattern (`K3`), puis page PISTE, longueur de la piste (`K1`).
- **Tenir un pas et tourner un potard K1 à K4** : verrouille ce réglage sur ce pas. La valeur passe en orange.
- **Tenir un pas**, puis :
  - `ALGORITHM` : note ; `OCT-` / `OCT+` : une octave ;
  - `PRESETS` : condition (%, 1 fois sur 4, premier tour, FILL…) ;
  - `SELECT` : roulement ;
  - touches noires : 1 accent, 2 glissé, 3-4 durée, 5-6 décalage, 7 enlève les verrous.

## Le son

| Bouton | Pages (appuie encore pour la suivante) |
|---|---|
| `EDIT` | MACROS, **ONDE**, SINUS 1 à 4, feedback, fréquence fixe, câblage, puis les pages du kick ou du sample |
| `ENV` | l'enveloppe du sinus affiché, puis les autres |
| `LFO` | LFO 1, LFO 2, CONNEXIONS (ce que les LFO font bouger) |
| `FX` | filtre et distorsion, puis volume, pan, niveau, sidechain, puis ESPACE (écho, réverb, largeur), puis LARSEN (et le type de filtre) |
| `GLO` | tempo et swing, longueur et vitesse de la piste, pistes coupées par le drop |

- Potard `ALGORITHM` : câblage des quatre sinus.
- `SEL` + `EDIT` : un son au hasard. `SEL` + `REC` : retrouve l'ancien.

### Changer l'onde

`EDIT` deux fois ouvre la page **ONDE**. Chaque potard choisit une onde : sinus, triangle, scie ou carré.

- **Sur un kick** : K1 change le CORPS, K2 le MOD, qui tord l'attaque. Le SUB reste un sinus, pour garder un grave propre.
- **Pour de la mental** : pars de MENTAL SCIE, MENTAL CARRE ou TOC TRIANGLE.
- Une onde se verrouille aussi sur un seul pas, comme les autres réglages.

### Les kicks gras

Dix kicks longs et lourds, à la fin des kicks du potard `PRESETS` : GROS GRAS, ENCLUME, SOUS SOL, GRAS SCIE, PAVE, PILON, GROGNE, BULLDOZER, PLI GRAS, MAMMOUTH.
Trop long pour ta basse : `EDIT`, page CORPS, baisse LONGUEUR (`K2`). Plus sale : page DISTORSIONS.
Dernière page de `EDIT` sur un kick, **QUEUE** : `K1` fait remonter la note grave entre les coups, `K2` (GONFLE) règle le temps qu'elle met. Le coup suivant l'écrase.
Quatre kicks de plus : KICK GONFLE, KICK GLISSANT, KICK ACCORDE, KICK SOMBRE.

### Le larsen

Sur n'importe quelle piste : `FX` quatre fois ouvre la page **LARSEN**.

- `K1` LARSEN : sa force. Il démarre tout seul tant que la note est tenue.
- `K2` TON : l'harmonique qui siffle. 0, 25, 51, 76, 102 et 127 tombent pile dessus.
- `K3` FILTRE : passe-bas, bande, passe-haut ou voyelle. COUPURE, page FILTRE, fait le « ou-o-a-é-i ».
- **Pour le faire sauter** comme devant un ampli : tiens un pas, tourne `K2`. Chaque pas peut avoir son TON.
- Tout prêts, avec les leads du potard `PRESETS` : LARSEN MENTAL, LARSEN CRI, GRINCEMENT, BOURDON LARSEN, MUR LARGE. Percussion : TOM QUI TOMBE.

### L'espace

`FX` trois fois : ÉCHO, RÉVERB (sombre, elle s'efface sous le kick) et LARGEUR. Le grave reste au centre.
L'émulateur calcule sur un seul cœur : si le son se coupe, enlève du larsen ou des pistes. La page `GLO` montre la CHARGE.
Sur la vraie machine, si le calcul déborde, SINETEK coupe la largeur, puis la réverb, et les remet ensuite. `GLO` affiche alors « 2 COEURS, ALLEGE ».

### Les subs dub

Six subs à la fin des basses du potard `PRESETS` : SUB DUB, SUB ROND, SUB STEPPER, SUB TUBE, WOBBLE DUB, SUB GLISSE. Ils se creusent à chaque kick.
Vitesse du WOBBLE DUB : `LFO`, page LFO 1, CALÉ (`K2`).

### Les synthés

Sept sons sont faits pour les mélodies : SUPER SCIE, PLUCK CARRE, NAPPE DOUCE, LEAD TRIANGLE, ORGUE RAVE, LEAD MENTAL, CLOCHE DOUCE. Dans un projet vide, STAB et LEAD en ont déjà un.

- `EDIT`, page ONDE : la couleur. Pages SINUS : hauteur, désaccord (FIN) et niveau de chacun.
- `ENV` : attaque et longueur. `FX` : filtre, puis **ECHO**, calé sur le tempo.
- `SEL` + `EDIT` sur un de ces sons : un autre synthé au hasard, toujours accordé.
- Chaque piste joue une note à la fois. Pour un accord, règle les hauteurs des quatre sinus.

## Jouer des notes

`ARP` transforme le clavier en vrai clavier, et le remet en pas.

### Enregistrer une mélodie

1. Choisis la piste, puis appuie sur `REC`. Le clavier passe tout seul en notes.
2. Joue. L'enregistrement part à ta première note et garde ton rythme et la durée de chaque note.
3. `PLAY` : la prise s'arrête et tu l'entends en boucle. `REC` l'arrête sans la jouer.

- La prise **remplace la piste** dans ce pattern. `SEL` + `REC` ramène ce qu'il y avait avant.
- Quatre mesures au plus (64 pas). La piste prend toute seule la longueur qu'il faut.
- **Pendant la lecture**, c'est pareil sur ACID, BASSE, STAB et LEAD, calé sur la mesure. Sur les huit premières pistes, tes notes s'ajoutent.
- Un pas porte une seule note : deux notes à moins d'un pas l'une de l'autre sont un peu écartées.
Une prise MIDI marche aussi : canal 1 = piste 1, jusqu'au canal 12.

## Ton projet et tes samples

Tout ce que tu fais dans la page passe sur la FM-1 : patterns, sons, verrous, morceau, tempo et samples.
La FM-1 garde 32 samples, 15,8 secondes en tout. La page te dit la place qui reste ; une ancienne banque plus longue s'y ouvre encore, mais il faut enlever un sample avant de l'envoyer.

**Sur la vraie machine** :

1. Ouvre la page dans Chrome ou Edge, importe tes sons.
2. Branche la FM-1 en USB et arrête la lecture.
3. Clique sur **ENVOYER TOUT À LA FM-1**, en bas du séquenceur, et autorise l'accès MIDI.
4. Sur la FM-1, appuie sur `SAVE` pour garder le projet.

Le bouton **ENVOYER LES SAMPLES**, dans la partie Samples, n'envoie que les samples.

**Dans l'émulateur, sur ce PC** :

1. Dans la page, clique sur **ENREGISTRER LE PROJET**.
2. Dépose le fichier `projet-sinetek.stk` sur `ESSAYER-FM1.cmd`. Tout est envoyé et sauvé, puis la fenêtre s'ouvre.

Un nouveau dépôt remplace le projet sauvé dans la FM-1 émulée. Sa mémoire d'avant reste dans `out\fm1\ma-fm1-avant.bin`.

Pour changer de sample sur la FM-1 : va sur une piste, tourne `PRESETS` au-delà des percussions, tes samples arrivent avec leur nom.
`EDIT` donne leurs réglages : début, fin, sens, lecture une fois, tenue ou en boucle, découpe en 2 à 32 tranches. La hauteur est le réglage ACCORD, page CABLAGE.

Bon à savoir :

- L'envoi **remplace** tous les samples de la FM-1, y compris le break maison s'il n'est plus dans la page.
- Le projet reçu remplace celui qui est ouvert sur la FM-1. Ce que tu n'avais pas sauvé est perdu ; ta dernière sauvegarde reste, elle, jusqu'au prochain `SAVE`. `SEL` + `SAVE` deux fois la ramène.
- Les mutes, le filtre DJ et le volume général de la page ne partent pas avec le projet.
- L'envoi va de la page vers la FM-1, pas dans l'autre sens.
- Si le câble ou le courant lâche pendant l'envoi, la FM-1 revient à ses samples maison. Ton projet n'est pas touché ; recommence l'envoi.

## Le live

`HOME` bascule entre la grille et la page LIVE.

- Blanches 1 à 12 : coupe ou remet une piste, tout de suite (noire 4 : à la mesure).
- Blanches 13 à 16 : drop de 1, 2, 4 ou 8 mesures.
- `K1` : filtre DJ.

Les touches noires marchent partout, sauf quand un pas est tenu ou que le clavier joue des notes :

| Noire | Effet |
|---|---|
| 1 (tenue) | FILL |
| 2 | montée avant la fin du drop, oui ou non |
| 3 | annule le drop |
| 4 | mutes tout de suite (au départ), ou à la mesure |
| 5 | annule le dernier changement |
| 6 | coupe ou remet la piste choisie ; elle rejoue dès son prochain pas |
| 7 | pattern rempli suivant |
| 8 à 11 (tenue) | stutter 1/8, 1/16, 1/32, 1/64 |

## Le song

Appuie deux fois sur `SEQ`.

- `K1` ligne, `K2` pattern, `K3` nombre de fois (FIN arrête le morceau), blanches 1 à 12 : pistes coupées.

## Ce qui manque encore

- Le retour d'un projet de la FM-1 vers la page web.
- La synchro par horloge MIDI.
- L'essai sur une FM-1 plus ancienne.
