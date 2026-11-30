#!/usr/bin/env bash
# Revisa que un paquete de F1 06 no lleve datos personales: los patrones de scripts/exportar-personales.txt (lista
# privada; su formato esta al principio de ese archivo) con la misma busqueda que scripts/exportar-publico.sh
# (scripts/datos-personales.sh): texto, texto en UTF-16 y binarios (.exe, .dll), quitando antes lo "permitido:"
# (enlaces publicos y cadenas de las DLL de terceros, como el diccionario de Brotli). Lo lanza scripts/empaquetar.ps1
# al terminar; tambien se puede lanzar a mano sobre un paquete ya hecho (solo lo lee).
# Cada argumento puede ser:
#   - un .zip (el portable): se extrae en una carpeta temporal;
#   - una carpeta (la del paquete, de la que sale el setup): se copia a la carpeta temporal, sin tocarla;
#   - otro archivo (p. ej. F1-06-Setup.exe): se revisa tal cual. El setup de Inno Setup lleva sus archivos
#     comprimidos: asi solo se ve lo que no va comprimido (cabecera, recursos); su contenido se revisa en la carpeta
#     de la que sale.
# Los .zip de dentro (licenses\fuente\, el codigo fuente que acompana a las DLL) se extraen y se revisan tambien.
# data\ (los archivos del disco del jugador, en el paquete con datos) no se revisa.
# Cada hallazgo dice el archivo ("<paquete>: <ruta dentro>") y el patron de la lista que casa.
# Uso (en Git Bash): bash scripts/revisar-paquete.sh <zip | carpeta | archivo>...
# Codigos de salida: 0 sin datos personales; 1 con datos personales, o uso, archivo o lista incorrectos.
set -euo pipefail

raiz="$(cd "$(dirname "$0")/.." && pwd)"
no_valida() {
    echo "FALLO: $*" >&2
    echo "Paquete NO revisado." >&2
    exit 1
}
[ -f "$raiz/scripts/datos-personales.sh" ] || no_valida "falta scripts/datos-personales.sh"
# shellcheck source=scripts/datos-personales.sh
source "$raiz/scripts/datos-personales.sh"

if [ $# -eq 0 ]; then
    echo "Uso: bash scripts/revisar-paquete.sh <zip | carpeta | archivo>..." >&2
    exit 1
fi
# Rutas de Windows (T:\... o T:/..., como las pasa empaquetar.ps1) a las de Git Bash: tar toma "T:" por un servidor.
rutas=()
for a in "$@"; do
    [ -e "$a" ] || no_valida "no existe $a"
    if command -v cygpath > /dev/null; then a="$(cygpath -u "$a")"; fi
    rutas+=("$a")
done
set -- "${rutas[@]}"
leer_personales scripts/exportar-personales.txt

temporal="$(mktemp -d)"
trap 'rm -rf "$temporal"' EXIT
fallos=0
fallo() { echo "FALLO: $*" >&2; fallos=$((fallos + 1)); }

# extraer_zips <carpeta>: extrae cada .zip de dentro en "<zip>.contenido/" (tambien los que salgan de esos).
extraer_zips() {
    local z hay=1 r
    while [ "$hay" = 1 ]; do
        hay=0
        while IFS= read -r -d '' z; do
            [ ! -e "$z.contenido" ] || continue
            r=0
            unzip -q "$z" -d "$z.contenido" || r=$?
            [ "$r" -le 1 ] || no_valida "no se pudo extraer ${z#"$1"/} (dentro del paquete; unzip, codigo $r)"
            hay=1
        done < <(find "$1" -type f -iname '*.zip' -print0)
    done
}

origen="$(pwd)"
n=0
archivos=0
for a in "$@"; do
    n=$((n + 1))
    nombre="$(basename "$a")"
    carpeta="$temporal/paquete$n"
    mkdir "$carpeta"
    if [ -d "$a" ]; then
        # La carpeta del paquete, sin data\.
        tar -C "$(dirname "$a")" --exclude="$nombre/data" -cf - "$nombre" | tar -C "$carpeta" -xf - \
            || no_valida "no se pudo copiar $a"
    else
        case "${nombre,,}" in
            *.zip)
                # data\ es la de la raiz del paquete (F1-06/data/ o data/); -W: "*" no cruza "/". Un 1 de unzip es
                # solo un aviso.
                unzip -Z1 "$a" > "$temporal/entradas" || no_valida "no se pudo leer $a (unzip)"
                fuera=()
                if grep -q -E '^data/' "$temporal/entradas"; then fuera+=('data/**'); fi
                if grep -q -E '^[^/]+/data/' "$temporal/entradas"; then fuera+=('*/data/**'); fi
                [ "${#fuera[@]}" = 0 ] || fuera=(-x "${fuera[@]}")
                r=0
                unzip -q -W "$a" ${fuera[@]+"${fuera[@]}"} -d "$carpeta" || r=$?
                [ "$r" -le 1 ] || no_valida "no se pudo extraer $a (unzip, codigo $r)" ;;
            *) cp -- "$a" "$carpeta/" ;;
        esac
    fi
    extraer_zips "$carpeta"
    archivos=$((archivos + $(find "$carpeta" -type f | wc -l)))
    echo "Revisando $a"
    cd "$carpeta"
    revisar_personales "$nombre"
    cd "$origen"
done

if [ "$fallos" -gt 0 ]; then
    echo "Paquete NO valido: $fallos fallo(s) con datos personales (quitalos, o anade a scripts/exportar-personales.txt un \"permitido:\" si son de terceros)." >&2
    exit 1
fi
echo "Paquete sin datos personales: $archivos archivo(s) revisado(s)."
