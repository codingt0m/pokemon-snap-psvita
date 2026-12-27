# Pokémon Snap (PS Vita) – Portage non officiel

Portage non officiel et gratuit de *Pokémon Snap* (Nintendo 64, version française) pour PS Vita. Le jeu ne tourne pas dans un émulateur : son code est traduit à l'avance, puis compilé pour la console.

*English: unofficial native PS Vita port of Pokémon Snap (N64). It only works with the **French** ROM, which you must provide, and the game is in French. Install the VPK below, copy your ROM to `ux0:data/PokemonSnapVita/pokemonsnap.z64`, and have `libshacccg.suprx` installed. Issues in English are welcome.*

### [⬇ Télécharger PokemonSnap.vpk](https://github.com/codingt0m/pokemon-snap-psvita/releases/latest/download/PokemonSnap.vpk)

Il vous faut seulement ce fichier et **votre propre ROM française** du jeu. La ROM n'est pas fournie. Rien à compiler. [Installer en 4 étapes](#installation).

| | |
|---|---|
| ![Écran titre](docs/captures/titre.png) | ![Le laboratoire du professeur Chen](docs/captures/labo.png) |
| ![Le parcours Plage, avec Pikachu et Doduo](docs/captures/parcours.png) | ![Une photo notée par le professeur](docs/captures/note.png) |

*Captures faites dans l'émulateur Vita3K. Images du jeu © Nintendo, Creatures, GAME FREAK, HAL Laboratory.*

## Ce qui marche
Ces points ont été vérifiés **sur une vraie PS Vita**, avec la version de développement :

- Les sept parcours et le générique, joués jusqu'au bout par un programme d'essai, sans erreur. Une partie complète, du début à la fin, n'a pas encore été jouée à la main.
- Les photos, leur note par le professeur Chen, le rapport et l'album.
- Le son.
- Environ 25 images par seconde pendant les parcours, la cadence visée par la version européenne. Elle descend par moments vers 21.
- L'image en 16:9, sans étirement.
- La visée au gyroscope et la caméra libre au stick droit.
- Le tactile dans les menus.
- Les touches de la Vita affichées dans les consignes du jeu.
- L'envoi d'une photo dans l'application Photos de la console.
- La sauvegarde.
- Les trophées : la console installe la liste en français et un trophée a été obtenu. Les autres n'ont pas encore été obtenus sur console.

Le code publié ici en est tiré, sans les outils d'essai. **La version 0.9 a été installée et lancée sur une vraie PS Vita** : la sauvegarde est relue et les trophées sont chargés. Elle n'a pas encore été jouée en entier. La 0.9.1 corrige la touche SELECT et n'a pas encore été essayée sur la console.

## Installation

**Il vous faut**
- une PS Vita avec HENkaku ou Ensō, et [VitaShell](https://github.com/TheOfficialFloW/VitaShell) ;
- `libshacccg.suprx` dans `ur0:data/`, comme pour la plupart des portages. [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D) l'installe depuis la console ;
- votre ROM **française** de Pokémon Snap, au format `.z64` ;
- pour les trophées, le plugin [NoTrpDrm](https://github.com/Rinnegatamante/NoTrpDrm) : copiez `NoTrpDrm.suprx` dans `ur0:tai/`, ajoutez la ligne `ur0:tai/NoTrpDrm.suprx` sous `*main` dans `ur0:tai/config.txt`, puis redémarrez la console.

**En 4 étapes**
1. Téléchargez [`PokemonSnap.vpk`](https://github.com/codingt0m/pokemon-snap-psvita/releases/latest/download/PokemonSnap.vpk) et copiez-le sur la console (avec VitaShell, par USB ou FTP).
2. Dans VitaShell, ouvrez le fichier pour l'installer.
3. Renommez votre ROM `pokemonsnap.z64` et copiez-la dans `ux0:data/PokemonSnapVita/` (créez le dossier s'il n'existe pas).
4. Lancez le jeu. Le premier démarrage est plus long : la console prépare les effets graphiques.

**Si ça ne démarre pas**
- « ROM absente » : vérifiez le nom et le dossier de l'étape 3.
- Autre message sur la ROM : ce n'est pas la version attendue. Il faut 16 777 216 octets, SHA-1 `9ee1ed91ad6e00cc50e1a1513a256ccceb9a41df`.
- Écran noir ou plantage au lancement : vérifiez que `libshacccg.suprx` est bien installé.

La sauvegarde est dans `ux0:data/PokemonSnapVita/saves/`. Gardez-en une copie avant de supprimer ce dossier.

## Commandes
| Touche | Pendant un parcours | Dans les menus |
|---|---|---|
| **Stick droit** | Caméra libre | Déplacer le curseur |
| **Flèches** | Viser | Déplacer le curseur |
| **Stick gauche** | Gauche, droite : quart de tour. Haut : regarder derrière. Bas : Poké Flûte | Déplacer le curseur |
| **L** | Zoom (maintenir) | |
| **Croix** | Photo pendant le zoom, sinon pomme | Valider |
| **Rond** | Pester Ball | Retour |
| **Carré** | Poké Flûte | |
| **R** | Accélérateur | |
| **START** | Pause | |
| **SELECT** | Gyroscope : pendant le zoom, toujours, désactivé | Dans les options : gyroscope. Sur une photo affichée en grand : l'envoyer dans l'application Photos |
| **Écran tactile** | | Choisir et valider |

START + SELECT ferme le jeu, après la fin de la sauvegarde en cours.

La pomme, la Pester Ball, la Poké Flûte et l'accélérateur s'obtiennent en jouant, comme sur Nintendo 64.

## Limites connues
- Seule la version française du jeu est prise en charge.
- Le mode Challenge n'a pas été essayé.
- Le générique reste en 4:3. Dans les menus, le décor est prolongé en miroir sur les côtés, avec parfois une fine ligne à la jointure.
- La taille et le cadrage des Pokémon, dont dépend la note, ont été comparés sur PC à un émulateur très fidèle de la Nintendo 64. De petits écarts existent : quelques dizaines de points, rarement plus de cent.
- Sur une carte mémoire pleine, la sauvegarde est prévue pour garder la précédente, mais ce cas n'a pas été essayé.
- **Dans Vita3K, choisissez le rendu Vulkan.** Avec OpenGL, l'introduction reste noire ; le même VPK s'affiche correctement avec Vulkan. Au premier lancement, une vignette de photo peut aussi rester noire un moment. Les notes des photos peuvent y différer de 10 à 20 points par élément noté, car cet émulateur arrondit autrement certains nombres.

## Construire le VPK soi-même

Inutile pour jouer. Il faut Git, [Docker](https://www.docker.com/), environ 3 Go libres et la ROM. Sous Windows, utilisez Git Bash. La construction n'a été essayée que sous Windows.

```
git clone https://github.com/codingt0m/pokemon-snap-psvita.git
cd pokemon-snap-psvita
mkdir roms   # mettez-y votre ROM, nommée : Pokemon Snap (France).z64
./construire.sh
```

Le résultat est `build/vita/PokemonSnap.vpk`, sans trophées : pour les ajouter, lancez `python tools/make_trophies.py` (il faut Python et Pillow), puis `./build.sh`. Les textes sont alors en anglais. L'icône et les fonds sont alors des images unies ; pour mettre les vôtres, placez-les dans `build/art/` avec les mêmes noms et tailles que dans `vita/sce_sys/`, en PNG à palette de 256 couleurs.

## Signaler une erreur
Ouvrez une [issue](../../issues) avec ce que vous faisiez et, si possible, une photo de l'écran. Joignez `ux0:data/PokemonSnapVita/journal.txt`. Si vous avez relancé le jeu depuis, prenez `journal-1.txt`, celui de la partie d'avant.

Ne joignez jamais votre ROM.

## Crédits
- ***Pokémon Snap*** : HAL Laboratory et Nintendo.
- **Portage** : codingt0m, avec l'aide d'une IA (Claude).
- **[N64Recomp](https://github.com/N64Recomp/N64Recomp) et [N64ModernRuntime](https://github.com/N64Recomp/N64ModernRuntime)** : la traduction du code N64 et son environnement.
- **[GSBall](https://github.com/AkikoKumagara/GSBall)** d'AkikoKumagara : le moteur d'affichage et les adaptations à la Vita. Son moteur vient de [TNTRecomp](https://github.com/SeveerJ/tnt64-recomp) de SeveerJ.
- **[Snap64Recomp](https://github.com/JackandBeans/Snap64Recomp)** de JackandBeans et **[psnap-3ds](https://github.com/xXDankeyKongXx/psnap-3ds)** de xXDankeyKongXx : les symboles du jeu et plusieurs méthodes.
- **[La décompilation de Pokémon Snap](https://github.com/ethteck/pokemonsnap)** : la compréhension du jeu.
- **Trophées** : les 51 succès de [RetroAchievements](https://retroachievements.org/game/10155) pour ce jeu, avec leurs noms et leurs icônes. Succès créés par **ikki5** et **kdecks**, icônes de **MisterJay**, entretien par **KiwiTaco**. Les conditions ont été réécrites d'après le [guide](https://github.com/RetroAchievements/guides/wiki/Pokemon-Snap-(Nintendo-64)) d'ikki5.
- **Icône, LiveArea et écran de chargement** : visuels tirés des jaquettes officielles, mis en ligne par des membres de [SteamGridDB](https://www.steamgriddb.com/game/37585).
- **[vitaGL et vitaShaRK](https://github.com/Rinnegatamante)** de Rinnegatamante, **[SceShaccCgExt](https://github.com/bythos14/SceShaccCgExt)** de bythos14, et **[VitaSDK](https://vitasdk.org)**.

## Pour les curieux
- `recomp/` : la configuration de la traduction, les symboles et ce qui est propre au jeu (photos, son, tactile, touches affichées) ;
- `vita/` : ce qui est propre à la console ;
- `patches/` : nos modifications de N64ModernRuntime et de GSBall ;
- `tools/` : les scripts de préparation ;
- `tests/` : des tests qui se passent de la ROM et de la console. `tests/run.sh` les lance (il faut `g++`), et GitHub le fait à chaque envoi.

## Licence
Le code de ce dépôt est sous licence GNU GPL 3.0 (voir [LICENSE](LICENSE)). Elle ne couvre ni le jeu, ni ses images, ni les captures. Le détail de ce qui vient d'autres projets est dans [LICENCES.md](LICENCES.md).

## Avertissement
Projet de fan, sans lien avec Nintendo, Creatures, GAME FREAK, HAL Laboratory ni The Pokémon Company, et sans leur accord. Le VPK publié contient le code du jeu et des visuels issus du jeu, qui restent à leurs ayants droit. Ce portage est gratuit et ne doit pas être vendu. Merci de ne pas distribuer de ROM.
