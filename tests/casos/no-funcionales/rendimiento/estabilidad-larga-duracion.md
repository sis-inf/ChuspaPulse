# Plan de pruebas manuales: estabilidad en larga duración y crecimiento de SQLite

Complementa `tests/casos/no-funcionales/rendimiento/caso-overhead-sampler.md`.

## Objetivo y alcance

**Objetivo:** observar de forma manual el consumo de memoria (RSS) y CPU del proceso `chuspapulse`, el crecimiento del archivo `chuspapulse.db`, la política de retención y los tiempos de respuesta de `/metrics/history` durante ejecuciones continuas con intervalos de muestreo cortos.

**Cubierto por esta suite** (según la implementación vigente en `dev`):

| Elemento | Archivo de referencia | Qué se verifica |
|---|---|---|
| Bucle del sampler | `src/sampler/sampler.cpp` | Cada ciclo recolecta, guarda con `storage_.save()` y espera `intervaloMs_` ms; los errores de guardado se registran en stderr sin detener el bucle. |
| Opción `--interval <ms>` | `src/cli/arg_parser.cpp` | Intervalo en **milisegundos**; solo acepta dígitos y un rango `INTERVALO_MIN_MS` a `INTERVALO_MAX_MS`; prevalece sobre `sampler.intervalo_segundos` (`resolver_intervalo_ms`). |
| Persistencia | `src/storage/storage.cpp` | Inserción por snapshot en la tabla `snapshots`, modo `PRAGMA journal_mode=WAL` (archivos `chuspapulse.db`, `chuspapulse.db-wal` y `chuspapulse.db-shm`). |
| Retención | `src/storage/storage.cpp`, `src/storage/storage.hpp` | Tras cada `save()`, `pruneSnapshots` borra las filas más antiguas cuando hay más de `maxEntries_` (3600 por defecto; `setMaxEntries` no se invoca desde `main`). No hay `VACUUM`. |
| `GET /metrics/history` | `src/http/handler_history.cpp`, `Storage::history` | Tiempo de respuesta con volumen acumulado; parámetros `desde`, `hasta` y `limite` (1 a 10000, por defecto 1000). |

**Nota sobre `--interval`:** el issue de origen pide la ejecución continua con `--interval 1`, pero la opción está en milisegundos (`arg_parser.cpp`: `--interval <ms> Intervalo de muestreo en milisegundos`). Por eso:

- la ejecución continua de 30 minutos usa `--interval 1000` (una muestra por segundo, como en `caso-overhead-sampler.md`);
- `--interval 1` se prueba como caso de borde de duración corta (`PULSE-PERF-05` y `PULSE-PERF-07`);
- `--interval 100` se usa para alcanzar el límite de retención (3600 filas) en pocos minutos (`PULSE-PERF-04`), ya que a una muestra por segundo se necesitaría una hora.

**Fuera de alcance:**

- Exactitud de los valores de CPU, RAM, disco y red recolectados.
- Seguridad de los endpoints y validación exhaustiva de parámetros (cubiertas en `tests/casos/no-funcionales/seguridad/`).
- Endpoints distintos de `/metrics/history`.
- Ejecuciones de más de 30 minutos, pruebas de carga HTTP concurrente y modo `--once`.
- Recarga de configuración por `SIGHUP`.

## Entorno y precondiciones

- **Sistema:** Linux (Ubuntu/Debian o WSL2) o contenedor construido con el `Dockerfile` del repositorio.
- **Herramientas:** `cmake` (3.16+), `g++`, `curl`, `sqlite3`, `ps` (paquete `procps`) y `stat`.
- **Binario compilado** desde la raíz del repositorio:

  ```bash
  cmake -S . -B build && cmake --build build
  export BIN="$PWD/build/bin/chuspapulse"
  export BASE="http://127.0.0.1:18080"
  git rev-parse --short HEAD
  ```

  El último comando da el commit SHA que se registra en el informe.

- **Directorio limpio por caso:** cada caso empieza con `cd "$(mktemp -d)"`. No existe `chuspapulse.toml` ni `pulso.toml`, y `chuspapulse.db` (ruta por defecto) se crea vacía en ese directorio.
- **Puerto de prueba:** `18080`. Antes de cada caso, `ss -ltn | grep ':18080 '` no debe mostrar nada.
- **Máquina en reposo:** sin compilaciones ni otras cargas pesadas durante las mediciones.
- **Arranque con intervalo `MS` (A):**

  ```bash
  CHUSPAPULSE_SERVIDOR_PUERTO=18080 "$BIN" --interval MS > server.log 2>&1 & echo $! > pid; sleep 3
  ```

- **Detención (D):**

  ```bash
  kill "$(cat pid)"
  ```

- **Muestreo periódico (M):** registra cada 60 s el tiempo transcurrido, RSS (KiB), %CPU, tiempo de CPU acumulado, tamaño de los archivos SQLite y número de filas. Se lanza en segundo plano y se detiene con `kill "$(cat mon.pid)"`.

  ```bash
  ( echo "etime,rss_kib,pcpu,cputime,db_bytes,wal_bytes,filas"; while kill -0 "$(cat pid)" 2>/dev/null; do echo "$(ps -o etimes=,rss=,%cpu=,cputimes= -p "$(cat pid)" | awk '{print $1","$2","$3","$4}'),$(stat -c %s chuspapulse.db 2>/dev/null || echo 0),$(stat -c %s chuspapulse.db-wal 2>/dev/null || echo 0),$(sqlite3 chuspapulse.db 'SELECT COUNT(*) FROM snapshots;' 2>/dev/null)"; sleep 60; done ) > mon.csv & echo $! > mon.pid
  ```

  `%cpu` de `ps` es el promedio desde el arranque. El uso de CPU de un intervalo se calcula como `(cputime_fin - cputime_inicio) / (etime_fin - etime_inicio) × 100`.

## Casos de prueba

### PULSE-PERF-01: intervalo efectivo y ritmo de inserción con `--interval 1000`

- **Tipo:** Válido
- **Escenario:** comprobar que `--interval` se interpreta en milisegundos y que se inserta como máximo una fila por segundo.
- **Datos de entrada concretos:** `--interval 1000`, duración de 60 s.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque (A) con `MS=1000`.
  3. `grep 'Intervalo de muestreo' server.log`
  4. `sqlite3 chuspapulse.db 'SELECT COUNT(*) FROM snapshots;'` y anotar el valor como `F0`.
  5. `sleep 60`
  6. `sqlite3 chuspapulse.db 'SELECT COUNT(*) FROM snapshots;'` y anotar el valor como `F1`.
  7. Detención (D).
- **Resultado esperado verificable:**
  - El paso 3 muestra `Intervalo de muestreo: 1000 ms`.
  - `F1 - F0` está entre `50` y `61` (cada ciclo dura al menos 1000 ms más el tiempo de recolección).

### PULSE-PERF-02: ejecución continua de 30 minutos, RSS y CPU con `ps`

- **Tipo:** Válido
- **Escenario:** el proceso se mantiene estable durante 30 minutos de muestreo a una muestra por segundo.
- **Datos de entrada concretos:** `--interval 1000`, duración de 1800 s, muestreo (M) cada 60 s.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque (A) con `MS=1000`.
  3. Muestreo (M).
  4. `sleep 1800`
  5. `kill -0 "$(cat pid)" && echo vivo`
  6. `kill "$(cat mon.pid)"; cat mon.csv`
  7. `grep -c -i 'error' server.log`
  8. No detener el proceso: se reutiliza en `PULSE-PERF-03` y `PULSE-PERF-10`.
- **Resultado esperado verificable:**
  - El paso 5 imprime `vivo`.
  - `mon.csv` tiene al menos 30 filas de datos.
  - El RSS de la última fila no supera en más de un 20 % el RSS de la fila correspondiente al minuto 5 (sin crecimiento sostenido de memoria).
  - El uso de CPU calculado entre el minuto 5 y el final, con la fórmula de (M), es menor o igual al 5 % (criterio de `caso-overhead-sampler.md`).
  - El paso 7 imprime `0`.

### PULSE-PERF-03: crecimiento de `chuspapulse.db` sin alcanzar la retención

- **Tipo:** Válido
- **Escenario:** con 1 muestra por segundo, 30 minutos no llegan a 3600 filas, así que el archivo crece de forma continua.
- **Datos de entrada concretos:** el proceso y el `mon.csv` de `PULSE-PERF-02`.
- **Pasos de ejecución:**
  1. En el directorio de `PULSE-PERF-02`: `cut -d, -f1,5,6,7 mon.csv`
  2. `sqlite3 chuspapulse.db 'SELECT COUNT(*), MIN(timestamp), MAX(timestamp) FROM snapshots;'`
  3. `ls -l chuspapulse.db*`
  4. Calcular los bytes por fila: `(db_bytes + wal_bytes de la última fila) / filas de la última fila`.
- **Resultado esperado verificable:**
  - La columna `filas` crece en cada medición y su último valor está entre `1500` y `1800`.
  - En el paso 2, `MAX(timestamp) - MIN(timestamp)` está entre `1700` y `1810` segundos.
  - `db_bytes + wal_bytes` no decrece entre mediciones de forma sostenida. El valor de bytes por fila se registra en el informe como referencia.

### PULSE-PERF-04: política de retención de 3600 filas con `--interval 100`

- **Tipo:** Borde
- **Escenario:** al superar `maxEntries_` (3600), cada `save()` borra las filas más antiguas.
- **Datos de entrada concretos:** `--interval 100`, hasta 20 minutos.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque (A) con `MS=100`.
  3. Muestreo (M).
  4. Repetir cada 60 s, hasta un máximo de 20 minutos: `sqlite3 chuspapulse.db 'SELECT COUNT(*), MIN(timestamp) FROM snapshots;'`. Parar cuando `COUNT(*)` llegue a 3600 y anotar el minuto.
  5. Esperar 3 minutos más y repetir el paso 4 tres veces, una por minuto.
  6. `kill "$(cat mon.pid)"; cat mon.csv`
  7. No detener el proceso: se reutiliza en `PULSE-PERF-06`.
- **Resultado esperado verificable:**
  - `COUNT(*)` llega a `3600` y en el paso 5 se mantiene en `3600`, nunca por encima.
  - En el paso 5, `MIN(timestamp)` aumenta en cada medición (se borran las filas más antiguas).
  - Si a los 20 minutos `COUNT(*)` no llega a 3600, el caso se marca como **Bloqueado** y se registra el ritmo real de inserción (filas por minuto).

### PULSE-PERF-05: muestreo extremo con `--interval 1`

- **Tipo:** Borde
- **Escenario:** el valor literal del issue (1 ms) en una ejecución corta y vigilada.
- **Datos de entrada concretos:** `--interval 1`, duración de 5 minutos.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --interval 99999999999; echo "exit=$?"` y anotar el rango permitido que muestra el mensaje (`permitido: MIN a MAX ms`).
  3. Si `MIN` es mayor que `1`: `"$BIN" --interval 1; echo "exit=$?"`, registrar el mensaje y terminar el caso.
  4. Si `MIN` es `1`: arranque (A) con `MS=1` y muestreo (M).
  5. `sleep 300`
  6. `kill -0 "$(cat pid)" && echo vivo`
  7. `sqlite3 chuspapulse.db 'SELECT COUNT(*) FROM snapshots;'`
  8. `kill "$(cat mon.pid)"; cat mon.csv`
  9. `grep -i 'error' server.log | sort | uniq -c | head`
  10. Detención (D).
- **Resultado esperado verificable:**
  - Si `MIN > 1`: el paso 3 termina con un `exit` distinto de `0` y un mensaje `--interval fuera de rango: 1 ms`.
  - Si `MIN = 1`: el paso 6 imprime `vivo`, el paso 7 imprime un valor menor o igual a `3600` y el paso 9 no muestra `Error al guardar snapshot`. El RSS y el uso de CPU se registran en el informe; un RSS final más de un 20 % mayor que el del minuto 1 se marca como Falla.

### PULSE-PERF-06: tiempos de respuesta de `/metrics/history` con 3600 filas

- **Tipo:** Válido
- **Escenario:** consultas al historial con la tabla llena por la retención.
- **Datos de entrada concretos:** el proceso de `PULSE-PERF-04` (3600 filas) y las consultas `limite=1000`, `limite=10000` y `desde=0&limite=10000`, 10 veces cada una.
- **Pasos de ejecución:**
  1. En el directorio de `PULSE-PERF-04`: `sqlite3 chuspapulse.db 'SELECT COUNT(*) FROM snapshots;'`
  2. `for q in 'limite=1000' 'limite=10000' 'desde=0&limite=10000'; do for i in $(seq 1 10); do curl -s -o /dev/null -w "$q %{http_code} %{time_total} %{size_download}\n" "$BASE/metrics/history?$q"; done; done | tee tiempos.txt`
  3. `awk '{print $1, $3}' tiempos.txt | sort -k1,1 -k2,2n | awk '{a[$1]=$2} END {for (k in a) print k, "max=" a[k]}'`
  4. Detención (D).
- **Resultado esperado verificable:**
  - El paso 1 imprime `3600`.
  - Las 30 respuestas del paso 2 tienen código `200`.
  - En el paso 3, el tiempo máximo de cada consulta es menor de `1` segundo.
  - `size_download` de `limite=10000` es mayor que el de `limite=1000` (devuelve más filas).

### PULSE-PERF-07: `/metrics/history` durante escritura intensiva con `--interval 1`

- **Tipo:** Borde
- **Escenario:** consultas al historial mientras el sampler inserta y borra filas a máxima frecuencia.
- **Datos de entrada concretos:** `--interval 1` (o el `MIN` obtenido en `PULSE-PERF-05`), 60 consultas `limite=10000`, una por segundo.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque (A) con `MS=1` (o `MS=MIN`) y `sleep 60`.
  3. `for i in $(seq 1 60); do curl -s -o /dev/null -w '%{http_code} %{time_total}\n' "$BASE/metrics/history?limite=10000"; sleep 1; done | tee tiempos.txt`
  4. `cut -d' ' -f1 tiempos.txt | sort | uniq -c`
  5. `sort -k2,2n tiempos.txt | tail -1`
  6. `grep -i 'error' server.log | sort | uniq -c | head`
  7. Detención (D).
- **Resultado esperado verificable:**
  - El paso 4 muestra solo `200`; ningún `500`.
  - El paso 5 muestra un tiempo máximo menor de `2` segundos.
  - El paso 6 no muestra `Error al guardar snapshot` ni mensajes de base de datos bloqueada.

### PULSE-PERF-08: valores inválidos de `--interval`

- **Tipo:** Inválido
- **Escenario:** el proceso no debe arrancar el muestreo con un intervalo inválido.
- **Datos de entrada concretos:** `0`, `-1`, `1s`, `abc`, `""` (vacío), `1.5`, `99999999999` y la opción sin valor.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `for v in 0 -1 1s abc "" 1.5 99999999999; do timeout 5 "$BIN" --interval "$v" > "srv.log" 2>&1; echo "valor='$v' exit=$?"; head -2 srv.log; done`
  3. `timeout 5 "$BIN" --interval; echo "sin-valor exit=$?"`
- **Resultado esperado verificable:**
  - Cada valor termina con un `exit` distinto de `0` y de `124` (`124` indica que siguió corriendo).
  - `-1`, `1s`, `abc`, vacío y `1.5` muestran `--interval debe ser un entero positivo en milisegundos`.
  - `0` (si `MIN > 0`) y `99999999999` muestran `--interval fuera de rango`.
  - El paso 3 muestra `falta valor para --interval`.

### PULSE-PERF-09: tamaño del archivo tras la retención (sin `VACUUM`)

- **Tipo:** Borde
- **Escenario:** el `DELETE` de la retención libera páginas pero no reduce el archivo; con la tabla llena, el tamaño debería estabilizarse.
- **Datos de entrada concretos:** el `mon.csv` y la base de `PULSE-PERF-04`, después de detener el proceso.
- **Pasos de ejecución:**
  1. En el directorio de `PULSE-PERF-04`: `cut -d, -f1,5,6,7 mon.csv`
  2. `sqlite3 chuspapulse.db 'PRAGMA page_count; PRAGMA freelist_count; PRAGMA page_size; PRAGMA integrity_check;'`
  3. `ls -l chuspapulse.db*`
- **Resultado esperado verificable:**
  - Desde la primera medición con `filas = 3600`, `db_bytes + wal_bytes` no aumenta más de un 10 % hasta la última medición.
  - `PRAGMA integrity_check` imprime `ok`.
  - `page_count`, `freelist_count` y el tamaño final se registran en el informe.

### PULSE-PERF-10: parada limpia tras la ejecución larga

- **Tipo:** Válido
- **Escenario:** tras 30 minutos de ejecución, el proceso termina con `SIGTERM` sin dejar la base corrupta.
- **Datos de entrada concretos:** el proceso de `PULSE-PERF-02`.
- **Pasos de ejecución:**
  1. En el directorio de `PULSE-PERF-02`: `date +%s; kill "$(cat pid)"; while kill -0 "$(cat pid)" 2>/dev/null; do sleep 0.5; done; date +%s`
  2. `sqlite3 chuspapulse.db 'PRAGMA integrity_check; SELECT COUNT(*) FROM snapshots;'`
  3. `tail -5 server.log`
- **Resultado esperado verificable:**
  - La diferencia entre las dos marcas de tiempo del paso 1 es de `5` segundos o menos.
  - El paso 2 imprime `ok` y el mismo número de filas que la última medición de `PULSE-PERF-03` (con una diferencia máxima de 60).

### PULSE-PERF-11: reinicio con una base que ya tiene 3600 filas

- **Tipo:** Borde
- **Escenario:** al reiniciar sobre una base llena, la retención se mantiene desde el primer `save()`.
- **Datos de entrada concretos:** la base de `PULSE-PERF-04`, `--interval 1000`, 60 s.
- **Pasos de ejecución:**
  1. En el directorio de `PULSE-PERF-04`: `sqlite3 chuspapulse.db 'SELECT COUNT(*), MAX(timestamp) FROM snapshots;'`
  2. Arranque (A) con `MS=1000` y `sleep 60`.
  3. `sqlite3 chuspapulse.db 'SELECT COUNT(*), MAX(timestamp) FROM snapshots;'`
  4. Detención (D).
- **Resultado esperado verificable:**
  - Los pasos 1 y 3 imprimen `3600` filas.
  - En el paso 3, `MAX(timestamp)` es mayor que en el paso 1 (se insertaron filas nuevas y se borraron las antiguas).

## Plantilla de registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-PERF-01 | | | | |
| PULSE-PERF-02 | | | | |
| PULSE-PERF-03 | | | | |
| PULSE-PERF-04 | | | | |
| PULSE-PERF-05 | | | | |
| PULSE-PERF-06 | | | | |
| PULSE-PERF-07 | | | | |
| PULSE-PERF-08 | | | | |
| PULSE-PERF-09 | | | | |
| PULSE-PERF-10 | | | | |
| PULSE-PERF-11 | | | | |
