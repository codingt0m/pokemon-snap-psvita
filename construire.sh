#!/usr/bin/env bash
# Construit le VPK en une commande : vérifie le PC et la ROM, puis lance les trois étapes.
set -euo pipefail
cd "$(dirname "$0")"
ROM="roms/Pokemon Snap (France).z64"
SHA1=9ee1ed91ad6e00cc50e1a1513a256ccceb9a41df # la même que dans tools/generate.sh

echec() { echo "ERREUR : $1" >&2; exit 1; }

command -v git >/dev/null || echec "Git n'est pas installé. Installez-le depuis https://git-scm.com/ puis relancez."
command -v docker >/dev/null || echec "Docker n'est pas installé. Installez-le depuis https://www.docker.com/ puis relancez."
docker version >/dev/null 2>&1 || echec "Docker ne répond pas. Démarrez-le, attendez qu'il soit prêt, puis relancez. Sous Linux, vérifiez aussi que votre compte a le droit de l'utiliser."
[ -f "$ROM" ] || echec "ROM introuvable. Mettez votre ROM française dans le dossier roms/, avec ce nom exact : Pokemon Snap (France).z64"
[ "$(sha1sum < "$ROM" | cut -d' ' -f1)" = "$SHA1" ] || echec "Ce n'est pas la bonne ROM. Il faut la version française, au format .z64, SHA-1 $SHA1."

echo "Étape 1/3 : récupération des dépendances"
tools/fetch_upstream.sh || echec "L'étape 1/3 a échoué. Vérifiez votre connexion et relancez. Si l'erreur revient, supprimez le dossier upstream/ et relancez."
echo "Étape 2/3 : traduction du code du jeu"
tools/generate.sh fr || echec "L'étape 2/3 a échoué. Le détail est au-dessus."
echo "Étape 3/3 : compilation (plusieurs minutes la première fois)"
./build.sh || echec "L'étape 3/3 a échoué. Le détail est au-dessus."

echo
echo "Terminé : $(pwd -W 2>/dev/null || pwd)/build/vita/PokemonSnap.vpk"
echo "Gardez ce VPK pour vous : il contient le code du jeu, tiré de votre ROM."
