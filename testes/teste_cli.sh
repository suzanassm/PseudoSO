#!/bin/sh
set -eu
binary=${1:-./build/dispatcher}
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT HUP INT TERM
"$binary" entradas/processes.txt entradas/file.txt entradas/string.txt > "$work/output"
grep -F 'D D D Y 0 Z Z Z E E' "$work/output"
grep -F 'P0 = 7 faltas de páginas' "$work/output"
grep -F 'P1 = 15 faltas de páginas' "$work/output"
# Valida o caminho real do main, argumentos e tratamento das três entradas.
if "$binary" > "$work/output" 2> "$work/error"; then exit 1; fi
grep -F 'Uso:' "$work/error"
for position in 1 2 3; do
    case "$position" in
        1) set -- "$work/missing" entradas/file.txt entradas/string.txt ;;
        2) set -- entradas/processes.txt "$work/missing" entradas/string.txt ;;
        3) set -- entradas/processes.txt entradas/file.txt "$work/missing" ;;
    esac
    if "$binary" "$@" > "$work/output" 2> "$work/error"; then exit 1; fi
    grep -F 'Erro:' "$work/error"
done
printf '0,1,1,1,2,0,0,0\n' > "$work/processes"
if "$binary" "$work/processes" entradas/file.txt entradas/string.txt > "$work/output" 2> "$work/error"; then exit 1; fi
grep -F 'linha 1:' "$work/error"
printf '1\n' > "$work/strings"
if "$binary" entradas/processes.txt entradas/file.txt "$work/strings" > "$work/output" 2> "$work/error"; then exit 1; fi
grep -F 'uma string de referência por processo' "$work/error"
printf '[OK] CLI: exemplo completo, argumentos e erros de entrada.\n'
