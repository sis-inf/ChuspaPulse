# Plan de pruebas manuales: endpoint de historial y persistencia SQLite

## 1. Objetivo y alcance

Planificar las pruebas manuales del historial de métricas expuesto por HTTP y de su persistencia en SQLite, basadas en
el comportamiento vigente en `dev` de:

- `src/http/handler_history.cpp`: endpoint de historial y validación de parámetros.
- `src/storage/storage.cpp`: apertura o creación de la base, guardado de snapshots y consulta `history()`.
- `src/storage/schema.cpp`: creación idempotente de las tablas `snapshots` y `alerts` y sus índices.

### Ruta y parámetros reales en `dev`

El issue menciona `GET /history` con `from`/`to`/`limit`. En `dev` el endpoint registrado es
**`GET /metrics/history`** y sus únicos parámetros son **`desde`**, **`hasta`** y **`limite`**:

| Parámetro | Valor por defecto | Valores aceptados |
| --- | --- | --- |
| `desde` | ahora menos 3600 s (última hora) | entero de 64 bits mayor o igual a 0 (segundos Unix) |
| `hasta` | 0 (sin límite superior) | 0, o entero mayor o igual a `desde` |
| `limite` | 1000 | entero entre 1 y 10000 |

Cualquier otro nombre de parámetro (incluidos `from`, `to` y `limit`) responde 400, y `GET /history` responde 404.
Los casos usan la ruta y los nombres reales, y PULSE-SQL-09 documenta la diferencia.

### Cubre

- Creación automática del archivo `.db`, de las tablas y de los índices.
- Crecimiento de registros en `snapshots` según el intervalo de muestreo.
- `GET /metrics/history` sin parámetros y con `desde`, `hasta` y `limite`; formato JSON de la respuesta.
- Rango invertido, parámetros no numéricos, fuera de rango, repetidos y no soportados.
- Timestamps de 64 bits (posteriores a 2038).
- Conservación de los datos tras reiniciar el agente.

### Fuera de esta suite

- Rotación de registros (`setMaxEntries`), exportación CSV y tabla `alerts` (solo se comprueba que exista).
- Otros endpoints (`/metrics`, `/alerts`, `/health`, etc.) y otros formatos de salida: el historial HTTP usa siempre
  el formateador JSON.
- Rendimiento con bases grandes y ejecución en Windows o macOS.

## 2. Entorno y precondiciones

- Linux (Ubuntu/Debian o WSL) con `cmake`, `g++`, `curl` y `sqlite3` instalados, o el contenedor construido con el
  `Dockerfile` del repositorio.
- Binario `chuspapulse` compilado con CMake desde la raíz del clon:

```bash
cmake -S . -B build && cmake --build build
```

  El ejecutable queda en `build/bin/chuspapulse`.
- Puerto `18080` libre (se usa en lugar del 8080 por defecto para no chocar con otra instancia).
- El agente se ejecuta desde un directorio sin `chuspapulse.toml` ni `pulso.toml`, para que use la configuración por
  defecto más las variables de entorno de la sección 3.
- Los timestamps son segundos Unix (`std::time(nullptr)`).
- La suite completa debe ejecutarse en menos de una hora desde PULSE-SQL-01: `Storage` conserva como máximo 3600
  snapshots y, con `--interval 1000`, a partir de la hora empieza a borrar los más antiguos, lo que cambiaría
  `MIN(timestamp)` en PULSE-SQL-04 y PULSE-SQL-13.
- Los casos se ejecutan en orden numérico, con el agente en marcha desde PULSE-SQL-01 salvo que el caso indique otra
  cosa.

### Alternativa con Docker

```bash
docker build -t chuspapulse .
mkdir -p /tmp/pulse-sql
docker run --rm --name pulse-sql -p 18080:8080 --user "$(id -u):$(id -g)" -e CHUSPAPULSE_STORAGE_RUTA_DB=/data/pulse.db -v /tmp/pulse-sql:/data chuspapulse --interval 1000
```

La imagen no incluye `sqlite3`, así que las consultas de la sección 3 se hacen desde el host sobre el directorio
montado `/tmp/pulse-sql`. `Storage` activa el modo WAL, por lo que las escrituras recientes pueden estar todavía en
`pulse.db-wal`: no copiar solo `pulse.db` con `docker cp` mientras el agente corre, porque se perderían los snapshots
recientes. Con el bind mount, `sqlite3 "$DB"` lee `pulse.db`, `pulse.db-wal` y `pulse.db-shm` en el mismo directorio.
`--user` hace que esos archivos pertenezcan al usuario del host, que así puede abrirlos.

## 3. Insumos embebidos listos para copiar

### Preparación y arranque

```bash
export REPO=~/ChuspaPulse
mkdir -p /tmp/pulse-sql && cd /tmp/pulse-sql
rm -f pulse.db pulse.db-wal pulse.db-shm
export DB=/tmp/pulse-sql/pulse.db
export BASE_URL=http://localhost:18080
CHUSPAPULSE_STORAGE_RUTA_DB=$DB CHUSPAPULSE_SERVIDOR_PUERTO=18080 "$REPO/build/bin/chuspapulse" --interval 1000
```

(`REPO` es la ruta del clon; ajustarla si es distinta). Las consultas se ejecutan en otra terminal, con las mismas
variables `DB` y `BASE_URL` exportadas.

### Comandos `curl`

```bash
curl -s -i "$BASE_URL/metrics/history"
curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/metrics/history?desde=0&limite=3"
curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/metrics/history?desde=T1&hasta=T2"
curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/metrics/history?desde=abc"
curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/metrics/history?from=0&to=10&limit=5"
curl -s -o /dev/null -w 'HTTP %{http_code}\n' "$BASE_URL/history"
```

### Consultas `sqlite3`

```bash
sqlite3 "$DB" ".tables"
sqlite3 "$DB" ".indexes snapshots"
sqlite3 "$DB" "SELECT COUNT(*) FROM snapshots;"
sqlite3 "$DB" "SELECT MIN(timestamp), MAX(timestamp) FROM snapshots;"
sqlite3 "$DB" "SELECT timestamp FROM snapshots ORDER BY timestamp ASC LIMIT 3;"
sqlite3 "$DB" "SELECT COUNT(*) FROM snapshots WHERE timestamp >= strftime('%s','now') - 3600;"
sqlite3 "$DB" "SELECT timestamp, typeof(timestamp) FROM snapshots WHERE timestamp = 4102444800;"
```

## 4. Casos de prueba

### PULSE-SQL-01 — Creación automática del archivo y de las tablas

- **Tipo:** Válido
- **Escenario:** el agente arranca sin base previa y la crea.
- **Datos de entrada concretos:** directorio `/tmp/pulse-sql` vacío; `CHUSPAPULSE_STORAGE_RUTA_DB=/tmp/pulse-sql/pulse.db`.

**Pasos de ejecución:**

1. Ejecutar la preparación de la sección 3 y comprobar con `ls /tmp/pulse-sql` que no hay archivos.
2. Arrancar el agente con el comando de la sección 3 y esperar 3 segundos.
3. En otra terminal, ejecutar `ls /tmp/pulse-sql`.
4. Ejecutar `sqlite3 "$DB" ".tables"` y `sqlite3 "$DB" ".indexes snapshots"`.

**Resultado esperado verificable:**

- El log del agente incluye `Base de datos: /tmp/pulse-sql/pulse.db`.
- `ls` muestra `pulse.db` (y los archivos `pulse.db-wal` y `pulse.db-shm` del modo WAL).
- `.tables` muestra `alerts` y `snapshots`; `.indexes snapshots` muestra `idx_snapshots_timestamp`.

### PULSE-SQL-02 — Crecimiento de registros por intervalo

- **Tipo:** Válido
- **Escenario:** el muestreo agrega una fila por intervalo.
- **Datos de entrada concretos:** agente con `--interval 1000` (1 segundo).

**Pasos de ejecución:**

1. Ejecutar `sqlite3 "$DB" "SELECT COUNT(*) FROM snapshots;"` y anotar el valor `N1`.
2. Esperar 10 segundos.
3. Repetir la consulta y anotar `N2`.

**Resultado esperado verificable:**
`N2 - N1` es aproximadamente 10 (una fila por segundo; se acepta entre 8 y 11 por el desfase del muestreo). El log
del agente muestra `Intervalo de muestreo: 1000 ms`.

### PULSE-SQL-03 — `GET /metrics/history` sin parámetros

- **Tipo:** Válido
- **Escenario:** consulta por defecto de la última hora.
- **Datos de entrada concretos:** `curl -s -i "$BASE_URL/metrics/history"`.

**Pasos de ejecución:**

1. Ejecutar el comando de los datos de entrada.
2. Ejecutar `sqlite3 "$DB" "SELECT COUNT(*) FROM snapshots WHERE timestamp >= strftime('%s','now') - 3600;"`.

**Resultado esperado verificable:**

- Código `HTTP/1.1 200` y `Content-Type: application/json`.
- El cuerpo tiene la forma `{"snapshots":[...],"total":N}` (claves en orden alfabético); cada snapshot tiene
  `timestamp` y un arreglo `metricas` cuyos elementos tienen `nombre`, `valor`, `unidad` y `timestamp`.
- Los `timestamp` de `snapshots` van en orden ascendente.
- `total` coincide con el conteo de `sqlite3` del paso 2 (puede diferir en 1 o 2 por los snapshots guardados entre
  ambas consultas) y nunca supera 1000.

### PULSE-SQL-04 — Filtro por `desde` y `hasta`

- **Tipo:** Válido
- **Escenario:** consulta de un rango cerrado de tiempo.
- **Datos de entrada concretos:** `T1` = `MIN(timestamp)` de la base y `T2` = `T1 + 5`.

**Pasos de ejecución:**

1. Obtener `T1` con `sqlite3 "$DB" "SELECT MIN(timestamp) FROM snapshots;"` y calcular `T2 = T1 + 5`.
2. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/metrics/history?desde=T1&hasta=T2"` reemplazando `T1` y
   `T2` por los valores.
3. Ejecutar `sqlite3 "$DB" "SELECT COUNT(*) FROM snapshots WHERE timestamp BETWEEN T1 AND T2;"` con los mismos
   valores.

**Resultado esperado verificable:**
`HTTP 200`; `total` es igual al conteo del paso 3 y todos los `timestamp` devueltos están entre `T1` y `T2`,
inclusive.

### PULSE-SQL-05 — Parámetro `limite`

- **Tipo:** Válido
- **Escenario:** se piden solo los 3 snapshots más antiguos.
- **Datos de entrada concretos:** `desde=0&limite=3`.

**Pasos de ejecución:**

1. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/metrics/history?desde=0&limite=3"`.
2. Ejecutar `sqlite3 "$DB" "SELECT timestamp FROM snapshots ORDER BY timestamp ASC LIMIT 3;"`.

**Resultado esperado verificable:**
`HTTP 200`, `"total":3` y los tres `timestamp` de `snapshots` coinciden, en el mismo orden, con los del paso 2.

### PULSE-SQL-06 — Límites de `limite`

- **Tipo:** Borde
- **Escenario:** valores mínimo, máximo y fuera de rango de `limite`.
- **Datos de entrada concretos:** `limite=1`, `limite=10000`, `limite=0` y `limite=10001` (con `desde=0`).

**Pasos de ejecución:**

1. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/metrics/history?desde=0&limite=1"`.
2. Repetir con `limite=10000`, `limite=0` y `limite=10001`.

**Resultado esperado verificable:**

- `limite=1`: `HTTP 200` y `"total":1`.
- `limite=10000`: `HTTP 200`.
- `limite=0` y `limite=10001`: `HTTP 400` con
  `{"error":"parametro invalido: limite debe ser un entero entre 1 y 10000"}`.

### PULSE-SQL-07 — Rango invertido (`desde` mayor que `hasta`)

- **Tipo:** Inválido
- **Escenario:** el límite superior es menor que el inferior.
- **Datos de entrada concretos:** `desde=2000000000&hasta=1000000000`; como borde, `desde=1000000000&hasta=1000000000`.

**Pasos de ejecución:**

1. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/metrics/history?desde=2000000000&hasta=1000000000"`.
2. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/metrics/history?desde=1000000000&hasta=1000000000"`.

**Resultado esperado verificable:**

- Paso 1: `HTTP 400` con
  `{"error":"parametro invalido: hasta debe ser 0 o un entero mayor o igual a desde"}`.
- Paso 2: `HTTP 200` (rango de un solo segundo; `"total":0` si no hay datos en ese instante).

### PULSE-SQL-08 — Parámetros no numéricos o negativos

- **Tipo:** Inválido
- **Escenario:** valores que no son enteros válidos.
- **Datos de entrada concretos:** `desde=abc`, `desde=1.5`, `desde=-1`, `hasta=xyz` y `limite=diez`.

**Pasos de ejecución:**

1. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/metrics/history?desde=abc"`.
2. Repetir con cada uno de los otros valores de los datos de entrada, uno por petición.

**Resultado esperado verificable:**
Todas las peticiones responden `HTTP 400`:

- `desde=abc`, `desde=1.5` y `desde=-1`:
  `{"error":"parametro invalido: desde debe ser un entero mayor o igual a 0"}`.
- `hasta=xyz`: `{"error":"parametro invalido: hasta debe ser 0 o un entero mayor o igual a desde"}`.
- `limite=diez`: `{"error":"parametro invalido: limite debe ser un entero entre 1 y 10000"}`.

### PULSE-SQL-09 — Ruta y nombres de parámetros del issue (`/history`, `from`, `to`, `limit`)

- **Tipo:** Inválido
- **Escenario:** se usan la ruta y los nombres que menciona el issue en lugar de los de `dev`.
- **Datos de entrada concretos:** `GET /history` y `GET /metrics/history?from=0&to=10&limit=5`.

**Pasos de ejecución:**

1. Ejecutar `curl -s -o /dev/null -w 'HTTP %{http_code}\n' "$BASE_URL/history"`.
2. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/metrics/history?from=0&to=10&limit=5"`.

**Resultado esperado verificable:**

- Paso 1: `HTTP 404`.
- Paso 2: `HTTP 400` con
  `{"error":"parametro no soportado: solo se admiten desde, hasta y limite"}`.

### PULSE-SQL-10 — Parámetro repetido

- **Tipo:** Inválido
- **Escenario:** el mismo parámetro aparece dos veces.
- **Datos de entrada concretos:** `desde=1&desde=2`.

**Pasos de ejecución:**

1. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/metrics/history?desde=1&desde=2"`.

**Resultado esperado verificable:**
`HTTP 400` con `{"error":"parametro repetido"}`.

### PULSE-SQL-11 — Timestamps de 64 bits

- **Tipo:** Borde
- **Escenario:** valores posteriores a 2038 (fuera de un entero de 32 bits) en la base y en los parámetros.
- **Datos de entrada concretos:** fila con `timestamp` `4102444800` (1 de enero de 2100); `desde=9223372036854775807`
  (máximo de 64 bits) y `desde=9223372036854775808` (desborda 64 bits).

**Pasos de ejecución:**

1. Insertar la fila: `sqlite3 "$DB" "INSERT INTO snapshots (timestamp) VALUES (4102444800);"` (si responde
   `database is locked` porque el agente está escribiendo, repetir el comando).
2. Ejecutar `sqlite3 "$DB" "SELECT timestamp, typeof(timestamp) FROM snapshots WHERE timestamp = 4102444800;"`.
3. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/metrics/history?desde=4102444800&hasta=4102444800"`.
4. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/metrics/history?desde=9223372036854775807"`.
5. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/metrics/history?desde=9223372036854775808"`.
6. Borrar la fila de prueba: `sqlite3 "$DB" "DELETE FROM snapshots WHERE timestamp = 4102444800;"`.

**Resultado esperado verificable:**

- Paso 2: `4102444800|integer`.
- Paso 3: `HTTP 200`, `"total":1` y el snapshot devuelto tiene `"timestamp":4102444800`.
- Paso 4: `HTTP 200` y `"total":0`.
- Paso 5: `HTTP 400` con `{"error":"parametro invalido: desde debe ser un entero mayor o igual a 0"}`.

### PULSE-SQL-12 — `hasta=0` equivale a sin límite superior

- **Tipo:** Borde
- **Escenario:** `hasta=0` explícito se comporta como no enviar `hasta`.
- **Datos de entrada concretos:** `desde=0&hasta=0&limite=10000` frente a `desde=0&limite=10000`.

**Pasos de ejecución:**

1. Ejecutar las dos consultas de los datos de entrada, una tras otra.
2. Comparar el valor de `total` de ambas respuestas.

**Resultado esperado verificable:**
Ambas responden `HTTP 200` y el mismo `total` (o el segundo mayor en 1 o 2, por los snapshots guardados entre ambas
peticiones).

### PULSE-SQL-13 — Conservación de datos tras reiniciar el agente

- **Tipo:** Válido
- **Escenario:** los datos guardados siguen disponibles después de un reinicio.
- **Datos de entrada concretos:** misma `CHUSPAPULSE_STORAGE_RUTA_DB` antes y después del reinicio.

**Pasos de ejecución:**

1. Ejecutar `sqlite3 "$DB" "SELECT COUNT(*), MIN(timestamp) FROM snapshots;"` y anotar `N` y `TMIN`.
2. Detener el agente con `Ctrl+C` y comprobar con `ls /tmp/pulse-sql` que `pulse.db` sigue existiendo.
3. Volver a arrancar el agente con el mismo comando de la sección 3 y esperar 3 segundos.
4. Ejecutar `curl -s -w '\nHTTP %{http_code}\n' "$BASE_URL/metrics/history?desde=0&limite=3"`.
5. Repetir la consulta del paso 1.

**Resultado esperado verificable:**

- El agente arranca sin errores sobre la base existente (el esquema es idempotente).
- Paso 4: el primer `timestamp` devuelto es `TMIN`.
- Paso 5: el conteo es mayor o igual a `N` y `MIN(timestamp)` sigue siendo `TMIN`.

## 5. Plantilla de registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
| --- | --- | --- | --- | --- |
| PULSE-SQL-01 | | | | |
| PULSE-SQL-02 | | | | |
| PULSE-SQL-03 | | | | |
| PULSE-SQL-04 | | | | |
| PULSE-SQL-05 | | | | |
| PULSE-SQL-06 | | | | |
| PULSE-SQL-07 | | | | |
| PULSE-SQL-08 | | | | |
| PULSE-SQL-09 | | | | |
| PULSE-SQL-10 | | | | |
| PULSE-SQL-11 | | | | |
| PULSE-SQL-12 | | | | |
| PULSE-SQL-13 | | | | |
