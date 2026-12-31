# SINETEK

**Un firmware libre et gratuit pour la M-VAVE FM-1, pensé pour la tekno, la tribe, la mental et le hardcore.**

*English summary below.*

![L'écran de SINETEK](images/ecran.png)

> **Il tourne sur une vraie FM-1.** SINETEK a été essayé avec succès sur une FM-1 récente (nouvelle puce, `0xB36014`). Les FM-1 plus anciennes n'ont pas été essayées.
> La version du 31 décembre 2026, celle de ce dépôt, n'a tourné que dans l'émulateur pour l'instant. Une version très proche, du même jour, tourne sur la vraie machine.
> Tu l'installes à tes risques. Fais d'abord une sauvegarde complète de ta FM-1 et installe un chargeur de secours comme
> [m-bootloader](https://github.com/tidelands/m-bootloader).

## Ce qu'il y a dedans

- **12 pistes** : deux kicks, caisses, charleys, percussion, samples, acid, basse, stab et lead.
- **16 patterns** de 64 pas au plus, avec roulements, conditions, décalages, et un réglage différent possible sur chaque pas.
- **78 sons d'usine**, dont 28 kicks et 17 basses, à base de quatre sinus en FM. Chaque sinus peut devenir triangle, scie ou carré.
- **Du larsen** sur toutes les pistes, avec quatre filtres (dont un « voyelle »), une réverb sombre et un réglage de largeur.
- **Une prise en direct** : appuie sur `REC` et joue, ton rythme et la durée des notes sont gardés.
- **Du live** : mutes, drops avec montée, stutter, filtre DJ, sidechain sur le kick.
- **Tes samples** : 32 au plus, 15,8 secondes en tout, envoyés par USB depuis une page web.
- **Un mode song** et un morceau de démonstration.

Écoute : [dix kicks gras](sons/kicks-gras.wav) et [six subs dub](sons/subs-dub.wav) (au casque, et baisse le volume avant).

## Télécharger

| Fichier | Pour quoi |
|---|---|
| [`firmware/sinetek.fwsc`](firmware/sinetek.fwsc) | la vraie FM-1 |
| [`firmware/sinetek-site.fwsc`](firmware/sinetek-site.fwsc) | l'émulateur **seulement** |
| [`firmware/sinetek-labo.html`](firmware/sinetek-labo.html) | la page pour créer des sons et envoyer des samples (Chrome ou Edge) |

Les empreintes sont dans [`firmware/SHA256.txt`](firmware/SHA256.txt).

**Essayer sans machine :** ouvre l'[émulateur FM-1](https://joakimeriksson.github.io/fm1-emu/), charge `sinetek-site.fwsc`, puis suis le
[mode d'emploi](MODE-EMPLOI-FM1.md).

**Sur une vraie FM-1 :** sauvegarde la machine, puis installe `sinetek.fwsc` avec un outil comme
[M-Flasher](https://github.com/jvitkauskas/m-flasher). Ne débranche rien pendant l'installation.

## Fabriquer soi-même

Les scripts sont pour Windows et PowerShell.

```powershell
.\build.ps1 -Setup   # télécharge le compilateur Zig
.\build.ps1 -Test    # lance tous les tests
.\build.ps1 -Web     # fabrique la page web
.\build.ps1 -Kicks   # mesure et enregistre les kicks gras
.\build.ps1 -Subs    # mesure et enregistre les subs dub
```

Le firmware demande en plus, dans `%LOCALAPPDATA%\sinetek-tools`, un dossier par outil :

- `fm1-base-2026-12-28` : [tidelands/fm1-base](https://github.com/tidelands/fm1-base) au commit `7bc43d48`, avec son `felucca-bsp` (`e2b245b0`). Remplace son `tools/gen_font.py` par celui de [`modifs-fm1-base`](modifs-fm1-base).
- `pi32v2-llvm`, `ac79-sdk`, `python` et `pylibs` : le compilateur, les trois fichiers du SDK AC79 et Python, comme l'explique fm1-base.

Ensuite : `.\fm1\build-fm1.ps1 -Fabrique`. Le résultat est dans `fm1\build`.

## Licence

SINETEK est **open source**, sous licence [MPL-2.0](LICENSE). Tu peux l'utiliser, le modifier et le partager. Si tu distribues une
version modifiée, publie tes changements dans les fichiers concernés, sous la même licence.

Il s'appuie sur le travail de fm1-base, felucca-bsp, FTEK-1 et d'autres : les crédits sont dans [NOTICE](NOTICE), les textes dans
[LICENSES](LICENSES).

SINETEK n'est lié ni à M-VAVE ni à JieLi. FM-1 et M-VAVE appartiennent à leurs propriétaires. Fourni sans aucune garantie.
Le code a été écrit avec l'aide de Claude, une IA d'Anthropic.

## English

SINETEK is a free, open-source (MPL-2.0) groovebox firmware for the M-VAVE FM-1, made for tekno, tribe, mental and hardcore:
12 tracks, 16 patterns of up to 64 steps, per-step parameter locks, 78 factory sounds built on four-operator FM, feedback, reverb and stereo width, user samples over USB,
and live tools (mutes, drops, stutter, DJ filter, sidechain).

**Runs on real hardware: confirmed on one recent FM-1 (new flash chip, `0xB36014`). Older units have not been tested.** The current build (31 December 2026) has only run in the emulator so far; a very close build from the same day runs on the device. Back up your FM-1 first and install a recovery
bootloader. `firmware/sinetek.fwsc` is for the device; `firmware/sinetek-site.fwsc` is for the emulator only. The screen and the manual
are in French. No warranty. Not affiliated with M-VAVE.
