# Pokémon Snap (PS Vita) – Portage non officiel

Portage non officiel et gratuit de *Pokémon Snap* (Nintendo 64, version française) pour PS Vita. Le jeu ne tourne pas dans un émulateur : son code est traduit à l'avance, puis compilé pour la console.

**Aucun fichier du jeu n'est fourni, et aucun VPK n'est à télécharger** : un VPK contiendrait le code du jeu. Vous construisez le vôtre sur votre PC, à partir de votre propre ROM. Le guide est plus bas.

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

Le code publié ici en est tiré, sans les outils d'essai ni les trophées. **Cette version précise n'a pas encore été essayée sur une console** : elle a été construite, puis essayée dans l'émulateur Vita3K (introduction, menus, début du parcours Plage, photos, note du professeur, sauvegarde et reprise).

## Ce qu'il faut
**Pour jouer**
- Une PS Vita avec HENkaku ou Ensō, et [VitaShell](https://github.com/TheOfficialFloW/VitaShell).
- `libshacccg.suprx` dans `ur0:data/`, comme pour la plupart des portages. [ShaRKBR33D](https://github.com/Rinnegatamante/ShaRKBR33D) l'installe depuis la console.
- Votre propre ROM **française** de Pokémon Snap, au format `.z64`, 16 777 216 octets, SHA-1 `9ee1ed91ad6e00cc50e1a1513a256ccceb9a41df`.

**Pour construire le VPK**
- Un PC avec [Docker](https://www.docker.com/) et [Git](https://git-scm.com/). Sous Windows, utilisez Git Bash, installé avec Git. La construction n'a été essayée que sous Windows.
- Une connexion à Internet et environ 3 Go libres.

## Construire le VPK
1. Démarrez Docker, puis ouvrez un terminal (Git Bash sous Windows) et récupérez ce dépôt :
   ```
   git clone https://github.com/codingt0m/pokemon-snap-psvita.git
   cd pokemon-snap-psvita
   ```
2. Créez un dossier `roms` et mettez-y votre ROM, avec ce nom exact : `Pokemon Snap (France).z64`. Pour la vérifier :
   ```
   sha1sum "roms/Pokemon Snap (France).z64"
   ```
3. Lancez la construction (sous Windows, dans Git Bash) :
   ```
   ./construire.sh
   ```

Le script vérifie d'abord Git, Docker et votre ROM, puis fait tout le reste. Le résultat est `build/vita/PokemonSnap.vpk`. La première fois, comptez plusieurs minutes et le téléchargement de l'image Docker du VitaSDK. Si la construction s'interrompt, relancez la même commande : ce qui est déjà téléchargé est gardé.

Pour lancer les trois étapes séparément :
```
tools/fetch_upstream.sh   # récupère les projets dont dépend le portage
tools/generate.sh fr      # traduit le code du jeu, refuse une mauvaise ROM
./build.sh                # compile le VPK
```

**Gardez ce VPK pour vous** : il contient le code du jeu, tiré de votre ROM.

L'icône et le fond sont de simples images unies. Pour mettre les vôtres, placez-les dans `build/art/` avec les mêmes noms et les mêmes tailles que dans `vita/sce_sys/`, en PNG à palette de 256 couleurs, puis relancez `./build.sh`.

## Installer
1. Copiez `PokemonSnap.vpk` sur la console et installez-le avec VitaShell.
2. Copiez votre ROM dans `ux0:data/PokemonSnapVita/`, sous le nom `pokemonsnap.z64` (créez le dossier s'il n'existe pas).
3. Lancez le jeu. Le premier démarrage est plus long : la console prépare les effets graphiques. L'écran peut rester noir pendant ce temps.

Si la ROM manque ou n'est pas la bonne, un message le dit.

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
- Il n'y a pas de trophées.
- Le mode Challenge n'a pas été essayé.
- Le générique reste en 4:3. Dans les menus, le décor est prolongé en miroir sur les côtés, avec parfois une fine ligne à la jointure.
- La taille et le cadrage des Pokémon, dont dépend la note, ont été comparés sur PC à un émulateur très fidèle de la Nintendo 64. De petits écarts existent : quelques dizaines de points, rarement plus de cent.
- Sur une carte mémoire pleine, la sauvegarde est prévue pour garder la précédente, mais ce cas n'a pas été essayé.
- **Dans Vita3K, choisissez le rendu Vulkan.** Avec OpenGL, l'introduction reste noire ; le même VPK s'affiche correctement avec Vulkan. Au premier lancement, une vignette de photo peut aussi rester noire un moment. Les notes des photos peuvent y différer de 10 à 20 points par élément noté, car cet émulateur arrondit autrement certains nombres.

## Signaler une erreur
Ouvrez une [issue](../../issues) avec ce que vous faisiez et, si possible, une photo de l'écran. Joignez `ux0:data/PokemonSnapVita/journal.txt`. Si vous avez relancé le jeu depuis, prenez `journal-1.txt`, celui de la partie d'avant.

Ne joignez jamais votre ROM ni votre VPK.

## Crédits
- ***Pokémon Snap*** : HAL Laboratory et Nintendo.
- **Portage** : codingt0m, avec l'aide d'une IA (Claude).
- **[N64Recomp](https://github.com/N64Recomp/N64Recomp) et [N64ModernRuntime](https://github.com/N64Recomp/N64ModernRuntime)** : la traduction du code N64 et son environnement.
- **[GSBall](https://github.com/AkikoKumagara/GSBall)** d'AkikoKumagara : le moteur d'affichage et les adaptations à la Vita. Son moteur vient de [TNTRecomp](https://github.com/SeveerJ/tnt64-recomp) de SeveerJ.
- **[Snap64Recomp](https://github.com/JackandBeans/Snap64Recomp)** de JackandBeans et **[psnap-3ds](https://github.com/xXDankeyKongXx/psnap-3ds)** de xXDankeyKongXx : les symboles du jeu et plusieurs méthodes.
- **[La décompilation de Pokémon Snap](https://github.com/ethteck/pokemonsnap)** : la compréhension du jeu.
- **[vitaGL et vitaShaRK](https://github.com/Rinnegatamante)** de Rinnegatamante, **[SceShaccCgExt](https://github.com/bythos14/SceShaccCgExt)** de bythos14, et **[VitaSDK](https://vitasdk.org)**.

## Pour les curieux
- `recomp/` : la configuration de la traduction, les symboles et ce qui est propre au jeu (photos, son, tactile, touches affichées) ;
- `vita/` : ce qui est propre à la console ;
- `patches/` : nos modifications de N64ModernRuntime et de GSBall ;
- `tools/` : les scripts de préparation.

## Licence
Le code de ce dépôt est sous licence GNU GPL 3.0 (voir [LICENSE](LICENSE)). Elle ne couvre ni le jeu, ni ses images, ni les captures. Le détail de ce qui vient d'autres projets est dans [LICENCES.md](LICENCES.md).

## Avertissement
Projet de fan, sans lien avec Nintendo, Creatures, GAME FREAK, HAL Laboratory ni The Pokémon Company, et sans leur accord. Ce portage est gratuit et ne doit pas être vendu. Merci de ne distribuer ni ROM, ni VPK construit à partir de ce dépôt.
