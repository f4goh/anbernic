# Émulateur Amiga (SDL2) — PC Linux & Anbernic RG40XX H (ARM64 / muOS)

Émulateur Amiga 500 / 500+ / 1200 en C avec **SDL2**, basé sur le cœur UAE et doté d'un menu OSD intégré (aucun argument `argc`/`argv` requis).

## Fonctionnalités

- **Modèles supportés** :
  - **Amiga 500** (68000, OCS, 512 Ko Chip + 512 Ko Slow)
  - **Amiga 500+** (68000, ECS, 1 Mo Chip)
  - **Amiga 1200** (68020, AGA, 2 Mo Chip + 4 Mo Fast)
- **Menu OSD intégré** au démarrage et accessible **à tout moment** pendant l'émulation :
  - Navigateur de fichiers intégré pour `.adf`, `.hdf`, `.rom` / `.bin`.
  - **Changement de disquette `DF0:` / `DF1:` à chaud SANS reboot** de l'Amiga.
  - Support disque dur **`DH0:` (`.hdf`)**.
  - Sélection du modèle et de la ROM Kickstart (détection automatique dans `./roms/`, `./` ou `emu_js_v2/roms/`).
  - Réglage audio (volume, muet, fréquence 22050 / 44100 / 48000 Hz) et frameskip.
  - Sauvegarde de la configuration dans `amiga.cfg`.
- **Contrôles Anbernic RG40XX H** :
  - **D-Pad** : Joystick Amiga (Port 2 par défaut).
  - **Bouton A / X** : Bouton *Fire* du Joystick.
  - **Stick Analogique Gauche** : **Émulateur de souris Amiga** (sensibilité réglable 1–10).
  - **L1 / B** : Clic gauche souris.
  - **R1 / Y** : Clic droit souris.
  - **MENU** (ou `SELECT + START`) : Ouvrir / fermer le menu OSD sans redémarrer l'émulateur.

---

## Compilation

Depuis `/home/alecren/Documents/amiga-emu/anbernic/src/amiga` :

```bash
# Compiler pour PC Linux (x86_64)
make -j$(nproc) pc

# Compiler pour Anbernic RG40XX H (ARM64)
make -j$(nproc) arm64

# Ou les deux :
make -j$(nproc) all
```

Les exécutables générés sont :
- `./amiga-pc` (Linux PC)
- `./amiga-arm64` (Anbernic ARM64 / muOS)

---

## Utilisation

### 1. ROM Kickstart
Placez votre ROM (`KICK13.rom` pour A500, `KICK30.rom` pour A1200, ou `aros-amiga-m68k-rom.bin` + `aros-amiga-m68k-ext.bin`) dans `./roms/` ou à côté de l'exécutable, ou sélectionnez-la depuis l'onglet **MODELE/ROM** du menu.

### 2. Lancement (PC)
```bash
./amiga-pc
```
Le menu de configuration s'ouvre automatiquement : choisissez le modèle, la ROM, votre disquette `DF0:` (`.adf`) ou disque dur `DH0:` (`.hdf`), puis sélectionnez **`>> DEMARRER L'AMIGA`**.

### 3. Installation sur Anbernic RG40XX H (muOS)
1. Copiez `amiga-arm64`, `mux_launch.sh` et vos dossiers `roms/` / disquettes `.adf` dans `/run/muos/storage/application/amiga/` (ou le dossier d'applications muOS).
2. Rendez `amiga-arm64` et `mux_launch.sh` exécutables (`chmod +x amiga-arm64 mux_launch.sh`).
3. Lancez depuis muOS.

---

## Raccourcis Clavier & Souris (PC)

| Touche / Action | Rôle |
|---|---|
| `F12` ou `Home` | Ouvrir / fermer le menu OSD (sans reboot) |
| `F11` ou Clic molette | Capturer / libérer la souris PC |
| Clic gauche / Clic droit (souris capturée) | Boutons gauche / droit de la souris Amiga |
| `Flèches` + `Ctrl Droit` | Joystick Port 2 (secours si pas de manette) |
| Clavier complet | Clavier Amiga |
| Manette USB | D-Pad = Joystick, Stick gauche = Souris, `A` = Fire, `L1`/`R1` = Clics |

> **Changement de disquette (démos/jeux multi-disques) :**
> 1. Appuyez sur `F12` (ou `MENU` sur Anbernic).
> 2. Sélectionnez `DF0:` et choisissez le disque suivant (ou faites `Ejecter DF0:` puis `DF0:`).
> 3. Sélectionnez **`>> REPRENDRE L'EMULATION (sans reboot)`** (ou `Échap` / `B`).
> 4. Si la démo attend une confirmation après le changement de disquette, cliquez dans la fenêtre pour capturer la souris PC puis appuyez sur le **bouton gauche ou droit de la souris** (ou `Fire` / `A` / `L1` / `R1` sur manette). Libérez ensuite la souris PC avec `F11` ou le clic molette.

## Navigation dans le Menu OSD

- **D-Pad / Flèches** : Se déplacer / ajuster une valeur (`Gauche` / `Droite`)
- **L1 / R1** (ou `Q` / `Tab`) : Changer d'onglet (`DISQUES`, `MODELE/ROM`, `AUDIO/PAD`, `AIDE`)
- **A / Entrée** : Valider / ouvrir le navigateur de fichiers
- **B / Échap** : Retour / fermer le menu et reprendre l'émulation
