#!/usr/bin/env bash
# Compila y corre scripts/probar-tcam.cpp contra el bloque puro de la camara de TV (odd/tasks/camara-tv.md) de
# src/f1_overrides.cpp (entre F1TCAM-PURO-INICIO y -FIN). Necesita entorno.cmd (Visual Studio, cl).
# Uso (desde la raiz del proyecto, en Git Bash): bash scripts/probar-tcam.sh   -> codigo 0 si todo pasa
set -euo pipefail
raiz="$(cd "$(dirname "$0")/.." && pwd)"
d="$(mktemp -d)"
trap 'rm -rf "$d"' EXIT
sed -n '/F1TCAM-PURO-INICIO/,/F1TCAM-PURO-FIN/p' "$raiz/src/f1_overrides.cpp" > "$d/tcam-puro.inc"
cp "$raiz/scripts/probar-tcam.cpp" "$d/"
cat > "$d/c.cmd" <<EOF
@call "$(cygpath -w "$raiz/entorno.cmd")" >nul
@cd /d "$(cygpath -w "$d")"
@cl /nologo /std:c++17 /EHsc /W4 probar-tcam.cpp >"%~dp0compilar.log" || (type "%~dp0compilar.log" & exit /b 2)
@"%~dp0probar-tcam.exe"
EOF
MSYS2_ARG_CONV_EXCL='*' cmd.exe /c "$(cygpath -w "$d/c.cmd")"
