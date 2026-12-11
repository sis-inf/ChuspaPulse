#!/usr/bin/env bash
# E2E: construye la imagen Docker, levanta el contenedor y verifica los endpoints HTTP.
# Uso: bash tests/automatizados/e2e/test_e2e_docker_http.sh
# Requisitos: docker, curl, python3, tar
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
IMAGE="chuspapulse-e2e:local"
CONTAINER="chuspapulse-e2e-$$"
TMP="$(mktemp -d)"
FALLOS=0

limpiar() {
    local rc=$?
    if [[ $rc -ne 0 ]]; then
        echo "--- logs del contenedor ---"
        docker logs --tail 40 "$CONTAINER" 2>&1 || true
    fi
    docker rm -f "$CONTAINER" >/dev/null 2>&1 || true
    rm -rf "$TMP"
}
trap limpiar EXIT

fallo() {
    echo "FAIL: $*"
    FALLOS=$((FALLOS + 1))
}

# verificar <ruta> <codigo esperado> <json|texto>
verificar() {
    local ruta="$1" esperado="$2" formato="$3" salida codigo tipo
    : > "$TMP/cuerpo"
    salida="$(curl -s --max-time 10 -o "$TMP/cuerpo" \
        -w '%{http_code} %{content_type}' "$BASE$ruta" || true)"
    codigo="${salida%% *}"
    tipo="${salida#* }"

    if [[ "$codigo" != "$esperado" ]]; then
        fallo "$ruta -> $codigo (esperado $esperado)"
        return 0
    fi
    if [[ "$formato" == "json" || "$tipo" == application/json* ]]; then
        if ! python3 -m json.tool "$TMP/cuerpo" >/dev/null 2>&1; then
            fallo "$ruta -> JSON invalido"
            return 0
        fi
    fi
    echo "OK: $ruta -> $codigo"
}

for cmd in docker curl python3 tar; do
    command -v "$cmd" >/dev/null || { echo "Falta el comando: $cmd"; exit 1; }
done

echo "Construyendo la imagen..."
# Se excluyen build/ y .git para no copiar artefactos locales a la imagen.
tar -C "$ROOT" --exclude=./build --exclude=./.git -cf - . | docker build -t "$IMAGE" -

echo "Arrancando el contenedor..."
# Docker asigna un puerto libre del host al 8080 del contenedor.
docker run -d --name "$CONTAINER" -p 127.0.0.1::8080 "$IMAGE" >/dev/null
PUERTO="$(docker port "$CONTAINER" 8080/tcp | head -n 1)"
BASE="http://127.0.0.1:${PUERTO##*:}"

listo=0
for _ in $(seq 1 30); do
    if curl -sf --max-time 2 "$BASE/ready" >/dev/null 2>&1; then
        listo=1
        break
    fi
    sleep 1
done
[[ $listo -eq 1 ]] || { echo "FAIL: /ready no respondio 200 en el tiempo de espera"; exit 1; }
echo "OK: /ready -> 200"

verificar "/health"             200 json
verificar "/version"            200 json
verificar "/version?x=1"        400 json
verificar "/config"             200 json
verificar "/metrics"            200 texto
verificar "/metrics/prometheus" 200 texto
verificar "/metrics/history"    200 json
verificar "/alerts"             200 json
verificar "/alerts/history"     200 json

echo "Deteniendo el contenedor..."
docker stop -t 15 "$CONTAINER" >/dev/null
salida_contenedor="$(docker inspect -f '{{.State.ExitCode}}' "$CONTAINER")"
if [[ "$salida_contenedor" == "0" ]]; then
    echo "OK: salida limpia del contenedor"
else
    fallo "el contenedor termino con codigo $salida_contenedor"
fi

if [[ $FALLOS -ne 0 ]]; then
    echo "Pruebas fallidas: $FALLOS"
    exit 1
fi
echo "Todas las pruebas E2E pasaron."