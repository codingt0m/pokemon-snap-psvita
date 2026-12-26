#!/usr/bin/env bash
# Traduit le jeu en C dans generated/<version>/ (hors Git).
# Usage : tools/generate.sh [fr|us]. La version française est celle du portage, l'américaine sert de référence.
set -euo pipefail
cd "$(dirname "$0")/.."
IMAGE="vitasdk/vitasdk@sha256:84c96c1668e25b4c5ac20412fba049f54afbaf6bb042fa8024b8197f34249b2c"
VERSION="${1:-fr}"
case "$VERSION" in
  fr) ROM="roms/Pokemon Snap (France).z64"; SHA1=9ee1ed91ad6e00cc50e1a1513a256ccceb9a41df; CONFIG=snap.fr ;;
  us) ROM="roms/Pokemon Snap (USA).z64"; SHA1=edc7c49cc568c045fe48be0d18011c30f393cbaf; CONFIG=snap ;;
  *) echo "Version inconnue : $VERSION" >&2; exit 2 ;;
esac
echo "$SHA1 *$ROM" | sha1sum -c --quiet - || { echo "Ce n'est pas la ROM attendue." >&2; exit 1; }

# Chemins Windows pour Docker sous Git Bash.
abs() { if command -v cygpath >/dev/null; then cygpath -am "$1"; else realpath "$1"; fi; }
OUT="generated/$VERSION"
mkdir -p "$OUT"
MSYS_NO_PATHCONV=1 docker run --rm -i \
  -v "$(abs upstream/N64ModernRuntime):/runtime:ro" \
  -v "$(abs recomp):/recomp:ro" \
  -v "$(abs "$ROM"):/rom.z64:ro" \
  -v "$(abs "$OUT"):/final" \
  -v pokemon-snap-psvita-tools:/tools \
  -e CONFIG="$CONFIG" "$IMAGE" bash -s <<'IN'
set -euo pipefail
cmake -S /runtime/N64Recomp -B /tools/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 >/tools/cmake.log 2>&1 || { tail -30 /tools/cmake.log; exit 1; }
cmake --build /tools/build --target N64RecompCLI RSPRecomp >/tools/build.log 2>&1 || { tail -40 /tools/build.log; exit 1; }
mkdir -p /out/funcs /out/rsp
# Le microcode audio est le même dans les deux versions, 0x300 octets plus tôt dans la française.
cp /recomp/aspMain.toml /tmp/
if [ "$CONFIG" = snap.fr ]; then sed -i 's/^text_offset = .*/text_offset = 0x3E280/' /tmp/aspMain.toml; fi
find_tool() { find /tools/build -type f -name "$1" -perm -u+x | head -1; }
"$(find_tool N64Recomp)" "/recomp/$CONFIG.toml" > /out/n64recomp.log 2>&1 || { tail -30 /out/n64recomp.log; exit 1; }
"$(find_tool RSPRecomp)" "/tmp/aspMain.toml" > /out/rsprecomp.log 2>&1 || { tail -30 /out/rsprecomp.log; exit 1; }
# Les commandes audio les plus lourdes passent d'abord par recomp/asp_native.inl. 0x1118 : commande suivante.
sed -i -e '1i #include "librecomp/rsp.hpp"\n#include "asp_native.inl"' \
  -e 's/^    r2 = RSP_MEM_H_LOAD(0X10, r2);$/&\n    if (snap_asp::run(rdram, r26, r25)) r2 = 0x1118;/' /out/rsp/aspMain.cpp
[ "$(grep -c 'snap_asp::run' /out/rsp/aspMain.cpp)" = 1 ] || { echo "Point d'accroche audio introuvable." >&2; exit 1; }
echo "Généré : $(ls /out/funcs/*.c | wc -l) fichiers C, $(cat /out/funcs/*.c | grep -c '^RECOMP_FUNC') fonctions"
rm -rf /final/funcs /final/rsp
cp -r /out/. /final/
IN
