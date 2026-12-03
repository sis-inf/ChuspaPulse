#!/usr/bin/env bash
#
# Instalador desatendido de ChuspaPulse para Linux.
#
# Crea el usuario de servicio, prepara los directorios de configuración y
# datos, instala el binario y la unidad systemd, y recarga systemd.
#
# Uso:
#   sudo ./scripts/instalar-linux.sh
#   ./scripts/instalar-linux.sh --dry-run

set -euo pipefail

SERVICE_NAME="chuspapulse"
SERVICE_USER="chuspapulse"
SERVICE_GROUP="chuspapulse"

SCRIPT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd -- "$SCRIPT_DIR/.." && pwd)"

CONFIG_DIR="/etc/chuspapulse"
CONFIG_FILE="$CONFIG_DIR/pulso.toml"
DATA_DIR="/var/lib/chuspapulse"
BINARY_DEST="/usr/local/bin/chuspapulse"
UNIT_DEST="/etc/systemd/system/${SERVICE_NAME}.service"

CONFIG_SRC="$REPO_ROOT/pulso.toml"
UNIT_SRC="$REPO_ROOT/deploy/systemd/${SERVICE_NAME}.service"
BINARY_SRC="$REPO_ROOT/build/bin/chuspapulse"

DRY_RUN=0

usage() {
    cat <<EOF
Uso: sudo $0 [OPCIONES]

Instala ChuspaPulse como servicio de systemd en Linux.

Opciones:
  --dry-run        Muestra las acciones sin ejecutarlas (no requiere root).
  --binary RUTA    Binario de ChuspaPulse a instalar.
                   Por defecto: build/bin/chuspapulse
  -h, --help       Muestra esta ayuda.

El instalador crea el usuario de sistema ${SERVICE_USER}, prepara
${CONFIG_DIR} y ${DATA_DIR}, conserva la configuración existente de
${CONFIG_FILE}, instala el binario en ${BINARY_DEST}, copia la unidad
systemd y ejecuta 'systemctl daemon-reload'.
EOF
}

log() {
    printf '%s\n' "$*"
}

run() {
    if [[ "$DRY_RUN" -eq 1 ]]; then
        printf '[dry-run] '
        printf '%q ' "$@"
        printf '\n'
    else
        "$@"
    fi
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --dry-run)
            DRY_RUN=1
            ;;
        --binary)
            if [[ $# -lt 2 ]]; then
                log "Error: --binary requiere una ruta." >&2
                exit 2
            fi
            BINARY_SRC="$2"
            shift
            ;;
        --binary=*)
            BINARY_SRC="${1#*=}"
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            log "Error: opción desconocida: $1" >&2
            usage >&2
            exit 2
            ;;
    esac
    shift
done

if [[ "$DRY_RUN" -eq 0 && "$(id -u)" -ne 0 ]]; then
    log "Error: se requieren privilegios de root. Ejecute con sudo." >&2
    log "Use --dry-run para previsualizar los cambios sin privilegios." >&2
    exit 1
fi

if [[ ! -f "$CONFIG_SRC" ]]; then
    log "Error: no se encontró el archivo de configuración: $CONFIG_SRC" >&2
    exit 1
fi

if [[ ! -f "$UNIT_SRC" ]]; then
    log "Error: no se encontró la unidad systemd: $UNIT_SRC" >&2
    exit 1
fi

if [[ "$DRY_RUN" -eq 0 && ! -x "$BINARY_SRC" ]]; then
    log "Error: no se encontró un binario ejecutable en: $BINARY_SRC" >&2
    log "Compile el proyecto con 'cmake -B build -S . && cmake --build build'" >&2
    log "o indique otra ruta con --binary." >&2
    exit 1
fi

if [[ "$DRY_RUN" -eq 1 && ! -x "$BINARY_SRC" ]]; then
    log "Aviso: no se encontró un binario ejecutable en $BINARY_SRC."
    log "Una ejecución real fallará hasta compilar el proyecto o usar --binary."
fi

log "Instalación de ChuspaPulse"
log "  binario: $BINARY_SRC"
log "  configuración: $CONFIG_SRC"
log "  unidad systemd: $UNIT_SRC"

if [[ "$DRY_RUN" -eq 1 ]]; then
    log "Modo dry-run: no se modifica el sistema."
fi

if getent group "$SERVICE_GROUP" >/dev/null 2>&1; then
    log "El grupo $SERVICE_GROUP ya existe."
else
    log "Creando grupo de sistema $SERVICE_GROUP..."
    run groupadd --system "$SERVICE_GROUP"
fi

if id -u "$SERVICE_USER" >/dev/null 2>&1; then
    log "El usuario $SERVICE_USER ya existe."
else
    log "Creando usuario de sistema $SERVICE_USER..."
    run useradd \
        --system \
        --gid "$SERVICE_GROUP" \
        --home-dir "$DATA_DIR" \
        --no-create-home \
        --shell /usr/sbin/nologin \
        "$SERVICE_USER"
fi

log "Preparando $CONFIG_DIR (root:$SERVICE_GROUP, 0750)..."
run install -d -o root -g "$SERVICE_GROUP" -m 0750 "$CONFIG_DIR"

log "Preparando $DATA_DIR ($SERVICE_USER:$SERVICE_GROUP, 0750)..."
run install -d -o "$SERVICE_USER" -g "$SERVICE_GROUP" -m 0750 "$DATA_DIR"

if [[ -e "$CONFIG_FILE" || -L "$CONFIG_FILE" ]]; then
    log "La configuración $CONFIG_FILE ya existe; no se sobrescribe."
else
    log "Instalando configuración inicial en $CONFIG_FILE..."
    run install -o root -g "$SERVICE_GROUP" -m 0640 "$CONFIG_SRC" "$CONFIG_FILE"
fi

log "Instalando binario en $BINARY_DEST..."
run install -o root -g root -m 0755 "$BINARY_SRC" "$BINARY_DEST"

log "Instalando unidad systemd en $UNIT_DEST..."
run install -o root -g root -m 0644 "$UNIT_SRC" "$UNIT_DEST"

if command -v systemctl >/dev/null 2>&1; then
    log "Recargando systemd..."
    run systemctl daemon-reload
else
    log "Aviso: systemctl no está disponible; se omite 'systemctl daemon-reload'."
fi

if [[ "$DRY_RUN" -eq 1 ]]; then
    log ""
    log "Dry-run completado. No se realizaron cambios."
else
    log ""
    log "Instalación completada."
fi

cat <<EOF

Comandos de verificación:
  sudo systemctl status $SERVICE_NAME
  sudo systemctl enable --now $SERVICE_NAME
  sudo journalctl -u $SERVICE_NAME -f
EOF
