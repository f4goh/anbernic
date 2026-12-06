# Émulateur Oric Atmos (PC Linux & Anbernic RG40XX H)

Portage Linux / SDL2 de l'émulateur Oric Atmos (`versionhdmi_woz`) pour fonctionner à la fois sur **PC Linux** et sur console portable **Anbernic RG40XX H (ARM64 / muOS)**.

---

## Compilation

Depuis le répertoire `anbernic/src/oric` :

### Version PC (`oric-pc`)
Prérequis : `gcc`, `pkg-config`, `libsdl2-dev`.
```bash
make
```
Génère l'exécutable `./oric-pc`.

### Version Anbernic ARM64 (`oric-arm64`)
Prérequis : `gcc-aarch64-linux-gnu` et le SDK `../../SDL2-SDK-arm64`.
```bash
make arm64
```
Génère l'exécutable `./oric-arm64`.

### Nettoyage
```bash
make clean
```

---

## Lancement en ligne de commande (PC)

```bash
./oric-pc                  # Démarrage classique (selon oric.cfg)
./oric-pc jeu.tap          # Mode Oric Atmos + montage et CLOAD automatique du .tap
./oric-pc disquette.dsk    # Mode Oric Microdisc + montage et boot immédiat du .dsk
```

---

## Fonctionnalités

- **CPU 6502** (`vrEmu6502`) cadencé à 1 MHz temps réel.
- **ULA Oric Atmos** : modes TEXT et HIRES, jeux de caractères standard/alternatif, attributs (double hauteur, clignotement, inversion), 4 palettes (RGB, Vert, Ambre, Mono). Affichage en **mise à l'échelle entière exacte** (2x = `480x448` centré dans `640x480` avec bandes noires pour préserver la netteté et la largeur uniforme des caractères).
- **Audio AY-3-8910** (`emu2149`) synchronisé aux cycles CPU 1 MHz avec filtre DC et réglage du volume/mute.
- **Cassette `.TAP`** : navigateur de fichiers, montage, chargement rapide `CLOAD` et sauvegarde `CSAVE`.
- **Disquette Microdisc `.DSK`** : contrôleur WD1793 complet (lecture/écriture secteur et piste, double lecteur, auto-sauvegarde sur disque).
- **Moniteur & Mini-Assembleur Woz** (`F3`) : désassembleur, dump mémoire, exécution pas-à-pas, mini-assembleur, snapshots `.sna` / RAM et captures `.bmp`.
- **UART 6551 (PC uniquement)** : émulation ACIA MOS 6551 (`$031C-$031F`) reliée à `/dev/ttyUSB0` ou `/dev/ttyACM0` (désactivé sur Anbernic).
- **Configuration persistante** : sauvegardée dans `oric.cfg` dans le répertoire courant.

---

## Contrôles

### Clavier (PC & Clavier USB/Bluetooth sur Anbernic)
- **PC** : capture automatique des touches via la fenêtre SDL2 (aucun besoin de `/dev/input/eventX`).
- **Anbernic** : auto-détection de tout clavier USB ou Bluetooth sur `/dev/input/event0..15` (surcharge possible via `keyboard_dev=/dev/input/eventX` dans `oric.cfg`).
- Raccourcis :
  - `F1` : NMI
  - `F2` : Reset Oric
  - `F3` : Ouvrir le Moniteur / WozAsm
  - `F4` / `F11` / `F12` : Ouvrir le Menu Configurateur OSD

### Manette Anbernic & Manettes PC (dont Retro Games LTD *THEGamepad*)
- **Sur Anbernic** : lecture directe via `/dev/input/event1` (D-Pad, Stick gauche, A, B, X, Y, L1, R1, L2, R2, SELECT, START, MENU).
- **Sur PC** : support `SDL_GameController` et fallback `SDL_Joystick` (incluant `Retro Games LTD THEGamepad` / `THEA500`).
- **Bouton `MENU`** (ou `SELECT + START` sur manette PC sans bouton Menu) : ouvre/ferme le Menu Configurateur OSD.

---

## Navigation dans le Menu Configurateur OSD

Le menu est intégralement utilisable **à la manette seule** (sans clavier) pour charger `.TAP`, `.DSK`, configurer et jouer :

### Rôle des boutons de la manette dans le menu
| Bouton Manette | Rôle dans les onglets du menu | Rôle dans le navigateur `.TAP` / `.DSK` | Rôle dans `4:PAD` (Mapping) |
| --- | --- | --- | --- |
| **D-Pad / Stick Gauche (Haut / Bas)** | Monter / descendre dans la liste | Sélectionner le fichier précédent / suivant | Choisir le bouton manette à configurer |
| **D-Pad / Stick Gauche (Gauche / Droite)** | Modifier la valeur d'un réglage (ou changer de slot RAM / onglet) | — | Parcourir les touches Oric disponibles (ou changer de preset) |
| **`L1` / `R1`** | Passer à l'onglet précédent / suivant | — | Passer à l'onglet précédent / suivant |
| **`A`** (ou **`START`**) | Valider l'action ou ouvrir le navigateur | Monter la disquette `.DSK` / cassette `.TAP` sélectionnée | Lancer la capture clavier (ou sauver / changer de preset) |
| **`B`** | Fermer le menu et revenir à l'Oric | Annuler et revenir à l'onglet `1:FICH` | Annuler la capture clavier ou fermer le menu |
| **`MENU`** (ou **`SELECT + START`** sur PC) | Ouvrir / fermer le menu OSD à tout moment | Fermer le menu OSD | Fermer le menu OSD |

### Équivalent clavier dans le menu
| Action | Touche Clavier |
| --- | --- |
| Monter / Descendre | Flèches `Haut` / `Bas` |
| Modifier une valeur | Flèches `Gauche` / `Droite` |
| Changer d'onglet | `TAB` |
| Valider / Ouvrir | `Entrée` ou `Espace` |
| Retour / Fermer | `Échap`, `F4`, `F11` ou `F12` |

### Onglets du Menu
1. **`1:FICH`** : Choix/montage/sauvegarde/éjection `.DSK`, Boot Microdisc, choix/montage `.TAP`, `Auto-CLOAD ""`, `Reset + CLOAD ""`, Capture `.BMP`, Snapshots RAM/fichier (`save.sna`), Moniteur, Reset Oric, **Quitter Émulateur**.
2. **`2:REGL`** : Mode Machine (`Atmos Simple` / `Microdisc DSK`), Clavier (`AZERTY FR` / `QWERTY US`), Palette CRT, Audio Mute/Volume/Filtre DC, UART 6551 (PC : `OFF`, `/dev/ttyUSB0`, `/dev/ttyACM0`), Preset Manette, Sauvegarde `oric.cfg`.
3. **`3:SYST`** : État de la plateforme, clavier détecté, manette, UART 6551, lecteur Microdisc et cassette.
4. **`4:PAD`** : Mapping individuel des **14 entrées de la manette** (`HAUT`, `BAS`, `GAUCHE`, `DROITE`, `A`, `B`, `X`, `Y`, `L1`, `R1`, `L2`, `R2`, `SELECT`, `START`) vers n'importe quelle touche de la matrice Oric, avec presets rapides (`Fleches`, `ZQSD`, `WASD`, `IJKL`, `Perso`).
