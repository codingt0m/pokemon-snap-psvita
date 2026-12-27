# Licences

Le code de ce dépôt est distribué sous licence **GNU GPL 3.0** (texte complet dans [LICENSE](LICENSE)). Elle est imposée par trois projets dont il reprend du code ou qu'il inclut dans le programme final : GSBall, Snap64Recomp et N64ModernRuntime. Les composants ci-dessous gardent leur propre licence.

Le jeu n'est couvert par aucune de ces licences : il appartient à ses ayants droit. Le code traduit n'est pas dans ce dépôt. Le VPK publié dans les Releases le contient, avec des visuels issus des jaquettes officielles (via [SteamGridDB](https://www.steamgriddb.com/game/37585)) ; seules les captures du jeu sont dans le dépôt.

## Code repris dans ce dépôt

| Fichier | Origine | Licence d'origine |
|---|---|---|
| `recomp/snap.syms.toml` | [Snap64Recomp](https://github.com/JackandBeans/Snap64Recomp), complété par [psnap-3ds](https://github.com/xXDankeyKongXx/psnap-3ds). Noms, adresses et tailles seulement | GPL-3.0, MIT |
| `recomp/snap.fr.syms.toml` | Tiré du précédent par `tools/port_symbols.py` | GPL-3.0 |
| `recomp/aspMain.toml` | Snap64Recomp | GPL-3.0 |
| `recomp/snap.toml`, `recomp/snap.fr.toml` | psnap-3ds, adapté | MIT |
| `recomp/snap_game.cpp`, `vita/snap.cpp` | Structure de [GSBall](https://github.com/AkikoKumagara/GSBall) et de psnap-3ds ; caméra libre d'après Snap64Recomp | GPL-3.0, MIT |
| `recomp/gl_renderer.cpp` | Structure de GSBall | GPL-3.0 |
| `recomp/asp_native.inl` | Principe et décodage ADPCM d'après GSBall | GPL-3.0 |
| `recomp/photos.hpp` | Méthode de psnap-3ds, adaptée | MIT |
| `recomp/fine_photos.hpp` | Idée de Snap64Recomp, code écrit ici | GPL-3.0 |
| `recomp/achievements.hpp` | Conditions réécrites d'après le guide RetroAchievements d'ikki5 ; la liste et ses textes (ikki5, kdecks, entretien KiwiTaco) et ses icônes (MisterJay), présents dans le VPK seulement, viennent de [RetroAchievements](https://retroachievements.org/game/10155) | Pas de licence indiquée |
| `vita/build_libs.sh` | Recette de GSBall | GPL-3.0 |
| `patches/GSBall-snap.patch` | Modifie le moteur d'affichage de GSBall ; matrices et niveau de détail d'après psnap-3ds | GPL-3.0, MIT |
| `patches/N64ModernRuntime-*.patch` | Modifient [N64ModernRuntime](https://github.com/N64Recomp/N64ModernRuntime) | GPL-3.0 |

## Composants téléchargés à la construction

`tools/fetch_upstream.sh` les récupère à un commit précis. Ils ne sont pas copiés ici.

| Composant | Rôle | Licence |
|---|---|---|
| [N64ModernRuntime](https://github.com/N64Recomp/N64ModernRuntime) | Services de la N64 pour le code traduit | GPL-3.0 |
| [N64Recomp](https://github.com/N64Recomp/N64Recomp) | Traduction du code N64 en C | MIT |
| [GSBall](https://github.com/AkikoKumagara/GSBall) | Moteur d'affichage, lui-même adapté de [TNTRecomp](https://github.com/SeveerJ/tnt64-recomp), et adaptations du runtime à la Vita | GPL-3.0 |
| [vitaGL](https://github.com/Rinnegatamante/vitaGL), [vitaShaRK](https://github.com/Rinnegatamante/vitaShaRK) | OpenGL et compilation des effets graphiques | LGPL-3.0 |
| [SceShaccCgExt](https://github.com/bythos14/SceShaccCgExt) | Compilation des effets graphiques | LGPL-2.1 |
| [math-neon](https://github.com/Rinnegatamante/math-neon) | Calculs | MIT |

N64ModernRuntime et N64Recomp apportent aussi :

| Composant | Licence |
|---|---|
| miniz, o1heap, sse2neon, nlohmann/json, rabbitizer, fmt, toml++, ELFIO | MIT |
| concurrentqueue | BSD 2 clauses ou Boost ; son sémaphore : zlib |
| xxHash, sljit | BSD 2 clauses |

Le programme est aussi lié à des bibliothèques du [VitaSDK](https://vitasdk.org), dont [pthread-embedded](https://github.com/vitasdk/pthread-embedded) (LGPL-2.1), libpng et zlib.

## psnap-3ds

```
MIT License

Copyright (c) 2026 xXDankeyKongXx

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
