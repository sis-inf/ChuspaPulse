# Plan de pruebas manuales: alertas por umbral y endpoints `/alerts`

## 1. Objetivo y alcance

Planificar las pruebas manuales de las alertas por umbral de CPU, RAM y disco, y de su exposición por HTTP, basadas en
el comportamiento vigente en `dev` de:

- `src/alertas/alerta_umbral.cpp`: comparación de la métrica contra el umbral (operador `>`) y mensajes
  `Alerta: <métrica> > <umbral>` y `Alerta resuelta: <métrica> > <umbral>`.
- `src/alertas/gestor_alertas.cpp`: evaluación en cada ciclo del sampler; solo actúa ante cambios de estado
  (normal → activa: aviso en el log e inserción en la tabla `alerts`; activa → normal: aviso de recuperación en el log).
- `src/http/handler_alerts.cpp`: `GET /alerts`, que evalúa los umbrales en el momento de la consulta: CPU y
  disco salen del último snapshot guardado y la RAM se lee en vivo.
- `src/http/handler_alerts_history.cpp`: `GET /alerts/history`, que lee la tabla `alerts` con `limite` y `offset`.

### Comportamiento real en `dev`

- `src/main.cpp` registra tres alertas, en este orden: `cpu` (id 1), `ram` (id 2) y `disk` (id 3), todas con operador
  `>`. Los umbrales salen de `[alertas]` del TOML (`cpu_max`, `ram_max`, `disco_max`); por defecto 80, 85 y 90.
- Los umbrales deben estar entre 0.0 y 100.0; fuera de ese rango el agente no arranca.
- `GET /alerts` no admite parámetros de consulta y devuelve un objeto JSON con indentación de 2 espacios (varias
  líneas) con la lista `alerts`; cada elemento tiene `id`, `message` y `timestamp` (texto UTC `AAAA-MM-DDTHH:MM:SSZ`
  del momento de la consulta).
- `GET /alerts/history` devuelve un arreglo JSON con `id`, `timestamp` (segundos Unix), `metrica`, `umbral`, `valor` y
  `mensaje`, de la alerta más reciente a la más antigua. Parámetros: `limite` (1 a 1000, por defecto 100) y `offset`
  (mayor o igual a 0, por defecto 0). Cualquier otro parámetro, o uno repetido, responde 400.
- La recuperación (activa → normal) solo se registra en el log: no se guarda en `alerts`.
- El estado de cada alerta vive en memoria: al reiniciar el agente vuelve a "normal", así que una alerta que sigue
  superando el umbral se inserta otra vez en el historial.

### Cubre

- Estado sin alertas con umbrales altos.
- Disparo forzado con umbrales bajos en TOML y aviso en el log.
- `GET /alerts` y `GET /alerts/history`: formato, orden, paginación y validación de parámetros.
- Ausencia de duplicados mientras la alerta sigue activa.
- Resolución de la alerta de CPU cuando baja la carga.
- Comportamiento del historial al reiniciar el agente.
- Rechazo de un umbral fuera de rango en el TOML.

### Fuera de esta suite

- Otros endpoints (`/metrics`, `/metrics/history`, `/health`, `/config`, etc.).
- Recarga con `SIGHUP`: los umbrales nuevos no se aplican hasta reiniciar el agente.
- Métricas `rx_bytes` y `tx_bytes` y el operador `<`.
- Rendimiento y ejecución en Windows o macOS.

## 2. Entorno y precondiciones

- Linux (Ubuntu/Debian o WSL) con `cmake`, `g++`, `curl` y `sqlite3` instalados, o el contenedor construido con el
  `Dockerfile` del repositorio.
- Binario `chuspapulse` compilado con CMake desde la raíz del clon:

```bash
cmake -S . -B build && cmake --build build
```

  El ejecutable queda en `build/bin/chuspapulse`.
- Puerto `18081` libre en `127.0.0.1`.
- El agente siempre se arranca con `--config` apuntando a uno de los TOML de la sección 3.
- El intervalo de muestreo es de 1 segundo (`intervalo_segundos = 1` en los TOML).
- Los casos se ejecutan en orden numérico. Antes de cada caso que diga "base nueva" se borra la base con
  `rm -f "$DB" "$DB-wal" "$DB-shm"`.

### Alternativa con Docker

```bash
docker build -t chuspapulse .
mkdir -p /tmp/pulse-alrt
docker run --rm --name pulse-alrt -p 18081:18081 --user "$(id -u):$(id -g)" -v /tmp/pulse-alrt:/tmp/pulse-alrt -e CHUSPAPULSE_SERVIDOR_HOST=0.0.0.0 chuspapulse --config /tmp/pulse-alrt/alertas_prueba.toml
```

El bind mount usa la misma ruta dentro y fuera del contenedor, así los TOML de la sección 3 sirven sin cambios y
`sqlite3 "$DB"` se ejecuta desde el host (la imagen no trae `sqlite3`). `CHUSPAPULSE_SERVIDOR_HOST=0.0.0.0` reemplaza
el `host` del TOML para que el puerto publicado responda. Para otro TOML, cambiar la ruta de `--config`.

## 3. Insumos embebidos listos para copiar

### Preparación

```bash
export REPO=~/ChuspaPulse
export BIN="$REPO/build/bin/chuspapulse"
mkdir -p /tmp/pulse-alrt && cd /tmp/pulse-alrt
export DB=/tmp/pulse-alrt/pulse.db
export BASE_URL=http://127.0.0.1:18081
rm -f "$DB" "$DB-wal" "$DB-shm"
```

(`REPO` es la ruta del clon; ajustarla si es distinta). Las consultas se ejecutan en otra terminal con las mismas
variables exportadas.

### `alertas_prueba.toml` (umbrales bajos: dispara en menos de 10 segundos)

```bash
cat > /tmp/pulse-alrt/alertas_prueba.toml <<'EOF'
[http]
host = "127.0.0.1"
puerto = 18081

[sampler]
intervalo_segundos = 1

[storage]
ruta_db = "/tmp/pulse-alrt/pulse.db"

[alertas]
cpu_max = 0.0
ram_max = 1.0
disco_max = 1.0
EOF
```

`cpu_max = 0.0` se usa en lugar de `1` porque en una máquina en reposo la CPU puede quedar por debajo del 1 % y la
alerta no se dispararía; cualquier uso mayor que 0 la activa. RAM y disco siempre superan el 1 %.

### `alertas_altas.toml` (umbrales al máximo: no dispara)

```bash
sed -e 's/^cpu_max = .*/cpu_max = 100.0/' -e 's/^ram_max = .*/ram_max = 100.0/' \
    -e 's/^disco_max = .*/disco_max = 100.0/' alertas_prueba.toml > alertas_altas.toml
```

### `alertas_cpu50.toml` (solo CPU, para disparar y resolver con carga)

```bash
sed -e 's/^cpu_max = .*/cpu_max = 50.0/' -e 's/^ram_max = .*/ram_max = 100.0/' \
    -e 's/^disco_max = .*/disco_max = 100.0/' alertas_prueba.toml > alertas_cpu50.toml
```

### `alertas_invalido.toml` (umbral fuera de rango)

```bash
sed -e 's/^cpu_max = .*/cpu_max = 150.0/' alertas_prueba.toml > alertas_invalido.toml
```

### Arranque, carga de CPU y consultas

```bash
"$BIN" --config /tmp/pulse-alrt/alertas_prueba.toml

# Carga de CPU en todos los núcleos y fin de la carga
for i in $(seq "$(nproc)"); do yes > /dev/null & done
pkill -x yes

curl -s -i "$BASE_URL/alerts"
curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/alerts/history"
curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/alerts/history?limite=1&offset=1"
sqlite3 "$DB" "SELECT id, timestamp, metrica, umbral, valor, mensaje FROM alerts ORDER BY id;"
sqlite3 "$DB" "SELECT COUNT(*) FROM alerts;"
```

## 4. Casos de prueba

### PULSE-ALRT-01 — Sin alertas con umbrales altos

- **Tipo:** Válido
- **Escenario:** con todos los umbrales en 100 ninguna métrica los supera.
- **Datos de entrada concretos:** base nueva; `alertas_altas.toml` (`cpu_max = 100.0`, `ram_max = 100.0`,
  `disco_max = 100.0`).

**Pasos de ejecución:**

1. Ejecutar la preparación y crear los TOML de la sección 3.
2. Arrancar `"$BIN" --config /tmp/pulse-alrt/alertas_altas.toml` y esperar 5 segundos.
3. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/alerts"`.
4. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/alerts/history"`.
5. Ejecutar `sqlite3 "$DB" "SELECT COUNT(*) FROM alerts;"` y detener el agente con `Ctrl+C`.

**Resultado esperado verificable:**

- El log muestra `GestorAlertas activo -> Umbrales: CPU=100.000000%, RAM=100.000000%, Disco=100.000000%` y ninguna
  línea `[WARN] Alerta:`.
- `/alerts` responde `HTTP 200` con la lista `alerts` vacía (`"alerts": []`).
- `/alerts/history` responde `HTTP 200` con `[]`.
- `sqlite3` devuelve `0`.

### PULSE-ALRT-02 — Disparo forzado con umbrales bajos

- **Tipo:** Válido
- **Escenario:** con `alertas_prueba.toml` las tres alertas pasan a activas en los primeros ciclos.
- **Datos de entrada concretos:** base nueva; `alertas_prueba.toml` (`cpu_max = 0.0`, `ram_max = 1.0`,
  `disco_max = 1.0`).

**Pasos de ejecución:**

1. Borrar la base (`rm -f "$DB" "$DB-wal" "$DB-shm"`).
2. Arrancar `"$BIN" --config /tmp/pulse-alrt/alertas_prueba.toml` y anotar la hora de arranque.
3. Esperar 10 segundos mirando el log. Dejar el agente en marcha para PULSE-ALRT-03 a PULSE-ALRT-05.

**Resultado esperado verificable:**

- El log muestra `Umbrales: CPU=0.000000%, RAM=1.000000%, Disco=1.000000%`.
- En menos de 10 segundos aparecen, una sola vez cada una, `[WARN] Alerta: ram > 1.000000`,
  `[WARN] Alerta: disk > 1.000000` y `[WARN] Alerta: cpu > 0.000000` (la de CPU puede llegar un ciclo después,
  porque la primera muestra de CPU puede valer 0).

### PULSE-ALRT-03 — `GET /alerts` con alertas activas

- **Tipo:** Válido
- **Escenario:** el endpoint lista las alertas que se cumplen en el momento de la consulta.
- **Datos de entrada concretos:** agente de PULSE-ALRT-02 en marcha; `curl -s -i "$BASE_URL/alerts"`.

**Pasos de ejecución:**

1. Ejecutar `curl -s -i "$BASE_URL/alerts"`.
2. Ejecutar `date -u +%Y-%m-%dT%H:%M:%SZ` justo después y comparar con el `timestamp` de cada alerta.

**Resultado esperado verificable:**

- `HTTP/1.1 200 OK` y `Content-Type: application/json`.
- El cuerpo tiene `alerts` con 3 elementos, en este orden: `id` 1 `"message": "Alerta: cpu > 0.000000"`, `id` 2
  `"message": "Alerta: ram > 1.000000"` e `id` 3 `"message": "Alerta: disk > 1.000000"`.
- Los tres tienen el mismo `timestamp`, con formato `AAAA-MM-DDTHH:MM:SSZ` e igual (±1 s) a la salida de `date -u`.

### PULSE-ALRT-04 — `GET /alerts/history` registra cada disparo

- **Tipo:** Válido
- **Escenario:** cada transición normal → activa queda guardada en la tabla `alerts` y se expone por HTTP.
- **Datos de entrada concretos:** agente de PULSE-ALRT-02 en marcha.

**Pasos de ejecución:**

1. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/alerts/history"`.
2. Ejecutar `sqlite3 "$DB" "SELECT id, timestamp, metrica, umbral, valor, mensaje FROM alerts ORDER BY id;"`.

**Resultado esperado verificable:**

- `HTTP 200` y un arreglo de 3 objetos con las claves `id`, `timestamp`, `metrica`, `umbral`, `valor` y `mensaje`.
- Las métricas son `cpu`, `ram` y `disk`, con `umbral` 0.0, 1.0 y 1.0 y `valor` mayor que su `umbral`.
- `timestamp` es un entero de segundos Unix cercano a `date +%s`, y el arreglo va del `timestamp` mayor al menor (a
  igual `timestamp`, del `id` mayor al menor).
- `sqlite3` muestra las mismas 3 filas.

### PULSE-ALRT-05 — Sin duplicados mientras la alerta sigue activa

- **Tipo:** Válido
- **Escenario:** en ciclos consecutivos con la alerta activa no se emite ni se guarda nada nuevo.
- **Datos de entrada concretos:** agente de PULSE-ALRT-02 en marcha.

**Pasos de ejecución:**

1. Ejecutar `sqlite3 "$DB" "SELECT COUNT(*) FROM alerts;"`.
2. Esperar 15 segundos.
3. Repetir la consulta y `curl -s "$BASE_URL/alerts/history"`.
4. Detener el agente con `Ctrl+C`.

**Resultado esperado verificable:**

- Las dos consultas devuelven `3`.
- El historial HTTP sigue con 3 elementos y en el log no aparecen nuevas líneas `[WARN] Alerta:`.

### PULSE-ALRT-06 — Resolución cuando baja la CPU

- **Tipo:** Válido
- **Escenario:** la alerta de CPU se dispara con carga y se resuelve al quitarla.
- **Datos de entrada concretos:** base nueva; `alertas_cpu50.toml` (`cpu_max = 50.0`, RAM y disco en 100); carga con
  `yes` en todos los núcleos.

**Pasos de ejecución:**

1. Borrar la base y arrancar `"$BIN" --config /tmp/pulse-alrt/alertas_cpu50.toml`.
2. Esperar 5 segundos y ejecutar `curl -s "$BASE_URL/alerts"`.
3. Lanzar la carga: `for i in $(seq "$(nproc)"); do yes > /dev/null & done`.
4. Esperar 5 segundos y ejecutar `curl -s "$BASE_URL/alerts"` y `curl -s "$BASE_URL/alerts/history"`.
5. Quitar la carga con `pkill -x yes`, esperar 5 segundos y repetir las dos consultas del paso 4.
6. Ejecutar `sqlite3 "$DB" "SELECT COUNT(*) FROM alerts;"` y detener el agente.

**Resultado esperado verificable:**

- Paso 2: lista `alerts` vacía (con la máquina en reposo la CPU no supera el 50 %).
- Paso 4: el log muestra `[WARN] Alerta: cpu > 50.000000`; `/alerts` tiene un solo elemento con `id` 1 y
  `"message": "Alerta: cpu > 50.000000"`; el historial tiene 1 registro con `metrica` `cpu` y `valor` mayor que 50.
- Paso 5: el log muestra `[WARN] Alerta resuelta: cpu > 50.000000`; `/alerts` vuelve a tener la lista `alerts` vacía; el
  historial sigue con 1 registro (la recuperación no se guarda).
- Paso 6: `sqlite3` devuelve `1`.

### PULSE-ALRT-07 — Reinicio con la misma base

- **Tipo:** Borde
- **Escenario:** el estado de las alertas no se persiste; al reiniciar, las que siguen activas se registran de nuevo.
- **Datos de entrada concretos:** base nueva; `alertas_prueba.toml`; dos arranques seguidos sin borrar la base.

**Pasos de ejecución:**

1. Borrar la base, arrancar con `alertas_prueba.toml`, esperar 10 segundos y detener con `Ctrl+C`.
2. Ejecutar `sqlite3 "$DB" "SELECT COUNT(*) FROM alerts;"`.
3. Sin borrar la base, arrancar otra vez con `alertas_prueba.toml`, esperar 10 segundos y ejecutar
   `curl -s "$BASE_URL/alerts/history"`.
4. Repetir la consulta del paso 2. Dejar el agente en marcha para PULSE-ALRT-08 a PULSE-ALRT-11.

**Resultado esperado verificable:**

- Paso 2: `3`.
- Paso 3: el log vuelve a mostrar las tres líneas `[WARN] Alerta:` y el historial HTTP tiene 6 elementos; los 3
  primeros (más recientes) tienen `id` 4 a 6.
- Paso 4: `6`.

### PULSE-ALRT-08 — Paginación del historial con `limite` y `offset`

- **Tipo:** Borde
- **Escenario:** valores en el límite del rango aceptado y `offset` mayor que la cantidad de registros.
- **Datos de entrada concretos:** agente de PULSE-ALRT-07 en marcha (6 registros); consultas
  `limite=1`, `limite=1&offset=1`, `limite=1000` y `offset=10`.

**Pasos de ejecución:**

1. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/alerts/history?limite=1"`.
2. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/alerts/history?limite=1&offset=1"`.
3. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/alerts/history?limite=1000"`.
4. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/alerts/history?offset=10"`.

**Resultado esperado verificable:**

- Paso 1: `HTTP 200` con 1 elemento, el primero del historial completo.
- Paso 2: `HTTP 200` con 1 elemento, el segundo del historial completo.
- Paso 3: `HTTP 200` con los 6 elementos.
- Paso 4: `HTTP 200` con `[]`.

### PULSE-ALRT-09 — `limite` fuera de rango o no numérico

- **Tipo:** Inválido
- **Escenario:** `limite` debe ser un entero entre 1 y 1000.
- **Datos de entrada concretos:** `limite=0`, `limite=1001` y `limite=abc`.

**Pasos de ejecución:**

1. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/alerts/history?limite=0"`.
2. Repetir con `limite=1001` y con `limite=abc`.

**Resultado esperado verificable:**

- Las tres responden `HTTP 400` con
  `{"error":"parametro invalido: limite debe ser un entero entre 1 y 1000"}`.

### PULSE-ALRT-10 — `offset` negativo

- **Tipo:** Inválido
- **Escenario:** `offset` debe ser un entero mayor o igual a 0.
- **Datos de entrada concretos:** `offset=-1`.

**Pasos de ejecución:**

1. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/alerts/history?offset=-1"`.

**Resultado esperado verificable:**

- `HTTP 400` con `{"error":"parametro invalido: offset debe ser un entero mayor o igual a 0"}`.

### PULSE-ALRT-11 — Parámetro repetido o no soportado en el historial

- **Tipo:** Inválido
- **Escenario:** solo se admiten `limite` y `offset`, una vez cada uno.
- **Datos de entrada concretos:** `limite=2&limite=2` y `desde=0`.

**Pasos de ejecución:**

1. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/alerts/history?limite=2&limite=2"`.
2. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/alerts/history?desde=0"`.

**Resultado esperado verificable:**

- Paso 1: `HTTP 400` con este cuerpo:

```json
{"error":"parametro repetido: limite solo puede indicarse una vez"}
```

- Paso 2: `HTTP 400` con este cuerpo:

```json
{"error":"parametro no soportado: solo se admiten limite y offset"}
```

### PULSE-ALRT-12 — `GET /alerts` con parámetros o con otro método

- **Tipo:** Inválido
- **Escenario:** `/alerts` no admite parámetros de consulta y solo responde a `GET`.
- **Datos de entrada concretos:** `GET /alerts?x=1` y `POST /alerts`.

**Pasos de ejecución:**

1. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/alerts?x=1"`.
2. Ejecutar `curl -s -o /dev/null -w 'HTTP %{http_code}\n' -X POST "$BASE_URL/alerts"`.
3. Detener el agente con `Ctrl+C`.

**Resultado esperado verificable:**

- Paso 1: `HTTP 400` con
  `{"error":"parametro no soportado: GET /alerts no admite parametros de consulta"}`.
- Paso 2: `HTTP 404`.

### PULSE-ALRT-13 — Umbral fuera de rango en el TOML

- **Tipo:** Inválido
- **Escenario:** un umbral mayor que 100 impide arrancar el agente.
- **Datos de entrada concretos:** `alertas_invalido.toml` (`cpu_max = 150.0`).

**Pasos de ejecución:**

1. Ejecutar `"$BIN" --config /tmp/pulse-alrt/alertas_invalido.toml; echo "exit=$?"`.
2. Ejecutar `curl -s -o /dev/null -w 'HTTP %{http_code}\n' "$BASE_URL/alerts"`.

**Resultado esperado verificable:**

- Paso 1: el agente termina enseguida con este mensaje y `exit=1`:

```text
[chuspapulse] Error al cargar configuracion: Valor inválido para cpu_max: 150.000000 (debe estar entre 0.0 y 100.0)
```

- Paso 2: `curl` no conecta (`HTTP 000`), porque el servidor no llegó a arrancar.

## 5. Plantilla de registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
| --- | --- | --- | --- | --- |
| PULSE-ALRT-01 | | | | |
| PULSE-ALRT-02 | | | | |
| PULSE-ALRT-03 | | | | |
| PULSE-ALRT-04 | | | | |
| PULSE-ALRT-05 | | | | |
| PULSE-ALRT-06 | | | | |
| PULSE-ALRT-07 | | | | |
| PULSE-ALRT-08 | | | | |
| PULSE-ALRT-09 | | | | |
| PULSE-ALRT-10 | | | | |
| PULSE-ALRT-11 | | | | |
| PULSE-ALRT-12 | | | | |
| PULSE-ALRT-13 | | | | |
