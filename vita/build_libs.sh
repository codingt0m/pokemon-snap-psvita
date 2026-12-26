#!/bin/sh
# Construit vitaGL et ses bibliothèques comme GSBall (vita/build_libs.sh, GPL-3.0). Lancé par build.sh.
# Usage : build_libs.sh <dossier> <clé>. Le fichier <dossier>/<clé> marque une construction réussie.
set -eu
out="$1"
rm -rf "$out"; mkdir -p "$out/stage"
for lib in SceShaccCgExt math-neon vitaShaRK vitaGL; do
  mkdir "$out/$lib"; tar -C "upstream/$lib" --exclude=.git --exclude=samples -cf - . | tar -C "$out/$lib" -xf -
done
cmake -S "$out/SceShaccCgExt" -B "$out/ext" -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" \
  -DCMAKE_INSTALL_PREFIX="$out/stage" -DCMAKE_C_STANDARD=11 -DCMAKE_C_EXTENSIONS=ON -DCMAKE_POLICY_VERSION_MINIMUM=3.5
cmake --build "$out/ext" -j8
cmake --install "$out/ext"
export CPATH="$out/vitaShaRK/source:$out/stage/include:$out/math-neon/source"
make -C "$out/math-neon" -j8
make -C "$out/vitaShaRK" -j8
# SINGLE_THREADED_GC : sans lui, une allocation refusée attend une seconde par cycle de nettoyage, quatre fois.
make -C "$out/vitaGL" -j8 SHARED_RENDERTARGETS=2 NO_SPLASHSCREEN=1 SINGLE_THREADED_GC=1
touch "$out/$2"
