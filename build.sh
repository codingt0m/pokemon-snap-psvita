#!/usr/bin/env bash
# Compile le programme Vita dans Docker. Résultat dans build/vita/PokemonSnap.vpk.
# La compilation reste dans le volume Docker pokemon-snap-psvita-build, bien plus rapide qu'un dossier Windows.
set -euo pipefail
cd "$(dirname "$0")"
IMAGE="vitasdk/vitasdk@sha256:84c96c1668e25b4c5ac20412fba049f54afbaf6bb042fa8024b8197f34249b2c"
SRC="$(pwd -W 2>/dev/null || pwd)"
rm -f build/vita/*.vpk
mkdir -p build/vita
MSYS_NO_PATHCONV=1 docker run --rm -v "$SRC:/src" -v pokemon-snap-psvita-build:/build -w /src "$IMAGE" sh -c '
  rm -f /build/*.vpk
  # Bibliothèques graphiques : construites une fois, refaites si upstream/ change de version.
  key=$(cat upstream/GSBall/patches/vitaGL.patch tools/fetch_upstream.sh vita/build_libs.sh | sha1sum | cut -c1-12)
  [ -e /build/gl/$key ] || sh vita/build_libs.sh /build/gl $key >/build/libs.log 2>&1 || { tail -30 /build/libs.log; exit 1; }
  cmake -S vita -B /build -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 >/build/cmake.log 2>&1 || { tail -40 /build/cmake.log; exit 1; }
  cmake --build /build -j8 >/build/build.log 2>&1 || { grep -E "error|undefined reference" /build/build.log | head -60; tail -5 /build/build.log; exit 1; }
  cp /build/*.vpk build/vita/'
ls -l build/vita/PokemonSnap.vpk
