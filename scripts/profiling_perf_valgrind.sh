#!/usr/bin/env bash
#
# profiling_perf_valgrind.sh
# Mide el consumo de CPU con perf y el pico de memoria heap con Valgrind
# Massif para el agente ChuspaPulse.
#
# El agente se ejecuta en modo daemon durante una ventana configurable y, al
# terminar, se le envía SIGINT para que cierre de forma ordenada. Los
# artefactos generados (perf.data, massif.out, reportes y resumen) quedan en
# un directorio temporal que se imprime al final.
#
# Uso:
#   ./scripts/profiling_perf_valgrind.sh --mode massif --segundos 30
#   ./scripts/profiling_perf_valgrind.sh --mode perf   --segundos 30
#
# Requisitos: bash, coreutils, el binario de ChuspaPulse compilado y la
# herramienta del modo seleccionado (valgrind o perf).

set -euo pipefail

# Mantener un formato numérico estable (punto decimal) al usar awk.
export LC_ALL=C

# Al lanzar un proceso en segundo plano, bash puede dejar SIGINT ignorado.
# Si coreutils lo soporta, se restablece la acción por defecto antes de exec
# para garantizar que el SIGINT llegue al perfilador y a ChuspaPulse.
RESET_SENALES=0
if env --default-signal=INT true >/dev/null 2>&1; then
    RESET_SENALES=1
fi

readonly SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
readonly REPO_ROOT="$(cd -- "$SCRIPT_DIR/.." && pwd)"
readonly SEGUNDOS_POR_DEFECTO=30
readonly SEGUNDOS_MAXIMO=86400

MODO="massif"
SEGUNDOS="$SEGUNDOS_POR_DEFECTO"
BINARIO_CLI=""

uso() {
    cat <<EOF
Uso: $0 [OPCIONES]

Perfila ChuspaPulse durante una ventana de tiempo y genera un resumen del
pico de memoria y del consumo de CPU.

Opciones:
  --mode massif|perf   Herramienta de profiling (por defecto: massif).
                       massif: mide el pico de heap con Valgrind Massif.
                       perf:   captura un perfil de CPU con perf record.
  --segundos N         Duración de la medición en segundos (por defecto: $SEGUNDOS_POR_DEFECTO).
                       Debe ser un entero entre 1 y $SEGUNDOS_MAXIMO.
  --binario RUTA       Binario de ChuspaPulse a perfilar.
                       Por defecto se busca CHUSPAPULSE_BIN,
                       build/bin/chuspapulse, ./chuspapulse y, por último,
                       chuspapulse en PATH.
  -h, --help           Muestra esta ayuda.

Ejemplos:
  sudo $0 --mode perf --segundos 30
  $0 --mode massif --segundos 60

Notas:
  - Al finalizar la ventana se envía SIGINT al proceso para que ChuspaPulse
    cierre de forma limpia.
  - perf puede requerir privilegios o un valor de kernel.perf_event_paranoid
    menor o igual a 1.
  - El agente se ejecuta en un directorio temporal para no escribir la base
    de datos ni otros archivos dentro del repositorio.
  - Los resultados quedan en un directorio temporal y no se borran.
EOF
}

error_opcion() {
    printf 'Error: %s\n' "$1" >&2
    printf 'Use --help para ver las opciones disponibles.\n' >&2
    exit 2
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --mode)
            if [[ $# -lt 2 ]]; then
                error_opcion "--mode requiere un valor: massif o perf."
            fi
            MODO="$2"
            shift
            ;;
        --mode=*)
            MODO="${1#*=}"
            ;;
        --segundos)
            if [[ $# -lt 2 ]]; then
                error_opcion "--segundos requiere un número entero."
            fi
            SEGUNDOS="$2"
            shift
            ;;
        --segundos=*)
            SEGUNDOS="${1#*=}"
            ;;
        --binario|--binary)
            if [[ $# -lt 2 ]]; then
                error_opcion "$1 requiere una ruta."
            fi
            BINARIO_CLI="$2"
            shift
            ;;
        --binario=*|--binary=*)
            BINARIO_CLI="${1#*=}"
            ;;
        -h|--help)
            uso
            exit 0
            ;;
        *)
            error_opcion "opción desconocida: $1"
            ;;
    esac
    shift
done

case "$MODO" in
    massif|perf)
        ;;
    *)
        error_opcion "--mode debe ser 'massif' o 'perf' (recibido: '$MODO')."
        ;;
esac

if [[ ! "$SEGUNDOS" =~ ^[1-9][0-9]*$ ]]; then
    error_opcion "--segundos debe ser un entero positivo (recibido: '$SEGUNDOS')."
fi
if (( SEGUNDOS > SEGUNDOS_MAXIMO )); then
    error_opcion "--segundos no puede superar $SEGUNDOS_MAXIMO (recibido: '$SEGUNDOS')."
fi

# ---------------------------------------------------------------------------
# Validación de herramientas
# ---------------------------------------------------------------------------

FALTA_VALGRIND=0
FALTA_PERF=0
command -v valgrind >/dev/null 2>&1 || FALTA_VALGRIND=1
command -v perf >/dev/null 2>&1 || FALTA_PERF=1

if [[ "$MODO" == "massif" && "$FALTA_VALGRIND" -eq 1 ]]; then
    printf 'Error: valgrind no está instalado o no se encuentra en PATH.\n' >&2
    printf 'Instálelo con el gestor de paquetes de su distribución, por ejemplo:\n' >&2
    printf '  sudo apt install valgrind\n' >&2
    exit 1
fi

if [[ "$MODO" == "perf" && "$FALTA_PERF" -eq 1 ]]; then
    printf 'Error: perf no está instalado o no se encuentra en PATH.\n' >&2
    printf 'En Debian/Ubuntu instálelo con:\n' >&2
    printf '  sudo apt install linux-tools-common linux-tools-%s\n' "$(uname -r)" >&2
    printf 'En otras distribuciones instale el paquete que provee "perf".\n' >&2
    exit 1
fi

if [[ "$MODO" == "massif" && "$FALTA_PERF" -eq 1 ]]; then
    printf 'Aviso: perf no está instalado; solo se medirá memoria con Massif.\n' >&2
fi
if [[ "$MODO" == "perf" && "$FALTA_VALGRIND" -eq 1 ]]; then
    printf 'Aviso: valgrind no está instalado; solo se medirá CPU con perf.\n' >&2
fi

if [[ "$MODO" == "perf" ]]; then
    PARANOID="$(sysctl -n kernel.perf_event_paranoid 2>/dev/null || true)"
    if [[ "$PARANOID" =~ ^[0-9]+$ ]] && (( PARANOID > 1 )); then
        printf 'Aviso: kernel.perf_event_paranoid=%s. perf puede requerir sudo o un valor <= 1.\n' \
            "$PARANOID" >&2
    fi
fi

# ---------------------------------------------------------------------------
# Localización del binario
# ---------------------------------------------------------------------------

resolver_binario() {
    local candidato

    if [[ -n "$BINARIO_CLI" ]]; then
        if [[ -x "$BINARIO_CLI" ]]; then
            printf '%s\n' "$BINARIO_CLI"
            return 0
        fi
        printf 'Error: el binario indicado no existe o no es ejecutable: %s\n' \
            "$BINARIO_CLI" >&2
        return 1
    fi

    if [[ -n "${CHUSPAPULSE_BIN:-}" ]]; then
        if [[ -x "$CHUSPAPULSE_BIN" ]]; then
            printf '%s\n' "$CHUSPAPULSE_BIN"
            return 0
        fi
        printf 'Error: CHUSPAPULSE_BIN no apunta a un ejecutable: %s\n' \
            "$CHUSPAPULSE_BIN" >&2
        return 1
    fi

    for candidato in "$REPO_ROOT/build/bin/chuspapulse" "$REPO_ROOT/chuspapulse"; do
        if [[ -x "$candidato" ]]; then
            printf '%s\n' "$candidato"
            return 0
        fi
    done

    if command -v chuspapulse >/dev/null 2>&1; then
        command -v chuspapulse
        return 0
    fi

    printf 'Error: no se encontró el binario de ChuspaPulse.\n' >&2
    printf 'Compile el proyecto con:\n' >&2
    printf '  cmake -S . -B build && cmake --build build\n' >&2
    printf 'o indique otra ruta con --binario.\n' >&2
    return 1
}

ruta_absoluta() {
    local ruta="$1"
    printf '%s/%s\n' \
        "$(cd -- "$(dirname -- "$ruta")" && pwd)" \
        "$(basename -- "$ruta")"
}

BINARIO_ENTRADA="$(resolver_binario)" || exit 1
BINARIO="$(ruta_absoluta "$BINARIO_ENTRADA")"
BINARIO_REAL="$(readlink -f "$BINARIO" 2>/dev/null || true)"
[[ -n "$BINARIO_REAL" ]] || BINARIO_REAL="$BINARIO"

# ---------------------------------------------------------------------------
# Preparación del entorno aislado y los artefactos
# ---------------------------------------------------------------------------

WORKDIR="$(mktemp -d "${TMPDIR:-/tmp}/chuspapulse-profiling.XXXXXX")"
APP_DIR="$WORKDIR/app"
mkdir -p "$APP_DIR"

MASSIF_OUT="$WORKDIR/massif.out"
VALGRIND_LOG="$WORKDIR/valgrind.log"
APP_LOG="$WORKDIR/chuspapulse.log"
PERF_DATA="$WORKDIR/perf.data"
PERF_LOG="$WORKDIR/perf.log"
PERF_REPORT="$WORKDIR/perf-report.txt"
PERF_REPORT_ERR="$WORKDIR/perf-report.err"
RESUMEN="$WORKDIR/resumen.txt"

# Aislar la base de datos y el servidor HTTP del entorno real.
export CHUSPAPULSE_STORAGE_RUTA_DB="$APP_DIR/chuspapulse.db"
export CHUSPAPULSE_SERVIDOR_HOST="127.0.0.1"
export CHUSPAPULSE_NIVEL_LOG="${CHUSPAPULSE_NIVEL_LOG:-info}"

PROF_PID=""
APP_PID=""
LOG_APP="$APP_LOG"
TERMINO_ANTES=0

interrumpir() {
    local codigo="$1"
    trap - INT TERM
    if [[ -n "$APP_PID" ]] && kill -0 "$APP_PID" 2>/dev/null; then
        kill -INT "$APP_PID" 2>/dev/null || true
    fi
    if [[ -n "$PROF_PID" && "$PROF_PID" != "$APP_PID" ]] && \
       kill -0 "$PROF_PID" 2>/dev/null; then
        kill -INT "$PROF_PID" 2>/dev/null || true
    fi
    printf '\nInterrumpido: se envió SIGINT a los procesos de profiling.\n' >&2
    exit "$codigo"
}

trap 'interrumpir 130' INT
trap 'interrumpir 143' TERM

esperar_hijo() {
    local padre="$1"
    local hijo hijos i

    for ((i = 0; i < 50; i++)); do
        if ! kill -0 "$padre" 2>/dev/null; then
            return 1
        fi

        hijos="$(ps -o pid= --ppid "$padre" 2>/dev/null || true)"
        for hijo in $hijos; do
            if [[ "$(readlink -f "/proc/$hijo/exe" 2>/dev/null || true)" == "$BINARIO_REAL" ]]; then
                printf '%s\n' "$hijo"
                return 0
            fi
        done

        sleep 0.1
    done

    # Último intento: aceptar el primer hijo aunque el enlace exe no coincida.
    hijos="$(ps -o pid= --ppid "$padre" 2>/dev/null || true)"
    hijo="$(printf '%s\n' "$hijos" | awk 'NF { print $1; exit }')"
    if [[ -n "$hijo" ]]; then
        printf '%s\n' "$hijo"
        return 0
    fi

    return 1
}

iniciar_massif() {
    local -a comando=(
        valgrind
        --tool=massif
        --massif-out-file="$MASSIF_OUT"
        --log-file="$VALGRIND_LOG"
        "$BINARIO"
    )
    if (( RESET_SENALES )); then
        comando=(env --default-signal=INT --default-signal=QUIT "${comando[@]}")
    fi

    (
        cd -- "$APP_DIR"
        exec "${comando[@]}" >"$APP_LOG" 2>&1
    ) &
    PROF_PID=$!
    APP_PID=$PROF_PID
    LOG_APP="$APP_LOG"
}

iniciar_perf() {
    local -a comando=(
        perf record -F 99 -g -o "$PERF_DATA" -- "$BINARIO"
    )
    if (( RESET_SENALES )); then
        comando=(env --default-signal=INT --default-signal=QUIT "${comando[@]}")
    fi

    (
        cd -- "$APP_DIR"
        exec "${comando[@]}" >"$PERF_LOG" 2>&1
    ) &
    PROF_PID=$!
    LOG_APP="$PERF_LOG"

    if ! APP_PID="$(esperar_hijo "$PROF_PID")"; then
        printf 'Error: perf no pudo iniciar ChuspaPulse.\n' >&2
        if [[ -s "$PERF_LOG" ]]; then
            printf 'Últimas líneas del log de perf:\n' >&2
            tail -n 20 "$PERF_LOG" >&2 || true
        fi
        wait "$PROF_PID" 2>/dev/null || true
        exit 1
    fi
}

# Devuelve el pico de RSS (VmHWM) del proceso en KiB.
obtener_vmhwm_kb() {
    local pid="$1"
    local valor
    valor="$(awk '/^VmHWM:/ { print $2; exit }' "/proc/$pid/status" 2>/dev/null || true)"
    if [[ "$valor" =~ ^[0-9]+$ ]]; then
        printf '%s\n' "$valor"
    else
        printf '0\n'
    fi
}

# Devuelve utime + stime del proceso en ticks de reloj.
obtener_ticks_cpu() {
    local pid="$1"
    awk '{ sub(/^.*\) /, ""); print $12 + $13 }' "/proc/$pid/stat" 2>/dev/null \
        || printf '0\n'
}

PICO_RSS_KB=0
TICKS_INICIAL=-1
ULTIMOS_TICKS=0

muestrear() {
    local pid="$1"
    local hwm ticks

    [[ -r "/proc/$pid/status" ]] || return 0

    hwm="$(obtener_vmhwm_kb "$pid")"
    if (( hwm > PICO_RSS_KB )); then
        PICO_RSS_KB=$hwm
    fi

    ticks="$(obtener_ticks_cpu "$pid")"
    if [[ "$ticks" =~ ^[0-9]+$ ]]; then
        if (( TICKS_INICIAL < 0 )); then
            TICKS_INICIAL=$ticks
        fi
        ULTIMOS_TICKS=$ticks
    fi
}

esperar_profiler() {
    local pid="$1"
    local app="${2:-}"
    local limite=$((SECONDS + 60))

    while kill -0 "$pid" 2>/dev/null; do
        if (( SECONDS >= limite )); then
            printf 'Aviso: el perfilador no terminó a tiempo; se fuerza su cierre.\n' >&2
            if [[ -n "$app" ]] && kill -0 "$app" 2>/dev/null; then
                kill -TERM "$app" 2>/dev/null || true
                sleep 1
                kill -KILL "$app" 2>/dev/null || true
            fi
            kill -TERM "$pid" 2>/dev/null || true
            sleep 1
            kill -KILL "$pid" 2>/dev/null || true
            return 1
        fi
        sleep 0.2
    done

    return 0
}

# ---------------------------------------------------------------------------
# Ejecución y ventana de medición
# ---------------------------------------------------------------------------

printf 'Iniciando profiling de ChuspaPulse\n'
printf '  modo:      %s\n' "$MODO"
printf '  binario:   %s\n' "$BINARIO"
printf '  duración:  %s s\n' "$SEGUNDOS"
printf '  artefactos: %s\n\n' "$WORKDIR"

if [[ "$MODO" == "massif" ]]; then
    iniciar_massif
else
    iniciar_perf
fi

INICIO_NS="$(date +%s%N)"
FIN_NS=$((INICIO_NS + SEGUNDOS * 1000000000))

while :; do
    AHORA_NS="$(date +%s%N)"
    (( AHORA_NS >= FIN_NS )) && break

    if ! kill -0 "$APP_PID" 2>/dev/null; then
        TERMINO_ANTES=1
        break
    fi

    muestrear "$APP_PID"
    sleep 0.2
done

muestrear "$APP_PID" || true
FIN_REAL_NS="$(date +%s%N)"

# Detención limpia: SIGINT al proceso de ChuspaPulse.
if kill -0 "$APP_PID" 2>/dev/null; then
    printf 'Enviando SIGINT a ChuspaPulse (PID %s)...\n' "$APP_PID"
    kill -INT "$APP_PID" 2>/dev/null || true
else
    TERMINO_ANTES=1
fi

if ! esperar_profiler "$PROF_PID" "$APP_PID"; then
    printf 'Advertencia: se agotó la espera del perfilador.\n' >&2
fi

set +e
wait "$PROF_PID"
RC=$?
set -e

# ---------------------------------------------------------------------------
# Cálculo del resumen
# ---------------------------------------------------------------------------

TRANSCURRIDO_S="$(awk -v a="$INICIO_NS" -v b="$FIN_REAL_NS" \
    'BEGIN { printf "%.2f", (b - a) / 1000000000 }')"

CLK_TCK="$(getconf CLK_TCK 2>/dev/null || printf '100')"
if [[ ! "$CLK_TCK" =~ ^[0-9]+$ ]] || (( CLK_TCK <= 0 )); then
    CLK_TCK=100
fi

if (( TICKS_INICIAL < 0 )); then
    TICKS_INICIAL=0
fi
CPU_TICKS=$((ULTIMOS_TICKS - TICKS_INICIAL))
if (( CPU_TICKS < 0 )); then
    CPU_TICKS=0
fi

CPU_SEGUNDOS="$(awk -v t="$CPU_TICKS" -v c="$CLK_TCK" \
    'BEGIN { printf "%.2f", t / c }')"
CPU_PORCENTAJE="$(awk -v t="$CPU_TICKS" -v c="$CLK_TCK" -v e="$TRANSCURRIDO_S" \
    'BEGIN { if (e > 0) printf "%.1f", (t / c) / e * 100; else printf "0.0" }')"

PICO_RSS_MIB="$(awk -v k="$PICO_RSS_KB" 'BEGIN { printf "%.2f", k / 1024 }')"

PICO_MASSIF_BYTES=0
if [[ "$MODO" == "massif" && -s "$MASSIF_OUT" ]]; then
    PICO_MASSIF_BYTES="$(awk -F'=' '
        $1 == "mem_heap_B"       { heap = $2 + 0 }
        $1 == "mem_heap_extra_B" { extra = $2 + 0 }
        $1 == "mem_stacks_B"     { stacks = $2 + 0 }
        $1 == "heap_tree" && $2 == "peak" {
            pico = heap + extra + stacks
            hay_pico = 1
        }
        {
            total = heap + extra + stacks
            if (total > maximo) maximo = total
        }
        END {
            if (hay_pico) print pico
            else if (maximo) print maximo
            else print 0
        }
    ' "$MASSIF_OUT")"
fi

PICO_MASSIF_MIB="$(awk -v b="$PICO_MASSIF_BYTES" 'BEGIN { printf "%.2f", b / 1048576 }')"

if [[ "$MODO" == "perf" && -s "$PERF_DATA" ]]; then
    if perf report --stdio -i "$PERF_DATA" --no-children \
        --sort=dso,symbol --percent-limit 1 \
        >"$PERF_REPORT" 2>"$PERF_REPORT_ERR"; then
        :
    else
        rm -f "$PERF_REPORT"
        printf 'Aviso: no se pudo generar el reporte de perf (ver %s).\n' \
            "$PERF_REPORT_ERR" >&2
    fi
fi

# ---------------------------------------------------------------------------
# Resumen final
# ---------------------------------------------------------------------------

{
    printf '\n================ RESUMEN DE PROFILING ================\n'
    printf 'Modo:             %s\n' "$MODO"
    printf 'Binario:          %s\n' "$BINARIO"
    printf 'Duración medida:  %s s (solicitada: %s s)\n' \
        "$TRANSCURRIDO_S" "$SEGUNDOS"

    if [[ "$MODO" == "massif" ]]; then
        printf 'Pico de heap:     %s MiB (Valgrind Massif)\n' "$PICO_MASSIF_MIB"
        printf 'Pico de RSS:      %s MiB (VmHWM, incluye la sobrecarga de Valgrind)\n' \
            "$PICO_RSS_MIB"
    else
        printf 'Pico de RSS:      %s MiB (VmHWM)\n' "$PICO_RSS_MIB"
    fi

    printf 'Consumo de CPU:   %s s de CPU (%s%% de un núcleo)\n' \
        "$CPU_SEGUNDOS" "$CPU_PORCENTAJE"

    if [[ "$MODO" == "massif" ]]; then
        printf 'Nota: el consumo de CPU bajo Massif incluye la sobrecarga de Valgrind.\n'
    fi

    printf '\nArtefactos:\n'
    printf '  Directorio:        %s\n' "$WORKDIR"
    if [[ "$MODO" == "massif" ]]; then
        printf '  Salida Massif:     %s\n' "$MASSIF_OUT"
        printf '  Log de Valgrind:   %s\n' "$VALGRIND_LOG"
    else
        printf '  Datos perf:        %s\n' "$PERF_DATA"
        if [[ -s "$PERF_REPORT" ]]; then
            printf '  Reporte perf:      %s\n' "$PERF_REPORT"
        else
            printf '  Log de perf:       %s\n' "$PERF_LOG"
        fi
    fi
    printf '  Log de ChuspaPulse: %s\n' "$LOG_APP"
    printf '  Resumen:           %s\n' "$RESUMEN"
    printf '======================================================\n'
} | tee "$RESUMEN"

# 130 (SIGINT) y 143 (SIGTERM) son resultados esperados: el script envía
# SIGINT al finalizar la ventana para detener el agente de forma limpia.
if (( RC != 0 && RC != 130 && RC != 143 )); then
    printf 'Error: el perfilador terminó con código %d.\n' "$RC" >&2
    if [[ -s "$LOG_APP" ]]; then
        printf 'Últimas líneas del log de ChuspaPulse:\n' >&2
        tail -n 20 "$LOG_APP" >&2 || true
    fi
    if [[ "$MODO" == "massif" && -s "$VALGRIND_LOG" ]]; then
        printf 'Últimas líneas del log de Valgrind:\n' >&2
        tail -n 20 "$VALGRIND_LOG" >&2 || true
    fi
    exit 1
fi

if (( TERMINO_ANTES )); then
    printf 'Advertencia: ChuspaPulse terminó antes de completar la ventana de medición.\n' >&2
    if [[ -s "$LOG_APP" ]]; then
        tail -n 20 "$LOG_APP" >&2 || true
    fi
    exit 1
fi

exit 0
