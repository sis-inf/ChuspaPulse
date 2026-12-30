#!/usr/bin/env bash
#
# backup-sqlite-chuspapulse.sh
# Respaldo en caliente y verificado de la base SQLite de ChuspaPulse.
#
# Copiar el archivo .db con `cp` mientras el sampler escribe puede dar un respaldo
# corrupto. Este script usa el mecanismo seguro de SQLite (`.backup`), que genera una
# copia consistente aunque la base este en uso, y luego:
#   1. verifica la copia con PRAGMA integrity_check (debe devolver "ok"),
#   2. la comprime con gzip,
#   3. borra los respaldos propios con mas de N dias de antiguedad.
#
# Los respaldos se guardan como: <destino>/chuspapulse-backup-AAAAMMDD-HHMMSS.db.gz
# La retencion solo toca archivos con ese nombre; nunca otros archivos de la carpeta.
# Si el respaldo o su verificacion fallan, el script termina con error y NO borra
# ningun respaldo anterior.
#
# Requisitos: bash, sqlite3, gzip y find.

set -euo pipefail

readonly PREFIJO="chuspapulse-backup"
readonly RETENCION_POR_DEFECTO=14

uso() {
    cat <<EOF
Uso: $(basename "$0") [opciones] <ruta_db> <carpeta_destino>

Crea un respaldo consistente de la base SQLite de ChuspaPulse, lo verifica con
PRAGMA integrity_check, lo comprime con gzip y elimina respaldos antiguos.

Argumentos:
  ruta_db           Base SQLite a respaldar (el valor de ruta_db de la configuracion).
  carpeta_destino   Carpeta donde se guardan los respaldos (se crea si no existe).

Opciones:
  -r, --retencion DIAS   Borra los respaldos con mas de DIAS dias (entero >= 1).
                         Por defecto: ${RETENCION_POR_DEFECTO}.
  -h, --help             Muestra esta ayuda y termina.

Ejemplo:
  $(basename "$0") /var/lib/chuspapulse/chuspapulse.db /var/backups/chuspapulse
  $(basename "$0") --retencion 30 ./chuspapulse.db ./respaldos

Codigos de salida: 0 correcto, 1 error en el respaldo o la verificacion, 2 uso incorrecto.
EOF
}

error() { echo "ERROR: $*" >&2; }
info()  { echo "[$(date '+%Y-%m-%d %H:%M:%S')] $*"; }

# --- Argumentos --------------------------------------------------------------
retencion="${RETENCION_POR_DEFECTO}"
posicionales=()

while [[ $# -gt 0 ]]; do
    case "$1" in
        -h|--help)
            uso
            exit 0
            ;;
        -r|--retencion)
            if [[ $# -lt 2 ]]; then
                error "la opcion $1 requiere un numero de dias"
                exit 2
            fi
            retencion="$2"
            shift 2
            ;;
        --retencion=*)
            retencion="${1#*=}"
            shift
            ;;
        --)
            shift
            posicionales+=("$@")
            break
            ;;
        -*)
            error "opcion desconocida: $1"
            uso >&2
            exit 2
            ;;
        *)
            posicionales+=("$1")
            shift
            ;;
    esac
done

if [[ ${#posicionales[@]} -ne 2 ]]; then
    error "se necesitan 2 argumentos (ruta_db y carpeta_destino), recibidos: ${#posicionales[@]}"
    uso >&2
    exit 2
fi

db="${posicionales[0]}"
destino="${posicionales[1]}"

if [[ ! "${retencion}" =~ ^[0-9]+$ ]] || [[ "${retencion}" -lt 1 ]]; then
    error "la retencion debe ser un entero >= 1 (recibido: '${retencion}')"
    exit 2
fi

# --- Validaciones ------------------------------------------------------------
for cmd in sqlite3 gzip find; do
    if ! command -v "${cmd}" >/dev/null 2>&1; then
        error "no se encontro el comando requerido: ${cmd}"
        exit 1
    fi
done

if [[ ! -f "${db}" || ! -r "${db}" ]]; then
    error "la base de datos no existe o no se puede leer: ${db}"
    exit 1
fi

# .backup recibe la ruta entre comillas simples; una comilla o un salto de linea
# en la ruta romperia el comando, asi que se rechazan.
if [[ "${db}${destino}" == *"'"* || "${db}${destino}" == *$'\n'* ]]; then
    error "las rutas no pueden contener comillas simples ni saltos de linea"
    exit 1
fi

mkdir -p -- "${destino}"
destino="$(cd -- "${destino}" && pwd)"

# Los respaldos pueden contener datos del sistema monitoreado: solo lectura del dueno.
umask 077

marca="$(date '+%Y%m%d-%H%M%S')"
final="${destino}/${PREFIJO}-${marca}.db.gz"
tmp_db="${destino}/.${PREFIJO}-${marca}-$$.db.tmp"
tmp_gz="${final}.partial"

if [[ -e "${final}" ]]; then
    error "ya existe un respaldo con ese nombre: ${final}"
    exit 1
fi

# Si algo falla, no se dejan archivos temporales a medias.
limpiar() {
    rm -f -- "${tmp_db}" "${tmp_db}-wal" "${tmp_db}-shm" "${tmp_db}-journal" "${tmp_gz}"
}
trap limpiar EXIT

# --- 1. Respaldo consistente con .backup (no cp) ------------------------------
info "Respaldando ${db} ..."
sqlite3 -cmd ".timeout 30000" "${db}" ".backup '${tmp_db}'"

# --- 2. Verificacion de integridad sobre la COPIA ----------------------------
info "Verificando integridad del respaldo ..."
if ! resultado="$(sqlite3 "${tmp_db}" "PRAGMA integrity_check;")"; then
    error "no se pudo ejecutar PRAGMA integrity_check sobre el respaldo"
    exit 1
fi
if [[ "${resultado}" != "ok" ]]; then
    error "el respaldo no paso PRAGMA integrity_check:"
    echo "${resultado}" >&2
    exit 1
fi

# --- 3. Compresion -----------------------------------------------------------
info "Comprimiendo ..."
gzip -c -- "${tmp_db}" > "${tmp_gz}"
gzip -t -- "${tmp_gz}"
mv -- "${tmp_gz}" "${final}"
rm -f -- "${tmp_db}" "${tmp_db}-wal" "${tmp_db}-shm"
info "Respaldo creado: ${final}"

# --- 4. Retencion: solo respaldos propios con mas de N dias -------------------
# Se ejecuta unicamente si el respaldo nuevo quedo bien, para no quedarse sin copias.
info "Eliminando respaldos con mas de ${retencion} dias ..."
borrados="$(find "${destino}" -maxdepth 1 -type f -name "${PREFIJO}-*.db.gz" \
    -mtime +"${retencion}" -print -delete | wc -l)"
info "Respaldos antiguos eliminados: ${borrados}"
