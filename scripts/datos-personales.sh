# shellcheck shell=bash
# Lectura de las listas privadas y busqueda de datos personales, comun a scripts/exportar-publico.sh y
# scripts/revisar-paquete.sh (se carga con source; no se lanza solo). El que lo carga define antes de usarlo:
#   $raiz              la raiz del proyecto (las listas se leen de $raiz/<lista>);
#   no_valida <texto>  dice el fallo y sale (lista que falta o no valida);
#   fallo <texto>      dice el fallo, lo cuenta y sigue;
#   $temporal          una carpeta de usar y tirar fuera de lo que se revisa.

# grep sale con 2 si el patron no vale: no se puede tomar por "sin coincidencias".
patron_valido() { local r=0; printf '' | grep -E -e "$1" || r=$?; [ "$r" -le 1 ]; }
# valor <linea> <prefijo> <lista> <numero>: deja en $v lo que va tras "<prefijo>:", sin espacios delante; vacio no vale.
valor() {
    v="${1#"$2":}"; v="${v#"${v%%[![:space:]]*}"}"
    [ -n "$v" ] || no_valida "\"$2:\" sin valor en $3, linea $4."
}
# leer_lista <archivo> <prefijo>...: deja en $lineas las lineas que cuentan (sin CR ni espacios al principio y al final;
# sin # ni en blanco) y en $numeros su numero de linea. Formato comun de las dos listas: una linea que empieza por una
# palabra en minusculas seguida de ": " lleva un prefijo, que tiene que ser uno de los dados (una unidad como "J:" no
# es un prefijo). Cualquier espacio en blanco tras "prefijo:" (tab incluido) se deja como ": ", para que un tab no
# convierta la linea en un patron literal que nunca casa. Falla si el archivo no existe o si una linea lleva un prefijo
# desconocido.
leer_lista() {
    local archivo=$1 linea=0 l p conocido
    shift
    lineas=()
    numeros=()
    [ -f "$raiz/$archivo" ] \
        || no_valida "falta $archivo (lista privada que no se exporta; hace falta para exportar y para revisar el paquete)."
    while IFS= read -r l || [ -n "$l" ]; do
        linea=$((linea + 1))
        l="${l%$'\r'}"
        l="${l#"${l%%[![:space:]]*}"}"
        l="${l%"${l##*[![:space:]]}"}"
        case "$l" in "" | "#"*) continue ;; esac
        if [[ $l =~ ^([a-z]+):[[:space:]]+(.*)$ ]]; then
            l="${BASH_REMATCH[1]}: ${BASH_REMATCH[2]}"
            conocido=0
            for p in "$@"; do [ "${BASH_REMATCH[1]}" != "$p" ] || conocido=1; done
            [ "$conocido" = 1 ] || no_valida "prefijo desconocido \"${BASH_REMATCH[1]}:\" en $archivo, linea $linea."
        fi
        lineas+=("$l")
        numeros+=("$linea")
    done < "$raiz/$archivo"
}

# leer_personales <lista>: los patrones de datos personales (scripts/exportar-personales.txt), sin distinguir
# mayusculas: una ERE por linea para texto, UTF-16 y binarios, "texto: <ERE>" solo para texto y UTF-16, "binario: <ERE>"
# solo para binarios y "permitido: <ERE>" lo que se borra antes de buscar (en las lineas de texto y UTF-16 y en las de
# los binarios: enlaces y perfiles publicos, y cadenas de las DLL de terceros). Un patron no valido para grep -E (o
# para sed -E, los permitidos) hace fallar. Con -i no siempre se igualan mayusculas fuera del ASCII: una letra acentuada
# se escribe alli en las dos formas (en los binarios se busca byte a byte: el texto debe ir en UTF-8).
# Deja $personales y $personales_binario (las ERE juntas), $permitidos (el guion de sed) y, para nombrar el patron que
# casa, $patrones_texto/$patrones_binario (cada ERE) y $nombres_texto/$nombres_binario (su linea en la lista).
leer_personales() {
    local lista=$1 i l tipo
    personales=""
    personales_binario=""
    permitidos=""
    patrones_texto=()
    patrones_binario=()
    nombres_texto=()
    nombres_binario=()
    sep=$'\001'
    leer_lista "$lista" texto binario permitido
    for i in "${!lineas[@]}"; do
        l="${lineas[$i]}"
        tipo=ambos
        case "$l" in
            "texto: "* | texto:) tipo=texto; valor "$l" texto "$lista" "${numeros[$i]}"; l="$v" ;;
            "binario: "* | binario:) tipo=binario; valor "$l" binario "$lista" "${numeros[$i]}"; l="$v" ;;
            "permitido: "* | permitido:)
                tipo=permitido; valor "$l" permitido "$lista" "${numeros[$i]}"; l="$v" ;;
        esac
        if [ "$tipo" = permitido ]; then
            case "$l" in *"$sep"*) no_valida "patron no valido para sed -E en $lista, linea ${numeros[$i]}." ;; esac
            printf '' | sed -E "s$sep$l$sep${sep}gI" 2>/dev/null \
                || no_valida "patron no valido para sed -E en $lista, linea ${numeros[$i]}."
            permitidos+="s$sep$l$sep${sep}gI;"
            continue
        fi
        patron_valido "($l)" 2>/dev/null \
            || no_valida "patron no valido para grep -E en $lista, linea ${numeros[$i]}."
        if [ "$tipo" != binario ]; then
            personales+="${personales:+|}($l)"
            patrones_texto+=("$l")
            nombres_texto+=("${lineas[$i]}")
        fi
        if [ "$tipo" != texto ]; then
            personales_binario+="${personales_binario:+|}($l)"
            patrones_binario+=("$l")
            nombres_binario+=("${lineas[$i]}")
        fi
    done
    [ -n "$personales" ] || no_valida "$lista no tiene ningun patron para texto."
    [ -n "$personales_binario" ] || no_valida "$lista no tiene ningun patron para binarios."
    for l in "$personales" "$personales_binario"; do
        patron_valido "$l" || no_valida "patron de datos personales no valido"
    done
}

# Datos personales en lineas de texto, sin lo permitido.
buscar_personales() { sed -E "$permitidos" | grep -i -E "$personales"; }
# grep_personales <salida> <grep...>: deja las lineas en <salida>; un 2 de grep (no pudo leer) es un fallo, no "limpio".
grep_personales() {
    local salida=$1 r=0
    shift
    "$@" > "$salida" || r=$?
    [ "$r" -le 1 ] || fallo "grep no pudo buscar datos personales (codigo $r): ${*: -1}"
}
# nombrar_patrones <texto|binario> <archivo>: dice cada patron de la lista que casa en las lineas de <archivo>.
nombrar_patrones() {
    local -n patrones="patrones_$1" nombres="nombres_$1"
    local i
    for i in "${!patrones[@]}"; do
        if grep -a -q -i -E "(${patrones[$i]})" "$2"; then echo "  patron: ${nombres[$i]}" >&2; fi
    done
}

# revisar_personales [etiqueta]: busca los datos personales (patrones de leer_personales) en todo lo que hay en la
# carpeta actual: archivos de texto, texto en UTF-16 (con o sin BOM) y binarios (tal cual y sin los bytes 0, para el
# texto UTF-16 de dentro). Cada hallazgo es un fallo que nombra el archivo y el patron. Con etiqueta, los archivos se
# nombran "<etiqueta>: <ruta>" (p. ej. el zip del que salen); sin ella, "./<ruta>".
revisar_personales() {
    local etiqueta=${1:-} archivo bom codificacion coincidencias
    mostrar() { if [ -n "$etiqueta" ]; then echo "$etiqueta: ${1#./}"; else echo "$1"; fi; }
    grep_personales "$temporal/coinciden" grep -r -I -n -i -E "$personales" .
    coincidencias="$(buscar_personales < "$temporal/coinciden" || true)"
    if [ -n "$coincidencias" ]; then
        fallo "datos personales en archivos de texto:"
        while IFS= read -r archivo; do mostrar "$archivo"; done <<< "$coincidencias" >&2
        printf '%s\n' "$coincidencias" > "$temporal/quedan"
        nombrar_patrones texto "$temporal/quedan"
    fi
    # Los que grep toma por binarios: texto en UTF-16 (con o sin BOM, .ps1/.iss/.rc guardados asi) o binarios de verdad.
    while IFS= read -r -d '' archivo; do
        [ -s "$archivo" ] || continue
        bom="$(head -c 2 "$archivo" | od -An -tx1 | tr -d ' \n')"
        case "$bom" in
            fffe | feff) codificacion=UTF-16 ;;
            *) codificacion=UTF-16LE ;;
        esac
        if iconv -f "$codificacion" -t UTF-8 "$archivo" > "$temporal/texto" 2>/dev/null && grep -I -q . "$temporal/texto"; then
            grep_personales "$temporal/coinciden" grep -n -i -E "$personales" "$temporal/texto"
            coincidencias="$(buscar_personales < "$temporal/coinciden" || true)"
            if [ -n "$coincidencias" ]; then
                fallo "datos personales en texto UTF-16: $(mostrar "$archivo")"
                echo "$coincidencias" >&2
                printf '%s\n' "$coincidencias" > "$temporal/quedan"
                nombrar_patrones texto "$temporal/quedan"
            fi
        else
            # Las lineas (hasta cada byte 10) que casan, tal cual y sin los bytes 0, menos lo permitido (byte a byte).
            grep_personales "$temporal/coinciden" grep -a -i -E "$personales_binario" "$archivo"
            tr -d '\000' < "$archivo" > "$temporal/sin-nul"
            grep_personales "$temporal/coinciden-sin-nul" grep -a -i -E "$personales_binario" "$temporal/sin-nul"
            cat "$temporal/coinciden" "$temporal/coinciden-sin-nul" | LC_ALL=C sed -E "$permitidos" > "$temporal/quedan"
            grep_personales "$temporal/coinciden" grep -a -c -i -E "$personales_binario" "$temporal/quedan"
            if [ "$(cat "$temporal/coinciden")" != 0 ]; then
                fallo "datos personales en binario: $(mostrar "$archivo")"
                nombrar_patrones binario "$temporal/quedan"
            fi
        fi
    done < <(grep -r -I -L -Z . . || true)
}
