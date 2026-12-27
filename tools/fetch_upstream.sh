#!/usr/bin/env bash
# Récupère les dépendances dans upstream/ (hors Git), chacune à un commit précis.
# Relancer le script vérifie que les copies présentes sont au bon commit.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p upstream
export GIT_TERMINAL_PROMPT=0
g() { git -c core.longpaths=true -c core.autocrlf=false "$@"; }

fetch() { # dossier dépôt commit [recursive]
  local dir="upstream/$1"
  if [ ! -d "$dir" ]; then
    g clone -q --filter=blob:none --no-checkout "https://github.com/$2.git" "$dir"
    g -C "$dir" checkout -q "$3"
  fi
  if [ "$(git -C "$dir" rev-parse HEAD)" != "$3" ]; then
    echo "ERREUR : $dir n'est pas au commit $3" >&2
    return 1
  fi
  if [ "${4:-}" = recursive ]; then g -C "$dir" submodule --quiet update --init --recursive --depth 1; fi
  echo "ok  $1  $3"
}

pids=()
# N64ModernRuntime contient N64Recomp en sous-module. Même commit que GSBall.
fetch N64ModernRuntime N64Recomp/N64ModernRuntime e4342ae030a9d94aa97a81aafd3368ed7daa74df recursive & pids+=($!)
fetch GSBall AkikoKumagara/GSBall b485e18cd1fe4dfb8e9a3d1be67ba9a8b6eba78b & pids+=($!)
# Bibliothèques graphiques de la Vita, aux commits de GSBall (upstream/GSBall/setup.py).
fetch vitaGL Rinnegatamante/vitaGL ae11edd1f2c4dc0b899f3a4a443bf3ee67761ce9 & pids+=($!)
fetch vitaShaRK Rinnegatamante/vitaShaRK df24065e65098b2d1ac533760109ad4367573f28 & pids+=($!)
fetch math-neon Rinnegatamante/math-neon 0faab814782c071ff4015527f1ca955ab1ccc470 & pids+=($!)
fetch SceShaccCgExt bythos14/SceShaccCgExt d3c83efceedeca3be863d0c1f19bb145daf1685f & pids+=($!)
status=0
for p in "${pids[@]}"; do wait "$p" || status=1; done
[ $status = 0 ] || exit $status

# Adaptations Vita de GSBall (GPL-3.0), écrites pour ce même commit du runtime, puis les nôtres.
adapt() { # dossier correctifs, dans l'ordre. Leur empreinte, notée dans .git, dit s'ils sont en place : sinon on repart du commit d'origine.
  local dir="upstream/$1" patch key stamp; shift
  key="$(cat "$@" | sha1sum | cut -d' ' -f1)"
  stamp="$(g -C "$dir" rev-parse --absolute-git-dir)/snap-patches"
  if [ "$(cat "$stamp" 2>/dev/null)" = "$key" ]; then echo "ok  $dir  déjà adapté"; return; fi
  rm -f "$stamp"
  g -C "$dir" reset -q --hard
  g -C "$dir" clean -fdq
  for patch in "$@"; do g -C "$dir" apply --whitespace=nowarn "$patch"; done
  echo "$key" >"$stamp"
  echo "ok  $dir  adapté pour la Vita"
}
root="$(pwd)"
adapt N64ModernRuntime "$root/upstream/GSBall/patches/N64ModernRuntime.patch" "$root/patches/N64ModernRuntime-pal.patch" "$root/patches/N64ModernRuntime-threads.patch" "$root/patches/N64ModernRuntime-saves.patch" "$root/patches/N64ModernRuntime-messages.patch"
adapt N64ModernRuntime/N64Recomp "$root/upstream/GSBall/patches/N64Recomp.patch"
adapt vitaGL "$root/upstream/GSBall/patches/vitaGL.patch"
adapt GSBall "$root/patches/GSBall-snap.patch"
