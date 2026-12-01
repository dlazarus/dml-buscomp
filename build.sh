#!/usr/bin/env bash
# DML BUS-COMP — construir (y opcionalmente instalar) el plugin CLAP.
#   ./build.sh           -> build/dmdbuscomp.clap + build/clap_host_test + probes
#   ./build.sh install   -> además copia a ~/.clap/dmdbuscomp.clap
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

if [ -x ./clap_host_test ] && [ -f dmdbuscomp.clap ]; then
  timeout 60 ./clap_host_test dmdbuscomp.clap | tail -1
fi

if [ "${1:-}" = "install" ]; then
  mkdir -p "$HOME/.clap"
  # 2-dic: se borra el artefacto viejo (Apolo) para que no queden dos plugins
  rm -f "$HOME/.clap/ssl-bus-comp.clap" "$HOME/.clap/ssl-bus-comp.dylib" "$HOME/.clap/ssl-bus-comp.so"
  cp -f dmdbuscomp.clap "$HOME/.clap/"
  echo "Instalado en ~/.clap/dmdbuscomp.clap (antiguo ssl-bus-comp.clap eliminado)"
fi
