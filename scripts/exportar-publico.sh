#!/usr/bin/env bash
# Exporta la parte publica del proyecto a dist/F1-06-PC, la copia de trabajo del repositorio publico F1-06-PC.
# Solo sale una lista blanca revisada de archivos del repositorio (nunca lo que .gitignore deja fuera): archivo a
# archivo los .cmd de la raiz, .gitignore, README.md, LICENSE, .github/FUNDING.yml, config/recomp.toml,
# gpu/pgs_puente/, scripts/ y las capturas de docs/lanzamiento/img/; por tipo los .cpp y .h de src/ y los .patch de
# parches/. Para el servidor de Discord salen el workflow .github/workflows/discord.yml, la copia de sus herramientas
# (tools/discord/sync.py, discord_api.py y juegos.json: lo unico de tools/ que se publica) y sus textos
# (discord/known-issues.md y discord/anuncios/*.md). Nunca sale ningun dato del juego.
#
# Los archivos privados y los patrones de datos personales no estan en este script, que se publica: se leen de dos
# listas que no se exportan, scripts/exportar-privados.txt (rutas) y scripts/exportar-personales.txt (patrones); el
# formato de cada una esta al principio del archivo. Si falta alguna, o esta vacia, la exportacion falla (codigo 1)
# antes de tocar dist/. Un archivo nuevo en src/, parches/, gpu/, config/, scripts/, docs/, .github/, discord/ o
# tools/discord/ que no este en la lista blanca ni entre los privados hace fallar la exportacion: hay que revisarlo y
# anadirlo a una de las dos listas.
#
# La exportacion se monta en una carpeta temporal y se comprueba; falla (codigo 1, sin tocar dist/F1-06-PC) si
# encuentra archivos sin revisar, rutas excluidas, datos personales (tambien en UTF-16 y en el texto de los binarios,
# como los metadatos tEXt de un PNG; el texto comprimido de un PNG, zTXt/iTXt, no se mira), archivos de mas de 5 MB,
# datos del juego o un README.md que nombra notas privadas. Si todo esta bien sustituye el contenido de dist/F1-06-PC
# entero (sin restos de archivos borrados o renombrados) y conserva su .git, asi cada version es un commit nuevo encima
# del anterior.
#
# Despues comprueba la identidad con la que se hara el commit publico y falla (codigo 2, con la exportacion ya
# copiada) si no se ha elegido a proposito o si algun commit de dist/F1-06-PC tiene otro autor. Se elige con
#   F1_PUBLICO_NOMBRE="Nombre" F1_PUBLICO_EMAIL="<id>+<usuario>@users.noreply.github.com" bash scripts/exportar-publico.sh
# (el correo noreply esta en GitHub, Settings > Emails); se guarda en dist/F1-06-PC/.git/config y en las siguientes
# exportaciones basta si es un correo noreply de GitHub. No hace commit ni push: eso se hace a mano en dist/F1-06-PC.
#
# Uso (desde la raiz del proyecto, en Git Bash):
#   bash scripts/exportar-publico.sh             # exporta lo que hay en HEAD (git archive: solo lo que tiene commit)
#   bash scripts/exportar-publico.sh --trabajo   # exporta la carpeta tal como quedaria tras el proximo commit
#                                                # (cambios sin commit y archivos nuevos no ignorados incluidos)
set -euo pipefail

raiz="$(cd "$(dirname "$0")/.." && pwd)"
destino="$raiz/dist/F1-06-PC"

origen=HEAD
case "${1:-}" in
    "") ;;
    --trabajo) origen="carpeta de trabajo" ;;
    *) echo "Uso: bash scripts/exportar-publico.sh [--trabajo]" >&2; exit 1 ;;
esac

# Lista blanca revisada, archivo a archivo. Un archivo de la lista que no exista no es un fallo.
revisados=(
    .gitignore README.md CHANGELOG.md LICENSE .github/FUNDING.yml .github/workflows/discord.yml
    compilar-ps2recomp.cmd compilar-runner.cmd ejecutar.cmd entorno.cmd recompilar.cmd
    config/recomp.toml
    gpu/pgs_puente/CMakeLists.txt gpu/pgs_puente/LICENSE.txt gpu/pgs_puente/compilar.cmd
    gpu/pgs_puente/compose_circuits.comp gpu/pgs_puente/pgs_puente.cpp gpu/pgs_puente/pgs_puente.h
    gpu/pgs_puente/pgs_readback_ring.h
    gpu/pgs_puente/parches-pgs/0001-salida-4x.patch gpu/pgs_puente/parches-pgs/README.md
    docs/lanzamiento/img/cockpit-hud.png docs/lanzamiento/img/cockpit-start-lights.png
    docs/lanzamiento/img/grid-22-cars-aerial.png docs/lanzamiento/img/menu-pc-graphics.png
    docs/lanzamiento/img/replay-tv-camera.png docs/lanzamiento/img/cabecera-readme.png
    docs/lanzamiento/img/v113-modo-foto-barra-hockenheim-peloton-x4.png docs/lanzamiento/img/v113-montreal-varios-horquilla-x4.png
    docs/lanzamiento/img/v113-repeticion-barra-montreal-honda-x4.png docs/lanzamiento/img/v112-semaforo-cabina-x4-doble.png
    docs/lanzamiento/img/v112-monaco-ferrari-horquilla-x4.png docs/lanzamiento/img/v112-menu-pc-graphics.png
    scripts/ab_ciclos.py scripts/ab_diagnostico.py scripts/ab_resumen.py scripts/bft_decodificar.py
    scripts/buscar_valor.py scripts/capturar-ventana.ps1 scripts/carrera-directa.ps1 scripts/cazar-cuelgue.ps1
    scripts/comparar_partidas.py scripts/comprobar-recomplauncher.py scripts/datos-personales.sh scripts/iop-t3-correr.ps1
    scripts/paquete/recomplauncher.json scripts/paquete/version.txt docs/recomplauncher/developer-docs.md
    scripts/desfase-lineas.ps1 scripts/ee_xref.py scripts/elf_ps2.py
    scripts/empaquetar.ps1 scripts/entradas_datos.py scripts/explorar.ps1 scripts/exportar-publico.sh
    scripts/filtrar_diff.py scripts/funciones_sin_optimizar.py scripts/gif_decodificar.py scripts/hacer-icono.ps1
    scripts/hacer-imagen-instalador.ps1 scripts/hacer-parche.sh scripts/instalador/F1-06.iss scripts/irx_importa.py
    scripts/iso_ps2.py scripts/jit_desensamblar.py scripts/jit_mapa.py scripts/leer-consola.ps1 scripts/lua50_ram.py
    scripts/lua_volcados.py scripts/medir-carrera.ps1 scripts/medir-menus.ps1 scripts/mips_dis.py scripts/mosaico.ps1
    scripts/obtener-parallel-gs.ps1 scripts/pct_decodificar.py scripts/perfil.cpp scripts/pgs-reproducir.ps1
    scripts/pila.cpp scripts/probar-circuitos.ps1 scripts/probar-modo.ps1 scripts/revisar-paquete.sh
    scripts/probar-controles.cpp scripts/probar-controles.sh scripts/probar-red.ps1 scripts/prueba_ipu.cpp scripts/prueba_tablas_gs.cpp scripts/prueba_vu1.cmd
    scripts/probar-contextos.cpp scripts/probar-contextos.sh scripts/prueba_sonda_p0.cpp scripts/prueba_sonda_solape.cpp
    scripts/prueba_vblank_elastico.cpp
    scripts/probar-camara.cpp scripts/probar-camara.sh scripts/probar-tcam.cpp scripts/probar-tcam.sh
    scripts/prueba_vu1.cpp scripts/recortar.ps1 scripts/simbolizar.ps1 scripts/tanda-tarjeta.ps1 scripts/teclas.ps1 scripts/vu_dis.py
    scripts/wav_chasquidos.py scripts/wav_comparar.py scripts/wav_niveles.py scripts/wav_recortar.py
    scripts/wav_vs_pss.py
    tools/discord/sync.py tools/discord/discord_api.py tools/discord/juegos.json
    discord/known-issues.md
)
declare -A es_revisado
for f in "${revisados[@]}"; do es_revisado[$f]=1; done

no_valida() {
    echo "FALLO: $*" >&2
    echo "Exportacion NO valida. dist/F1-06-PC no se ha tocado." >&2
    exit 1
}
# Lectura de las listas y busqueda de datos personales: comun con scripts/revisar-paquete.sh (el paquete).
[ -f "$raiz/scripts/datos-personales.sh" ] || no_valida "falta scripts/datos-personales.sh"
# shellcheck source=scripts/datos-personales.sh
source "$raiz/scripts/datos-personales.sh"
# sin_barra <ruta>: deja en $ruta la ruta sin "/" al final si no lleva comodines (* ? [): "carpeta/" cubre lo mismo que "carpeta".
sin_barra() {
    ruta=$1
    case "$ruta" in *[*?[]*) return ;; esac
    while [ "${ruta%/}" != "$ruta" ]; do ruta="${ruta%/}"; done
}

# Archivos privados (scripts/exportar-privados.txt): rutas o patrones de shell (privados), "excluida: <ruta>" (solo
# no puede aparecer en lo exportado) y "nota: <ERE>" (notas que el README.md no puede nombrar). Una ruta sin comodines
# cubre esa ruta y todo lo que tiene dentro, con o sin "/" al final. Las dos listas son privadas siempre, aunque no se
# nombren a si mismas.
lista_privados=scripts/exportar-privados.txt
lista_personales=scripts/exportar-personales.txt
privados_rutas=("$lista_privados" "$lista_personales")
excluidas_privadas=("$lista_privados" "$lista_personales")
notas=""
leer_lista "$lista_privados" excluida nota
[ "${#lineas[@]}" -gt 0 ] || no_valida "$lista_privados no tiene ninguna ruta."
for i in "${!lineas[@]}"; do
    l="${lineas[$i]}"
    case "$l" in
        "excluida: "* | excluida:)
            valor "$l" excluida "$lista_privados" "${numeros[$i]}"
            sin_barra "$v"; excluidas_privadas+=("$ruta") ;;
        "nota: "* | nota:)
            valor "$l" nota "$lista_privados" "${numeros[$i]}"
            patron_valido "($v)" 2>/dev/null \
                || no_valida "patron no valido para grep -E en $lista_privados, linea ${numeros[$i]}."
            notas+="${notas:+|}($v)" ;;
        *)
            sin_barra "$l"
            privados_rutas+=("$ruta")
            case "$ruta" in *[*?[]*) ;; *) excluidas_privadas+=("$ruta") ;; esac ;;
    esac
done
# coincide <ruta> <ruta o patron>: la ruta es esa, casa con el patron o esta dentro de esa carpeta.
coincide() {
    # shellcheck disable=SC2053 # el patron va sin comillas a proposito
    [[ $1 == $2 || $1 == $2/* ]]
}

# Datos personales (scripts/exportar-personales.txt): formato y busqueda en scripts/datos-personales.sh.
leer_personales "$lista_personales"

# Deja en $clase si un archivo del repositorio es publico, privado, sin revisar (en una carpeta publicada pero en
# ninguna lista) o queda fuera sin mas (el resto del repositorio).
clasificar() {
    if [ -n "${es_revisado[$1]:-}" ]; then clase=publico; return; fi
    case "$1" in
        discord/anuncios/*/*) clase=sin-revisar; return ;;
        src/*.cpp | src/*.h | parches/*.patch | discord/anuncios/*.md) clase=publico; return ;;
    esac
    local p
    for p in "${privados_rutas[@]}"; do
        if coincide "$1" "$p"; then clase=privado; return; fi
    done
    case "$1" in
        src/* | parches/* | gpu/* | config/* | scripts/* | docs/* | .github/* | discord/* | tools/discord/*)
            clase=sin-revisar ;;
        # Un archivo nuevo en la raiz (p. ej. otro .cmd) hay que revisarlo, no dejarlo fuera sin avisar.
        */*) clase=fuera ;;
        *.md) clase=fuera ;;
        *) clase=sin-revisar ;;
    esac
}

case "$destino" in
    "$raiz"/dist/F1-06-PC) ;;
    *) echo "Destino inesperado: $destino" >&2; exit 1 ;;
esac
mkdir -p "$raiz/dist"
temporal="$(mktemp -d "$raiz/dist/.exportando-XXXXXX")"
trap 'rm -rf "$temporal"' EXIT
arbol="$temporal/arbol"
mkdir "$arbol"

fallos=0
fallo() { echo "FALLO: $*" >&2; fallos=$((fallos + 1)); }

# Listas de git separadas por NUL: los nombres con espacios o no ASCII no salen entre comillas.
git -C "$raiz" ls-tree -r -z --name-only HEAD > "$temporal/en-head"
declare -A en_head cambiado
while IFS= read -r -d '' f; do en_head[$f]=1; done < "$temporal/en-head"
if [ "$origen" = HEAD ]; then
    cp "$temporal/en-head" "$temporal/archivos"
else
    # Lo que quedaria tras el proximo commit: el indice y los nuevos sin ignorar, menos lo borrado en la carpeta. Los
    # que no cambian salen de HEAD tal cual (algunas copias de trabajo tienen CRLF y el commit no).
    git -C "$raiz" ls-files -z --cached --others --exclude-standard > "$temporal/archivos"
    git -C "$raiz" diff -z --name-only --no-renames HEAD > "$temporal/cambiados"
    while IFS= read -r -d '' f; do cambiado[$f]=1; done < "$temporal/cambiados"
fi

de_head=()
de_carpeta=()
sin_revisar=()
while IFS= read -r -d '' f; do
    if [ "$origen" != HEAD ] && [ ! -f "$raiz/$f" ]; then continue; fi
    clasificar "$f"
    case "$clase" in
        publico)
            if [ "$origen" = HEAD ] || { [ -n "${en_head[$f]:-}" ] && [ -z "${cambiado[$f]:-}" ]; }; then
                de_head+=("$f")
            else
                de_carpeta+=("$f")
            fi ;;
        sin-revisar) sin_revisar+=("$f") ;;
    esac
done < "$temporal/archivos"

if [ "${#de_head[@]}" -gt 0 ]; then
    # Por tandas (xargs) para no pasar del limite de la linea de ordenes de Windows.
    printf '%s\0' "${de_head[@]}" | xargs -0 bash -c 'set -o pipefail; arbol=$1; shift
        git -C "$0" --literal-pathspecs archive --format=tar HEAD -- "$@" | tar -x -C "$arbol"' "$raiz" "$arbol" \
        || { echo "No se pudo extraer HEAD" >&2; exit 1; }
fi
for f in ${de_carpeta[@]+"${de_carpeta[@]}"}; do
    case "$f" in */*) mkdir -p "$arbol/${f%/*}" ;; esac
    cp -- "$raiz/$f" "$arbol/$f"
done
for f in ${sin_revisar[@]+"${sin_revisar[@]}"}; do
    fallo "archivo sin revisar (anadelo a la lista blanca de scripts/exportar-publico.sh o a $lista_privados): $f"
done

# Comprobaciones, sobre la carpeta temporal.
cd "$arbol"

excluidas=(juego mc0 mc1 datos data build third_party)
for ruta in "${excluidas[@]}"; do
    [ ! -e "$ruta" ] || fallo "ruta excluida presente: $ruta"
done
# Las rutas excluidas de la lista privada: ninguna ruta exportada (archivo o carpeta) puede coincidir.
exportadas=()
while IFS= read -r -d '' f; do exportadas+=("${f#./}"); done < <(find . -mindepth 1 -print0)
for ruta in "${excluidas_privadas[@]}"; do
    for f in ${exportadas[@]+"${exportadas[@]}"}; do
        if coincide "$f" "$ruta"; then fallo "ruta excluida presente: $ruta"; break; fi
    done
done
# tools/ (herramientas portables) tambien esta excluida, salvo la copia de las herramientas de Discord.
if [ -e tools ]; then
    otras_tools="$(find tools -mindepth 1 ! -path tools/discord ! -path tools/discord/sync.py \
        ! -path tools/discord/discord_api.py ! -path tools/discord/juegos.json -print)"
    [ -z "$otras_tools" ] || fallo "ruta excluida presente en tools/:"$'\n'"$otras_tools"
fi

# Datos personales, con los patrones leidos al principio (texto, UTF-16 y binarios).
revisar_personales

grandes="$(find . -type f -size +5242880c -print)"
[ -z "$grandes" ] || fallo "archivos de mas de 5 MB:"$'\n'"$grandes"

juego="$(find . \( -iname '*.iso' -o -iname '*.wad' -o -iname '*.elf' -o -iname '*.irx' -o -iname '*.pss' \
    -o -iname '*.bin' -o -iname 'SCES_*' -o -iname 'prod.keys' -o -iname 'mc0' -o -iname 'mc1' -o -iname 'datos' -o -iname 'data' \) \
    -print)"
[ -z "$juego" ] || fallo "datos del juego:"$'\n'"$juego"

# Notas privadas ("nota:" de la lista privada): el README.md no puede nombrarlas; en el resto, solo un aviso.
if [ -n "$notas" ]; then
    if [ -f README.md ] && grep -n -E "$notas" README.md >&2; then fallo "README.md nombra archivos privados"; fi
    menciones="$(grep -r -I -l -E "$notas" . | grep -v '^\./README\.md$' || true)"
    if [ -n "$menciones" ]; then
        echo "Aviso: comentarios que nombran notas privadas (no se publican; no es un fallo):" >&2
        echo "$menciones" | sed 's/^/  /' >&2
    fi
fi

archivos="$(find . -type f | wc -l)"
tamano="$(du -sh . | cut -f1)"
echo "Archivos: $archivos; tamano: $tamano"
if [ "$fallos" -gt 0 ]; then
    echo "Exportacion NO valida: $fallos fallo(s). dist/F1-06-PC no se ha tocado." >&2
    exit 1
fi

# Sustituir el contenido de la exportacion anterior, menos su .git.
cd "$raiz"
mkdir -p "$destino"
find "$destino" -mindepth 1 -maxdepth 1 ! -name .git -exec rm -rf {} +
find "$arbol" -mindepth 1 -maxdepth 1 -exec mv -t "$destino" {} +
echo "Exportado ($origen) a $destino"
echo "Comprobaciones superadas."

# Identidad del commit publico: nunca la del repositorio de trabajo sin mas.
nombre="${F1_PUBLICO_NOMBRE:-}"
correo="${F1_PUBLICO_EMAIL:-}"
identidad=0
como="Elige la identidad publica: F1_PUBLICO_NOMBRE=\"Nombre\" F1_PUBLICO_EMAIL=\"<id>+<usuario>@users.noreply.github.com\" bash scripts/exportar-publico.sh (el correo noreply esta en GitHub, Settings > Emails)."
if [ -n "$nombre$correo" ] && { [ -z "$nombre" ] || [ -z "$correo" ]; }; then
    echo "FALLO: hay que dar F1_PUBLICO_NOMBRE y F1_PUBLICO_EMAIL juntos." >&2
    identidad=1
elif [ -n "$nombre" ]; then
    if [ -d "$destino/.git" ]; then
        git -C "$destino" config --local user.name "$nombre"
        git -C "$destino" config --local user.email "$correo"
    fi
elif [ -d "$destino/.git" ]; then
    nombre="$(git -C "$destino" config --local user.name || true)"
    correo="$(git -C "$destino" config --local user.email || true)"
    case "$correo" in
        *@users.noreply.github.com) ;;
        *)
            echo "FALLO: la identidad de dist/F1-06-PC/.git (\"$nombre <$correo>\") no es un correo noreply de GitHub" \
                 "ni se ha elegido con F1_PUBLICO_NOMBRE/F1_PUBLICO_EMAIL; puede ser la copiada del repositorio de trabajo." >&2
            identidad=1 ;;
    esac
else
    echo "FALLO: falta la identidad del commit publico (F1_PUBLICO_NOMBRE y F1_PUBLICO_EMAIL)." >&2
    identidad=1
fi
if [ "$identidad" = 0 ]; then
    echo "Identidad del repositorio publico: $nombre <$correo>"
    if [ ! -d "$destino/.git" ]; then
        echo "Aviso: dist/F1-06-PC aun no tiene .git; tras git init vuelve a exportar con la identidad para guardarla." >&2
    elif git -C "$destino" rev-parse -q --verify HEAD > /dev/null; then
        otros=""
        while IFS=$'\t' read -r h an ae cn ce; do
            if [ "$an" != "$nombre" ] || [ "$ae" != "$correo" ] || [ "$cn" != "$nombre" ] || [ "$ce" != "$correo" ]; then
                otros+="  $h autor $an <$ae>, committer $cn <$ce>"$'\n'
            fi
        done < <(git -C "$destino" log --format='%h%x09%an%x09%ae%x09%cn%x09%ce')
        if [ -n "$otros" ]; then
            echo "FALLO: commits de dist/F1-06-PC con otra identidad:" >&2
            printf '%s' "$otros" >&2
            echo "Corrigelo antes de subirlo (con un solo commit): git -C dist/F1-06-PC commit --amend --reset-author --no-edit" >&2
            identidad=1
        fi
    fi
fi
if [ "$identidad" != 0 ]; then
    echo "$como" >&2
    echo "La exportacion es valida y esta copiada, pero no hagas commit ni push hasta arreglar la identidad." >&2
    exit 2
fi
