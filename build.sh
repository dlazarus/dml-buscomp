#!/usr/bin/env bash
# Apolo G-Comp — construir (y opcionalmente instalar) el plugin CLAP.
#   ./build.sh           -> build/ssl-bus-comp.clap + build/clap_host_test + probes
#   ./build.sh install   -> además copia a ~/.clap/
set -euo pipefail
cd "$(dirname "$0")"

# Cabeceras CLAP 1.2.9 (ya incluidas en el repo local; si faltan, se clonan)
if [ ! -f third_party/clap/include/clap/entry.h ]; then
  echo "Clonando SDK CLAP (1.2.9)..."
  git clone --depth 1 --branch 1.2.9 https://github.com/free-audio/clap third_party/clap
fi

if [ ! -f src/plugin.cpp ]; then
  echo "src/plugin.cpp aún no existe (fases 1-2 son docs + DSP + probes)."
fi

mkdir -p build
cd build
cmake -DCMAKE_BUILD_TYPE=Release .. >/dev/null
make -j"$(nproc)"

if [ -x ./clap_host_test ] && [ -f ssl-bus-comp.clap ]; then
  ./clap_host_test ssl-bus-comp.clap | tail -1
fi

if [ "${1:-}" = "install" ]; then
  mkdir -p "$HOME/.clap"
  cp -f ssl-bus-comp.clap "$HOME/.clap/"
  echo "Instalado en ~/.clap/ssl-bus-comp.clap"
fi
