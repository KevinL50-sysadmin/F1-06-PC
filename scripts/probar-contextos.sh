#!/usr/bin/env bash
# Compila y corre scripts/probar-contextos.cpp contra el bloque puro de la guarda de contexto de las funciones propias
# (third_party/PS2Recomp/ps2xRuntime/src/lib/ps2_port_context.h, entre PS2X-CONTEXTOS-PURO-INICIO y -FIN;
# revision-usuario-24nov T1). Necesita entorno.cmd (Visual Studio, cl).
# Uso (desde la raiz del proyecto, en Git Bash): bash scripts/probar-contextos.sh   -> codigo 0 si todo pasa
set -euo pipefail
raiz="$(cd "$(dirname "$0")/.." && pwd)"
d="$(mktemp -d)"
trap 'rm -rf "$d"' EXIT
sed -n '/PS2X-CONTEXTOS-PURO-INICIO/,/PS2X-CONTEXTOS-PURO-FIN/p' \
  "$raiz/third_party/PS2Recomp/ps2xRuntime/src/lib/ps2_port_context.h" > "$d/contextos-puro.inc"
if [ ! -s "$d/contextos-puro.inc" ]; then echo "FALLO: no hay bloque PS2X-CONTEXTOS-PURO en ps2_port_context.h"; exit 1; fi
cp "$raiz/scripts/probar-contextos.cpp" "$d/"
cat > "$d/c.cmd" <<EOF
@call "$(cygpath -w "$raiz/entorno.cmd")" >nul
@cd /d "$(cygpath -w "$d")"
@cl /nologo /std:c++17 /EHsc /W4 probar-contextos.cpp >"%~dp0compilar.log" || (type "%~dp0compilar.log" & exit /b 2)
@"%~dp0probar-contextos.exe"
EOF
MSYS2_ARG_CONV_EXCL='*' cmd.exe /c "$(cygpath -w "$d/c.cmd")"
