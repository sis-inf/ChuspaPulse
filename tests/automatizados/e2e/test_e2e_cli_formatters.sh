#!/usr/bin/env bash
# Prueba E2E de linea de comandos de chuspapulse: --help, --version,
# --once en los 4 formatos (json, csv, prometheus, text) y un flag invalido.
# Uso: test_e2e_cli_formatters.sh [ruta-al-binario]
set -euo pipefail

BIN="${1:-./build/bin/chuspapulse}"

if [[ ! -x "$BIN" ]]; then
    echo "FAIL: binario no encontrado o sin permiso de ejecucion: $BIN" >&2
    exit 1
fi

fallos=0

fallar() {
    echo "FAIL: $1" >&2
    fallos=$((fallos + 1))
}

ok() {
    echo "OK:   $1"
}

# Valida JSON con jq o, si no existe, con python3/python.
json_valido() {
    if command -v jq >/dev/null 2>&1; then
        jq . >/dev/null 2>&1
    elif command -v python3 >/dev/null 2>&1 && python3 -c "" >/dev/null 2>&1; then
        python3 -m json.tool >/dev/null 2>&1
    elif command -v python >/dev/null 2>&1; then
        python -m json.tool >/dev/null 2>&1
    else
        echo "FAIL: se necesita jq o python para validar JSON" >&2
        return 1
    fi
}

# --help: codigo 0 y salida con "Uso"
if salida=$("$BIN" --help 2>&1) && grep -q "Uso" <<<"$salida"; then
    ok "--help"
else
    fallar "--help debe salir con 0 e imprimir 'Uso'"
fi

# --version: codigo 0 y salida con "chuspapulse"
if salida=$("$BIN" --version 2>&1) && grep -q "chuspapulse" <<<"$salida"; then
    ok "--version"
else
    fallar "--version debe salir con 0 e imprimir 'chuspapulse'"
fi

# --once --format json: JSON valido
if salida=$("$BIN" --once --format json 2>/dev/null) && json_valido <<<"$salida"; then
    ok "--once --format json"
else
    fallar "--once --format json debe salir con 0 y producir JSON valido"
fi

# --once --format csv: no vacio y con al menos 2 lineas (cabecera + datos)
if salida=$("$BIN" --once --format csv 2>/dev/null) \
    && [[ -n "$salida" ]] \
    && [[ $(wc -l <<<"$salida") -ge 2 ]]; then
    ok "--once --format csv"
else
    fallar "--once --format csv debe salir con 0 y producir al menos 2 lineas"
fi

# --once --format prometheus: no vacio y con # HELP / # TYPE
if salida=$("$BIN" --once --format prometheus 2>/dev/null) \
    && [[ -n "$salida" ]] \
    && grep -q "^# HELP" <<<"$salida" \
    && grep -q "^# TYPE" <<<"$salida"; then
    ok "--once --format prometheus"
else
    fallar "--once --format prometheus debe salir con 0 y contener # HELP y # TYPE"
fi

# --once --format text: no vacio
if salida=$("$BIN" --once --format text 2>/dev/null) && [[ -n "$salida" ]]; then
    ok "--once --format text"
else
    fallar "--once --format text debe salir con 0 y no estar vacio"
fi

# Caso negativo: flag desconocido debe salir con codigo distinto de 0
if "$BIN" --flag-inexistente >/dev/null 2>&1; then
    fallar "un flag desconocido debe salir con codigo distinto de 0"
else
    ok "flag desconocido rechazado"
fi

if [[ $fallos -ne 0 ]]; then
    echo "Pruebas E2E fallidas: $fallos" >&2
    exit 1
fi

echo "Todas las pruebas E2E pasaron"
