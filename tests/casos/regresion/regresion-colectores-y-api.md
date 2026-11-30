# Suite de regresión manual: colectores, SQLite y API HTTP

## Objetivo y alcance

**Objetivo:** detectar regresiones después de cambios en colectores, formateadores o handlers HTTP, verificando de forma periódica que los nombres de métricas son coherentes entre formatos, que el historial persiste tras reinicios, que los endpoints mantienen sus respuestas ante parámetros, que las alertas se activan según los umbrales y que la base SQLite queda íntegra.

**Cubierto por esta suite** (según la implementación vigente en `dev`):

| Elemento | Archivo de referencia | Qué se verifica |
|---|---|---|
| `chuspapulse --once --format json\|csv\|prometheus` | `src/main.cpp` (`run_once_mode`), `src/formatters/formatter_json.cpp`, `formatter_csv.cpp`, `formatter_prometheus.cpp` | Coherencia de nombres entre JSON (`"nombre"`) y Prometheus (`chuspapulse_` + nombre con `.` cambiado por `_`); cabecera y columnas del CSV. |
| `GET /metrics` y `GET /metrics/prometheus` | `src/http/handler_metrics.cpp`, `handler_prometheus.cpp` | Exposición Prometheus del último snapshot guardado; rechazo de parámetros con 400. |
| `GET /metrics/history` | `src/http/handler_history.cpp`, `src/storage/storage.cpp` | Nombres de las 10 métricas persistidas e integridad del historial tras reiniciar. |
| `GET /version` | `src/http/handler_version.cpp`, `src/main.cpp` | No regresión: `/version?param=1` responde 400. |
| `GET /alerts` y `GET /alerts/history` | `src/http/handler_alerts.cpp`, `handler_alerts_history.cpp`, `src/main.cpp` | Alertas activas según `cpu_max`, `ram_max` y `disco_max`; validación de `limite` (1 a 1000) y `offset`. |
| `GET /health` y `GET /ready` | `src/main.cpp` | Disponibilidad básica del servicio. |
| Base SQLite | `src/storage/storage.cpp` | Esquema de `snapshots`, modo WAL, retención (máximo 3600 filas) e `integrity_check`. |

**Métricas de referencia:**

- SQLite guarda 10 métricas por snapshot (`Storage::save` / `rowToSnapshot`): `cpu.usage`, `cpu.cores`, `memory.total`, `memory.used`, `memory.available`, `disk.total`, `disk.used`, `disk.free`, `network.rx_bytes` y `network.tx_bytes`. `/metrics`, `/metrics/prometheus` y `/metrics/history` se construyen desde ahí.
- `--once` usa los colectores en vivo (CPU, memoria, batería, disco, red, procesos, loadavg, uptime y temperatura), por lo que puede incluir más métricas que las persistidas.
- El CSV tiene columnas fijas: `timestamp,cpu_pct,ram_used_mb,ram_total_mb,disk_used_gb,disk_total_gb,net_rx_kb,net_tx_kb`, derivadas de `cpu.usage`, `memory.used`, `memory.total`, `disk.used`, `disk.total`, `network.rx_bytes` y `network.tx_bytes`. Una columna sin su métrica queda en `0.00` sin error, por eso un cambio de nombre en un colector solo se detecta comparando formatos.

**Nota sobre nombres:** el issue de origen menciona `/history`; la ruta registrada en el código vigente es `/metrics/history`.

**Fuera de alcance:**

- Exactitud de los valores medidos frente a herramientas del sistema.
- Formato `text` de `--once`.
- Seguridad, binding y puertos (cubiertos en `tests/casos/no-funcionales/seguridad/exposicion-http-y-config.md`).
- Rendimiento y ejecuciones largas (cubiertos en `tests/casos/no-funcionales/rendimiento/estabilidad-larga-duracion.md`).
- Recarga de configuración por `SIGHUP` y endpoint `/config`.

## Entorno y precondiciones

- **Sistema:** Linux (Ubuntu/Debian o WSL2) o contenedor construido con el `Dockerfile` del repositorio.
- **Herramientas:** `cmake` (3.16+), `g++`, `curl`, `sqlite3`, `awk`, `diff` y `ss`.
- **Binario compilado** desde la raíz del repositorio:

  ```bash
  cmake -S . -B build && cmake --build build
  export BIN="$PWD/build/bin/chuspapulse"
  export BASE="http://127.0.0.1:18080"
  git rev-parse --short HEAD
  ```

  El último comando da el commit SHA que se registra en el informe.

- **Directorio limpio por caso:** salvo que el caso diga otra cosa, cada caso empieza con `cd "$(mktemp -d)"`. Así no existe `chuspapulse.toml` ni `pulso.toml` (configuración por defecto) y `chuspapulse.db` se crea vacía.
- **Puerto de prueba:** `18080`. Antes de cada caso, `ss -ltn | grep ':18080 '` no debe mostrar nada.
- **Arranque estándar (A):** muestreo cada 1000 ms.

  ```bash
  CHUSPAPULSE_SERVIDOR_PUERTO=18080 "$BIN" --interval 1000 > server.log 2>&1 & echo $! > pid; sleep 5
  ```

- **Detención (D):**

  ```bash
  kill "$(cat pid)"; while kill -0 "$(cat pid)" 2>/dev/null; do sleep 0.5; done
  ```

## Casos de prueba

### PULSE-REG-01: nombres coherentes entre JSON y Prometheus en `--once`

- **Tipo:** Válido
- **Escenario:** cada métrica que aparece en JSON debe aparecer en Prometheus con su nombre normalizado, y viceversa.
- **Datos de entrada concretos:** `--once --format json` y `--once --format prometheus`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format json > once-json.out 2> once-json.err; echo "exit=$?"`
  3. `"$BIN" --once --format prometheus > once-prom.out 2> once-prom.err; echo "exit=$?"`
  4. `grep -o '"nombre":"[^"]*"' once-json.out | cut -d'"' -f4 | sed 's/{.*//; s/[^a-zA-Z0-9_]/_/g; s/^/chuspapulse_/' | sort -u > nombres-json.txt; wc -l < nombres-json.txt`
  5. `grep '^# TYPE ' once-prom.out | awk '{print $3}' | sort -u > nombres-prom.txt; wc -l < nombres-prom.txt`
  6. `diff nombres-json.txt nombres-prom.txt; echo "diff=$?"`
  7. `grep '^# TYPE ' once-prom.out | awk '{print $4}' | sort -u`
- **Resultado esperado verificable:**
  - Los pasos 2 y 3 terminan con `exit=0`.
  - Los pasos 4 y 5 imprimen el mismo número (mayor que `0`).
  - El paso 6 termina con `diff=0`. Si una diferencia muestra un sufijo hexadecimal de 8 caracteres, se debe a una colisión de nombres normalizados y se registra como Falla.
  - El paso 7 imprime solo `gauge`.

### PULSE-REG-02: cabecera y columnas del CSV en `--once`

- **Tipo:** Válido
- **Escenario:** el CSV mantiene su cabecera fija y cada columna recibe el valor de su métrica de origen.
- **Datos de entrada concretos:** `--once --format csv` y `--once --format json`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format csv > once-csv.out 2> once-csv.err; echo "exit=$?"`
  3. `grep -A1 '^timestamp,' once-csv.out | tee csv.txt`
  4. `tail -1 csv.txt | awk -F, '{print NF}'`
  5. `tail -1 csv.txt | awk -F, '{print "ram_total_mb=" $4, "disk_total_gb=" $6}'`
  6. `"$BIN" --once --format json 2>/dev/null | grep -o '"nombre":"\(memory\.total\|memory\.used\|disk\.total\|disk\.used\|cpu\.usage\|network\.rx_bytes\|network\.tx_bytes\)"' | sort -u`
- **Resultado esperado verificable:**
  - El paso 2 termina con `exit=0`.
  - La primera línea del paso 3 es exactamente `timestamp,cpu_pct,ram_used_mb,ram_total_mb,disk_used_gb,disk_total_gb,net_rx_kb,net_tx_kb`.
  - El paso 4 imprime `8`.
  - En el paso 5, `ram_total_mb` y `disk_total_gb` son mayores que `0.00`.
  - El paso 6 lista las 7 métricas de origen del CSV. Si falta alguna, su columna queda en `0.00` y el caso se marca como Falla, indicando la métrica que falta.

### PULSE-REG-03: mismos valores en JSON y CSV para métricas estables

- **Tipo:** Borde
- **Escenario:** la conversión de unidades del CSV es coherente con el valor crudo del JSON. Se usan `disk.total` y `memory.total`, que no cambian entre dos ejecuciones seguidas.
- **Datos de entrada concretos:** `--once --format json` seguido de `--once --format csv`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format json 2>/dev/null > j.out; "$BIN" --once --format csv 2>/dev/null | grep -A1 '^timestamp,' | tail -1 > c.txt`
  3. `grep -o '"nombre":"disk.total","timestamp":[0-9]*,"unidad":"[^"]*","valor":[0-9.e+]*' j.out | sed 's/.*"valor"://'` y anotar el valor como `DT` (bytes).
  4. `grep -o '"nombre":"memory.total","timestamp":[0-9]*,"unidad":"[^"]*","valor":[0-9.e+]*' j.out | sed 's/.*"valor"://'` y anotar el valor como `MT` (bytes).
  5. `awk -F, '{print "disk_total_gb=" $6, "ram_total_mb=" $4}' c.txt`
  6. `awk -v dt="DT" -v mt="MT" 'BEGIN {printf "esperado disk_total_gb=%.2f ram_total_mb=%.2f\n", dt/1073741824, mt/1048576}'` (reemplazando `DT` y `MT` por los valores anotados).
- **Resultado esperado verificable:**
  - Los valores del paso 5 coinciden con los del paso 6, con una diferencia máxima de `0.01`.
  - Si el paso 3 o el 4 no imprimen nada, la métrica no existe en JSON y el caso se marca como Falla (en el JSON de nlohmann las claves de cada métrica van en orden alfabético: `nombre`, `timestamp`, `unidad`, `valor`).

### PULSE-REG-04: familias Prometheus de `/metrics` y `/metrics/prometheus`

- **Tipo:** Válido
- **Escenario:** los dos endpoints Prometheus exponen las 10 métricas persistidas con nombres estables.
- **Datos de entrada concretos:** `GET /metrics` y `GET /metrics/prometheus` tras 5 s de muestreo.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A).
  3. `curl -s -D h1.txt "$BASE/metrics" -o m1.txt; grep -i '^content-type' h1.txt; head -1 h1.txt`
  4. `curl -s -D h2.txt "$BASE/metrics/prometheus" -o m2.txt; grep -i '^content-type' h2.txt; head -1 h2.txt`
  5. `grep '^# TYPE ' m1.txt | awk '{print $3}' | sort > f1.txt; cat f1.txt`
  6. `grep '^# TYPE ' m2.txt | awk '{print $3}' | sort > f2.txt; diff f1.txt f2.txt; echo "diff=$?"`
  7. Detención (D).
- **Resultado esperado verificable:**
  - Los pasos 3 y 4 devuelven `200` con `Content-Type: text/plain; version=0.0.4`.
  - El paso 5 lista exactamente estas 10 familias: `chuspapulse_cpu_cores`, `chuspapulse_cpu_usage`, `chuspapulse_disk_free`, `chuspapulse_disk_total`, `chuspapulse_disk_used`, `chuspapulse_memory_available`, `chuspapulse_memory_total`, `chuspapulse_memory_used`, `chuspapulse_network_rx_bytes` y `chuspapulse_network_tx_bytes`.
  - El paso 6 termina con `diff=0`.

### PULSE-REG-05: nombres de métricas en `/metrics/history`

- **Tipo:** Válido
- **Escenario:** cada snapshot del historial contiene las mismas 10 métricas, con los nombres internos con punto.
- **Datos de entrada concretos:** `GET /metrics/history?limite=5` tras al menos 5 snapshots.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A) y `sleep 5`.
  3. `curl -s -D h.txt "$BASE/metrics/history?limite=5" -o hist.json; head -1 h.txt; grep -i '^content-type' h.txt`
  4. `grep -o '"total":[0-9]*' hist.json`
  5. `grep -o '"nombre":"[^"]*"' hist.json | sort | uniq -c`
  6. Detención (D).
- **Resultado esperado verificable:**
  - El paso 3 devuelve `200` con `Content-Type: application/json`.
  - El paso 4 imprime `"total":5`.
  - El paso 5 lista exactamente las 10 métricas persistidas (`cpu.usage`, `cpu.cores`, `memory.total`, `memory.used`, `memory.available`, `disk.total`, `disk.used`, `disk.free`, `network.rx_bytes` y `network.tx_bytes`), cada una con un conteo de `5`.

### PULSE-REG-06: integridad de `/metrics/history` tras reiniciar

- **Tipo:** Borde
- **Escenario:** al detener y volver a arrancar sobre la misma base, el historial anterior se conserva y se agregan snapshots nuevos.
- **Datos de entrada concretos:** misma carpeta y misma `chuspapulse.db`; `GET /metrics/history?desde=0&limite=10000` antes y después del reinicio.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A) y `sleep 10`.
  3. `curl -s "$BASE/metrics/history?desde=0&limite=10000" > antes.json; grep -o '"total":[0-9]*' antes.json`
  4. Detención (D).
  5. `sqlite3 chuspapulse.db 'PRAGMA integrity_check; SELECT COUNT(*), MIN(timestamp) FROM snapshots;'`
  6. Arranque estándar (A) y `sleep 5`.
  7. `curl -s "$BASE/metrics/history?desde=0&limite=10000" > despues.json; grep -o '"total":[0-9]*' despues.json`
  8. `sqlite3 chuspapulse.db 'SELECT MIN(timestamp) FROM snapshots;'`
  9. Detención (D).
- **Resultado esperado verificable:**
  - El paso 5 imprime `ok`, un número de filas igual al `total` del paso 3 (diferencia máxima de 1, por el último ciclo antes de detener) y un `MIN(timestamp)`.
  - El `total` del paso 7 es mayor que el del paso 3.
  - El `MIN(timestamp)` del paso 8 es igual al del paso 5 (el historial anterior no se perdió).

### PULSE-REG-07: no regresión de `/version?param=1` y parámetros en endpoints Prometheus

- **Tipo:** Inválido
- **Escenario:** los endpoints sin parámetros deben seguir rechazando cualquier query string con 400.
- **Datos de entrada concretos:** `GET /version?param=1`, `GET /version`, `GET /metrics?x=1` y `GET /metrics/prometheus?x=1`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A).
  3. `curl -s -w '\n%{http_code}\n' "$BASE/version?param=1"`
  4. `curl -s -w '\n%{http_code}\n' "$BASE/version"`
  5. `curl -s -w '\n%{http_code}\n' "$BASE/metrics?x=1"`
  6. `curl -s -w '\n%{http_code}\n' "$BASE/metrics/prometheus?x=1"`
  7. Detención (D).
- **Resultado esperado verificable:**
  - El paso 3 devuelve `400` con el cuerpo `{"error":"parametros no soportados"}`.
  - El paso 4 devuelve `200` con un cuerpo `{"version": "X.Y.Z"}`.
  - Los pasos 5 y 6 devuelven `400` con el cuerpo `{"error":"parametros no soportados"}`.

### PULSE-REG-08: alertas activas con umbral de disco en 0

- **Tipo:** Válido
- **Escenario:** con `disco_max = 0.0`, el uso de disco siempre supera el umbral y la alerta de disco (id 3, la tercera registrada en `main.cpp`) debe aparecer activa y quedar en el historial.
- **Datos de entrada concretos:** `chuspapulse.toml` con `[umbrales]`, `cpu_max = 100.0`, `ram_max = 100.0` y `disco_max = 0.0`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `printf '[umbrales]\ncpu_max = 100.0\nram_max = 100.0\ndisco_max = 0.0\n' > chuspapulse.toml; cat chuspapulse.toml`
  3. Arranque estándar (A) y `sleep 5`.
  4. `grep 'GestorAlertas activo' server.log`
  5. `curl -s -w '\n%{http_code}\n' "$BASE/alerts" | tee alerts.json`
  6. `curl -s -w '\n%{http_code}\n' "$BASE/alerts/history?limite=10" | tee alerts-hist.json`
  7. `grep -c -i 'warn' server.log`
  8. Detención (D).
- **Resultado esperado verificable:**
  - El paso 4 muestra `Disco=0.000000%`.
  - El paso 5 devuelve `200` y un JSON `{"alerts": [...]}` con al menos un elemento con `"id": 3`, un `"message"` no vacío y un `"timestamp"` con formato `AAAA-MM-DDTHH:MM:SSZ`. No hay elementos con `"id": 1` ni `"id": 2`.
  - El paso 6 devuelve `200` y un arreglo JSON no vacío; cada elemento tiene las claves `id`, `timestamp`, `metrica`, `umbral`, `valor` y `mensaje`, y al menos uno tiene `umbral` igual a `0`.
  - El paso 7 imprime un valor mayor que `0` (la alerta disparada queda en el log como `warn`).

### PULSE-REG-09: sin alertas activas con umbrales en 100

- **Tipo:** Borde
- **Escenario:** con los tres umbrales en el máximo permitido (100.0) y el operador `>`, ninguna alerta debe estar activa.
- **Datos de entrada concretos:** `chuspapulse.toml` con `[umbrales]`, `cpu_max = 100.0`, `ram_max = 100.0` y `disco_max = 100.0`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `printf '[umbrales]\ncpu_max = 100.0\nram_max = 100.0\ndisco_max = 100.0\n' > chuspapulse.toml`
  3. Arranque estándar (A) y `sleep 5`.
  4. `curl -s "$BASE/alerts" | tr -d ' \n'; echo`
  5. `curl -s "$BASE/alerts/history?limite=10"; echo`
  6. Detención (D).
- **Resultado esperado verificable:**
  - El paso 4 imprime exactamente `{"alerts":[]}`.
  - El paso 5 imprime `[]`.

### PULSE-REG-10: validación de parámetros en `/alerts/history`

- **Tipo:** Inválido
- **Escenario:** `/alerts/history` solo admite `limite` (1 a 1000) y `offset` (mayor o igual a 0).
- **Datos de entrada concretos:** `limite=0`, `limite=1001`, `limite=abc`, `offset=-1`, `foo=1`, `limite=1` y `limite=1000&offset=0`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A).
  3. `for q in 'limite=0' 'limite=1001' 'limite=abc' 'offset=-1' 'foo=1' 'limite=1' 'limite=1000&offset=0'; do printf '%s -> ' "$q"; curl -s -w ' %{http_code}\n' "$BASE/alerts/history?$q"; done`
  4. Detención (D).
- **Resultado esperado verificable:**
  - `limite=0`, `limite=1001` y `limite=abc` devuelven `400` con `{"error":"parametro invalido: limite debe ser un entero entre 1 y 1000"}`.
  - `offset=-1` devuelve `400` con `{"error":"parametro invalido: offset debe ser un entero mayor o igual a 0"}`.
  - `foo=1` devuelve `400` con `{"error":"parametro no soportado: solo se admiten limite y offset"}`.
  - `limite=1` y `limite=1000&offset=0` devuelven `200` con un arreglo JSON.

### PULSE-REG-11: integridad y esquema de la base SQLite

- **Tipo:** Válido
- **Escenario:** tras una ejecución normal, la base es íntegra, usa WAL y la tabla `snapshots` conserva sus columnas.
- **Datos de entrada concretos:** `chuspapulse.db` tras 30 s de muestreo con `--interval 1000`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A) y `sleep 30`.
  3. Detención (D).
  4. `sqlite3 chuspapulse.db 'PRAGMA integrity_check;'`
  5. `sqlite3 chuspapulse.db 'PRAGMA journal_mode;'`
  6. `sqlite3 chuspapulse.db 'PRAGMA table_info(snapshots);' | cut -d'|' -f2`
  7. `sqlite3 chuspapulse.db '.tables'`
  8. `sqlite3 chuspapulse.db 'SELECT COUNT(*) FROM snapshots; SELECT COUNT(*) FROM snapshots WHERE timestamp <= 0 OR cpu_cores <= 0 OR memory_total <= 0 OR disk_total <= 0;'`
- **Resultado esperado verificable:**
  - El paso 4 imprime `ok`.
  - El paso 5 imprime `wal`.
  - El paso 6 incluye, en este orden relativo, `timestamp`, `cpu_usage`, `cpu_cores`, `memory_total`, `memory_used`, `memory_available`, `disk_total`, `disk_used`, `disk_free`, `network_rx_bytes` y `network_tx_bytes`.
  - Las tablas del paso 7 se registran en el informe (sirve de referencia para detectar cambios de esquema en ejecuciones futuras).
  - En el paso 8, la primera consulta da un valor entre `25` y `36`, y la segunda da `0`.

### PULSE-REG-12: umbral de alerta fuera de rango en la configuración

- **Tipo:** Inválido
- **Escenario:** un umbral fuera de 0.0–100.0 en el archivo de configuración impide arrancar.
- **Datos de entrada concretos:** `chuspapulse.toml` con `[umbrales]` y `cpu_max = 150.0`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `printf '[umbrales]\ncpu_max = 150.0\n' > chuspapulse.toml`
  3. `CHUSPAPULSE_SERVIDOR_PUERTO=18080 timeout 5 "$BIN" --interval 1000 > server.log 2>&1; echo "exit=$?"`
  4. `grep -i 'cpu_max' server.log`
  5. `ss -ltn | grep ':18080 '; echo "ss=$?"`
- **Resultado esperado verificable:**
  - El paso 3 termina con un `exit` distinto de `0` y de `124`.
  - El paso 4 muestra `Valor inválido para cpu_max: 150.000000 (debe estar entre 0.0 y 100.0)`.
  - El paso 5 termina con `ss=1`.

### PULSE-REG-13: disponibilidad de `/health` y `/ready`

- **Tipo:** Válido
- **Escenario:** comprobación básica de que el servicio responde tras arrancar.
- **Datos de entrada concretos:** `GET /health` y `GET /ready`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A).
  3. `curl -s -D h.txt "$BASE/health"; echo; head -1 h.txt; grep -i '^content-type' h.txt`
  4. `curl -s -w '\n%{http_code}\n' "$BASE/ready"`
  5. Detención (D).
- **Resultado esperado verificable:**
  - El paso 3 devuelve `200`, `Content-Type: application/json` y un cuerpo JSON válido.
  - El paso 4 devuelve `200`.
  - Los cuerpos de ambas respuestas se registran en el informe como referencia para futuras ejecuciones.

## Plantilla de registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-REG-01 | | | | |
| PULSE-REG-02 | | | | |
| PULSE-REG-03 | | | | |
| PULSE-REG-04 | | | | |
| PULSE-REG-05 | | | | |
| PULSE-REG-06 | | | | |
| PULSE-REG-07 | | | | |
| PULSE-REG-08 | | | | |
| PULSE-REG-09 | | | | |
| PULSE-REG-10 | | | | |
| PULSE-REG-11 | | | | |
| PULSE-REG-12 | | | | |
| PULSE-REG-13 | | | | |
