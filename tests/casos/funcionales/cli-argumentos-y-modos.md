# Plan de pruebas manuales: argumentos CLI, modos de ejecución y códigos de salida

## Objetivo y alcance

**Objetivo:** verificar de forma manual que el binario `chuspapulse` interpreta correctamente cada argumento de línea de comandos, que el modo `--once` produce una salida válida en cada formato, que `--interval` prevalece sobre el TOML, que `--metrics` filtra los colectores y que los argumentos desconocidos, fuera de rango o sin valor se rechazan con un mensaje claro y el código de salida esperado.

**Cubierto por esta suite** (según la implementación vigente en `dev`):

| Elemento | Archivo de referencia | Qué se verifica |
|---|---|---|
| Análisis de argumentos | `src/cli/arg_parser.cpp` (`analizar_argumentos`, `parse_metrics`, `print_help`), `src/cli/arg_parser.h` | Argumentos reconocidos: `-h`/`--help`, `--version`, `--interval <ms>` (101 a 3600000), `--metrics <lista>` (`cpu`, `ram`, `disk`), `--once`, `--format json\|csv\|prometheus\|text` y `--config <ruta>`. Cualquier otro argumento es desconocido. Se procesan de izquierda a derecha y el primero que termina el análisis decide el resultado. |
| Códigos de salida | `src/main.cpp`, `src/cli/arg_parser.h` (`ResultadoParseo`) | `--help`: `0`. `--version`: `0` (sale durante el análisis). Argumento inválido: `1`. Error al cargar la configuración: `1`. `--once` correcto: `0`. |
| Modo `--once` | `src/main.cpp` (`run_once_mode`, `resolverFormatoOnce`), `src/formatters/formatter_json.cpp`, `formatter_csv.cpp`, `formatter_prometheus.cpp`, `formatter_text.cpp` | Una sola recolección impresa en el formato pedido; sin `--format` se usa `output_format` de la configuración. |
| Intervalo efectivo | `src/cli/arg_parser.cpp` (`resolver_intervalo_ms`), `src/main.cpp` | Con `--interval` se usa ese valor; si no, `sampler.intervalo_segundos × 1000` del TOML o del entorno. |
| Filtrado de colectores | `src/collectors/collector_registry.cpp` | `--metrics` habilita CPU, RAM y disco; los demás colectores (red, procesos, `loadavg`, `uptime`, temperatura, batería) se registran siempre. |
| Archivo de configuración por defecto | `src/cli/arg_parser.h` (`config_path_por_defecto`) | Sin `--config` se usa `chuspapulse.toml`; si no existe y sí existe `pulso.toml` (nombre histórico), se usa `pulso.toml`. |

**Notas sobre la implementación (lectura de código, no ejecutada):**

- **`--port` no existe en el código.** No aparece en `analizar_argumentos` ni en ningún archivo de `src`, así que se rechaza como argumento desconocido (`PULSE-CLI-13`). El puerto se cambia con `CHUSPAPULSE_SERVIDOR_PUERTO` o con `puerto` en el TOML.
- `--help` no lista `--config`, aunque la opción existe; `PULSE-CLI-01` lo registra.
- `--interval` cambia el intervalo efectivo del muestreador, pero no la configuración cargada; por eso `GET /config` sigue mostrando el `interval_ms` del TOML (`PULSE-CLI-10`).
- `--config` rechaza como ruta faltante cualquier valor que empiece con `-`.
- La salida CSV toma `ram_total_mb` de una métrica `memory.total` que el colector de memoria no emite; si la columna sale `0.00` se registra como hallazgo (`PULSE-CLI-05`).

**Fuera de alcance:**

- Contenido y exactitud de las métricas (cubierto en `colectores-cpu-memoria-disco.md` y `colectores-procesos-temperatura-bateria.md`).
- Validación detallada del TOML, variables de entorno y recarga con `SIGHUP` (cubierto en `configuracion-toml-y-env.md`).
- Endpoints HTTP distintos de `GET /config` y formato Prometheus en profundidad (cubiertos en las suites HTTP y del formateador).
- Ejecución en Windows y pruebas automatizadas de `tests/automatizados/`.

## Entorno y precondiciones

- **Sistema:** Linux (Ubuntu/Debian o WSL2). Si se usa el `Dockerfile` del repositorio, se ejecuta dentro de la etapa de compilación:

  ```bash
  docker build --target builder -t chuspapulse-builder .
  docker run --rm -it chuspapulse-builder bash
  apt-get update && apt-get install -y curl sqlite3 procps iproute2
  ```

  Dentro del contenedor el binario está en `/src/build/bin/chuspapulse`.

- **Herramientas:** `cmake` (3.16+), `g++`, `curl`, `sqlite3`, `ss` (paquete `iproute2`), `grep` y `sed`.
- **Binario compilado** desde la raíz del repositorio:

  ```bash
  cmake -S . -B build && cmake --build build
  export BIN="$PWD/build/bin/chuspapulse"
  export BASE="http://127.0.0.1:18080"
  git rev-parse --short HEAD
  ```

  El commit SHA se registra en el informe.

- **Sin variables heredadas:** `env | grep '^CHUSPAPULSE_'` no debe mostrar nada; si muestra algo, se elimina con `unset NOMBRE`.
- **Directorio limpio por caso:** cada caso empieza con `cd "$(mktemp -d)"`. Ahí no existen `chuspapulse.toml`, `pulso.toml` ni `chuspapulse.db` salvo que el caso los cree.
- **Puertos libres:** `ss -ltn | grep -E ':(8080|18080|18081) '` no debe mostrar nada antes de cada caso.
- **Forma estándar de ejecutar y registrar el código de salida:**

  ```bash
  "$BIN" <argumentos> > out.txt 2> err.txt; echo "exit=$?"
  ```

- **Nombres de métricas en una salida JSON:** `grep -o '"nombre":"[^"]*"' out.txt | sort -u`.
- **Detención de un proceso en segundo plano (D):**

  ```bash
  kill "$(cat pid)"; while kill -0 "$(cat pid)" 2>/dev/null; do sleep 0.5; done
  ```

- **Esquema SQLite:** tras arrancar el modo daemon, `sqlite3 chuspapulse.db '.schema snapshots'` debe mostrar la tabla `snapshots`. Si tiene otro nombre, se adapta `PULSE-CLI-10` y se anota en el informe.

## Casos de prueba

### PULSE-CLI-01: `--help` y `-h` muestran la ayuda y salen con código 0

- **Tipo:** Válido
- **Escenario:** las dos formas de pedir ayuda imprimen el uso y terminan sin arrancar el agente.
- **Datos de entrada concretos:** `--help` y `-h`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --help > out.txt 2> err.txt; echo "exit=$?"; cat out.txt; wc -c < err.txt`
  3. `"$BIN" -h > out2.txt 2>/dev/null; echo "exit=$?"; cmp out.txt out2.txt && echo IGUALES`
  4. `ls -A`
- **Resultado esperado verificable:**
  - Los pasos 2 y 3 imprimen `exit=0` y el paso 3 imprime `IGUALES`.
  - `out.txt` contiene `Uso:`, `chuspapulse [opciones]`, `--interval <ms>   Intervalo de muestreo en milisegundos (101 a 3600000)`, `--metrics <list>`, `--once`, `--format <fmt>`, `-h, --help` y `--version`.
  - `err.txt` tiene `0` bytes.
  - El paso 4 no lista `chuspapulse.db` (el agente no arrancó).
  - Se registra en el informe si `--config` aparece o no en la ayuda.

### PULSE-CLI-02: `--version` imprime la versión y sale con código 0

- **Tipo:** Válido
- **Escenario:** la opción de versión imprime una sola línea y termina sin cargar configuración ni crear la base de datos.
- **Datos de entrada concretos:** `--version`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --version > out.txt 2> err.txt; echo "exit=$?"; cat out.txt`
  3. `grep -c -E '^chuspapulse v[^ ]+ \(C\+\+17\) - 2026$' out.txt; wc -l < out.txt`
  4. `ls -A`
- **Resultado esperado verificable:**
  - El paso 2 imprime `exit=0`.
  - El paso 3 imprime `1` y `1`: una sola línea con la forma `chuspapulse v<versión> (C++17) - 2026`.
  - El paso 4 no lista `chuspapulse.db`.

### PULSE-CLI-03: orden de los argumentos y salida antes de cargar la configuración

- **Tipo:** Borde
- **Escenario:** los argumentos se procesan de izquierda a derecha; `--help` y `--version` terminan el análisis en cuanto aparecen y no dependen de que la configuración sea válida.
- **Datos de entrada concretos:** `--help --foo`, `--foo --help`, `--version --interval 5`, `--interval 5 --version` y un `chuspapulse.toml` con `puerto = 99999`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --help --foo > out.txt 2> err.txt; echo "[help foo] exit=$?"; cat err.txt`
  3. `"$BIN" --foo --help > out.txt 2> err.txt; echo "[foo help] exit=$?"; cat err.txt`
  4. `"$BIN" --version --interval 5 > out.txt 2> err.txt; echo "[version interval] exit=$?"; cat out.txt err.txt`
  5. `"$BIN" --interval 5 --version > out.txt 2> err.txt; echo "[interval version] exit=$?"; cat err.txt`
  6. `printf '[http]\npuerto = 99999\n' > chuspapulse.toml`
  7. `for a in --help --version --once; do "$BIN" $a > out.txt 2> err.txt; echo "[toml invalido $a] exit=$?"; grep -h 'Error' err.txt; done`
- **Resultado esperado verificable:**
  - Paso 2: `exit=0` y sin errores. Paso 3: `exit=1` y `Error: argumento desconocido -> --foo`.
  - Paso 4: `exit=0` con la línea de versión. Paso 5: `exit=1` y `Error: --interval fuera de rango: 5 ms (permitido: 101 a 3600000 ms)`.
  - Paso 7: `--help` y `--version` dan `exit=0` sin errores; `--once` da `exit=1` con `[chuspapulse] Error al cargar configuracion: Valor inválido para puerto: 99999 (debe estar entre 1 y 65535)`.

### PULSE-CLI-04: `--once --format json`

- **Tipo:** Válido
- **Escenario:** una ejecución única imprime un objeto JSON con `timestamp` y la lista `metricas`, y sale con código 0.
- **Datos de entrada concretos:** `--once --format json`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format json > out.txt 2> err.txt; echo "exit=$?"`
  3. `grep -c '"metricas":\[' out.txt; grep -o '"timestamp":[0-9]*' out.txt | head -1`
  4. `grep -o '"nombre":"[^"]*"' out.txt | sort -u`
  5. `grep -o '{[^{}]*"nombre":"cpu.usage"[^{}]*}' out.txt`
  6. `ls -A`
- **Resultado esperado verificable:**
  - El paso 2 imprime `exit=0` y el proceso termina solo.
  - El paso 3 imprime `1` y un `"timestamp":` con un número de 10 dígitos.
  - El paso 4 incluye `cpu.usage`, `cpu.cores`, `memory.used`, `disk.total`, `disk.used` y `disk.free`.
  - El paso 5 contiene las claves `"nombre"`, `"valor"`, `"unidad"` y `"timestamp"`.
  - El paso 6 no lista `chuspapulse.db` (`--once` no abre la base de datos).

### PULSE-CLI-05: `--once --format csv`

- **Tipo:** Válido
- **Escenario:** la salida CSV tiene la cabecera fija y una fila numérica de 8 columnas.
- **Datos de entrada concretos:** `--once --format csv`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format csv > out.txt 2> err.txt; echo "exit=$?"; cat out.txt`
  3. `grep -c -x 'timestamp,cpu_pct,ram_used_mb,ram_total_mb,disk_used_gb,disk_total_gb,net_rx_kb,net_tx_kb' out.txt`
  4. `grep -c -E '^[0-9]+(,[0-9]+\.[0-9]{2}){7}$' out.txt`
  5. `grep -E '^[0-9]+,' out.txt | awk -F, '{print "cpu_pct=" $2, "ram_used_mb=" $3, "ram_total_mb=" $4, "disk_used_gb=" $5, "disk_total_gb=" $6}'`
- **Resultado esperado verificable:**
  - El paso 2 imprime `exit=0`.
  - Los pasos 3 y 4 imprimen `1` cada uno.
  - En el paso 5, `ram_used_mb`, `disk_used_gb` y `disk_total_gb` son mayores que `0.00`. Si `ram_total_mb` es `0.00`, se registra como hallazgo en el informe.

### PULSE-CLI-06: `--once --format prometheus`

- **Tipo:** Válido
- **Escenario:** la salida sigue el formato de exposición de Prometheus con nombres prefijados.
- **Datos de entrada concretos:** `--once --format prometheus`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format prometheus > out.txt 2> err.txt; echo "exit=$?"`
  3. `grep -c '^# HELP ' out.txt; grep -c '^# TYPE ' out.txt`
  4. `grep -E '^chuspapulse_(cpu|memory|disk)' out.txt`
  5. `grep -E '^chuspapulse_' out.txt | grep -v -E ' [-+]?[0-9.]+([eE][-+]?[0-9]+)?( [0-9]+)?$' | wc -l`
- **Resultado esperado verificable:**
  - El paso 2 imprime `exit=0`.
  - Los dos conteos del paso 3 son mayores que `0`.
  - El paso 4 muestra al menos una muestra de CPU, una de memoria y una de disco.
  - El paso 5 imprime `0`: todas las muestras terminan en un valor numérico.

### PULSE-CLI-07: `--once --format text`

- **Tipo:** Válido
- **Escenario:** la salida de texto tiene una línea por grupo de métricas.
- **Datos de entrada concretos:** `--once --format text`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format text > out.txt 2> err.txt; echo "exit=$?"; cat out.txt`
  3. `for e in CPU RAM Disco Red; do echo "$e=$(grep -c "$e" out.txt)"; done`
  4. `grep -c '"metricas"' out.txt`
- **Resultado esperado verificable:**
  - El paso 2 imprime `exit=0` y muestra líneas legibles para CPU, RAM, Disco y Red.
  - En el paso 3 cada etiqueta aparece al menos `1` vez.
  - El paso 4 imprime `0` (no es JSON).

### PULSE-CLI-08: formato por defecto, prioridad de `--format` y repetición

- **Tipo:** Borde
- **Escenario:** sin `--format`, `--once` usa el `output_format` de la configuración (`json` por defecto); `--format` explícito prevalece; si se repite, vale el último.
- **Datos de entrada concretos:** sin `--format`; `chuspapulse.toml` con `output_format = "csv"`; `--format prometheus`; `--format csv --format json`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once > a.txt 2>/dev/null; echo "exit=$?"; grep -c '"metricas":\[' a.txt`
  3. `printf 'output_format = "csv"\n' > chuspapulse.toml`
  4. `"$BIN" --once > b.txt 2>/dev/null; echo "exit=$?"; grep -c '^timestamp,cpu_pct' b.txt`
  5. `"$BIN" --once --format prometheus > c.txt 2>/dev/null; echo "exit=$?"; grep -c '^# TYPE ' c.txt`
  6. `"$BIN" --once --format csv --format json > d.txt 2>/dev/null; echo "exit=$?"; grep -c '"metricas":\[' d.txt`
- **Resultado esperado verificable:**
  - Todos los pasos imprimen `exit=0`.
  - Paso 2: `1` (JSON). Paso 4: `1` (CSV del TOML). Paso 5: mayor que `0` (Prometheus, prevalece sobre el TOML). Paso 6: `1` (JSON, el último `--format`).

### PULSE-CLI-09: archivo de configuración por defecto

- **Tipo:** Borde
- **Escenario:** sin `--config`, se usa `chuspapulse.toml`; si no existe pero sí `pulso.toml`, se usa este; `--config` reemplaza a ambos.
- **Datos de entrada concretos:** `chuspapulse.toml` con `output_format = "csv"`, `pulso.toml` con `output_format = "text"` y `otro.toml` con `output_format = "prometheus"`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `printf 'output_format = "csv"\n' > chuspapulse.toml; printf 'output_format = "text"\n' > pulso.toml; printf 'output_format = "prometheus"\n' > otro.toml`
  3. `"$BIN" --once > a.txt 2>/dev/null; echo "exit=$?"; grep -c '^timestamp,cpu_pct' a.txt`
  4. `rm chuspapulse.toml; "$BIN" --once > b.txt 2>/dev/null; echo "exit=$?"; grep -c '^timestamp,cpu_pct' b.txt; grep -c '"metricas"' b.txt`
  5. `"$BIN" --config "$PWD/otro.toml" --once > c.txt 2>/dev/null; echo "exit=$?"; grep -c '^# TYPE ' c.txt`
- **Resultado esperado verificable:**
  - Todos los pasos imprimen `exit=0`.
  - Paso 3: `1` (CSV, gana `chuspapulse.toml`).
  - Paso 4: `0` y `0` (ni CSV ni JSON: es la salida de texto de `pulso.toml`).
  - Paso 5: mayor que `0` (Prometheus de `otro.toml`).

### PULSE-CLI-10: `--interval` prevalece sobre el TOML

- **Tipo:** Válido
- **Escenario:** en modo daemon, el intervalo efectivo es el de `--interval` aunque el TOML diga otro.
- **Datos de entrada concretos:** `chuspapulse.toml` con `puerto = 18080` e `intervalo_segundos = 10`; `--interval 1000`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; printf '[http]\nhost = "127.0.0.1"\npuerto = 18080\n\n[sampler]\nintervalo_segundos = 10\n' > chuspapulse.toml`
  2. `"$BIN" --interval 1000 > server.log 2>&1 & echo $! > pid; sleep 2`
  3. `grep 'Intervalo de muestreo:' server.log`
  4. `N1=$(sqlite3 chuspapulse.db 'SELECT COUNT(*) FROM snapshots;'); sleep 10; N2=$(sqlite3 chuspapulse.db 'SELECT COUNT(*) FROM snapshots;'); echo "nuevos=$((N2-N1))"`
  5. `curl -sS "$BASE/config"; echo`
  6. Detención (D).
  7. `rm -f chuspapulse.db; "$BIN" > server2.log 2>&1 & echo $! > pid; sleep 2; grep 'Intervalo de muestreo:' server2.log`
  8. Detención (D).
- **Resultado esperado verificable:**
  - El paso 3 muestra `Intervalo de muestreo: 1000 ms`.
  - El paso 4 imprime `nuevos` entre `8` y `12` (aproximadamente un snapshot por segundo, no uno cada 10 s).
  - El paso 5 devuelve `"interval_ms":10000`: `/config` muestra el valor del TOML, no el efectivo.
  - El paso 7, sin `--interval`, muestra `Intervalo de muestreo: 10000 ms`.

### PULSE-CLI-11: `--interval` en los límites del rango

- **Tipo:** Borde
- **Escenario:** se aceptan 101 y 3600000 ms y se rechazan los valores justo fuera del rango y los demasiado largos.
- **Datos de entrada concretos:** `101`, `3600000`, `100`, `3600001`, `0` y `99999999999` (11 dígitos).
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `for v in 101 3600000 100 3600001 0 99999999999; do "$BIN" --once --format json --interval "$v" > out.txt 2> err.txt; echo "[$v] exit=$?"; grep -h 'Error' err.txt; done`
- **Resultado esperado verificable:**
  - `101` y `3600000`: `exit=0` y sin líneas `Error`.
  - `100`, `3600001`, `0` y `99999999999`: `exit=1` con `Error: --interval fuera de rango: <valor> ms (permitido: 101 a 3600000 ms)`.

### PULSE-CLI-12: `--interval` con valores no numéricos

- **Tipo:** Inválido
- **Escenario:** solo se aceptan dígitos, sin signo, espacios, decimales ni sufijos.
- **Datos de entrada concretos:** `abc`, `1s`, `-5`, `' 500'`, `1.5`, `+500` y cadena vacía.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `for v in abc 1s -5 ' 500' 1.5 +500 ''; do "$BIN" --once --format json --interval "$v" > out.txt 2> err.txt; echo "[$v] exit=$?"; cat err.txt; done`
- **Resultado esperado verificable:**
  - Todas las ejecuciones imprimen `exit=1`.
  - Cada una muestra `Error: --interval debe ser un entero positivo en milisegundos (recibido: '<valor>')` con el valor exacto recibido.

### PULSE-CLI-13: `--port` no es un argumento reconocido

- **Tipo:** Inválido
- **Escenario:** el issue menciona `--port`, pero el código no lo implementa: se rechaza como desconocido. Se comprueba además cómo se cambia el puerto en la versión actual.
- **Datos de entrada concretos:** `--port 18081`, `--port` y `CHUSPAPULSE_SERVIDOR_PUERTO=18081`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --port 18081 > out.txt 2> err.txt; echo "exit=$?"; cat err.txt`
  3. `"$BIN" --once --port > out.txt 2> err.txt; echo "exit=$?"; cat err.txt`
  4. `CHUSPAPULSE_SERVIDOR_PUERTO=18081 "$BIN" > server.log 2>&1 & echo $! > pid; sleep 3`
  5. `curl -sS http://127.0.0.1:18081/config; echo`
  6. Detención (D).
- **Resultado esperado verificable:**
  - Los pasos 2 y 3 imprimen `exit=1` y `Error: argumento desconocido -> --port`.
  - El paso 5 devuelve `"http_port":18081`.
  - Si `--port` se acepta, el resultado real se registra en el informe y el caso se marca **Falla** (el plan y el código no coinciden).

### PULSE-CLI-14: `--metrics` filtra los colectores

- **Tipo:** Válido
- **Escenario:** solo aparecen las métricas de CPU, memoria o disco pedidas; los demás colectores siguen presentes.
- **Datos de entrada concretos:** `--metrics cpu`, `--metrics ram,disk`, `--metrics disk,disk` y `--metrics cpu,ram,disk`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `for m in cpu ram,disk disk,disk cpu,ram,disk; do "$BIN" --once --format json --metrics "$m" > out.txt 2>/dev/null; echo "[$m] exit=$? -> $(grep -o '"nombre":"\(cpu\|memory\|disk\)\.[a-z]*"' out.txt | sed 's/"nombre"://; s/"//g' | sort | tr '\n' ' ')"; echo "  otros=$(grep -o '"nombre":"[^"]*"' out.txt | grep -v -c -E '"(cpu|memory|disk)\.')"; done`
- **Resultado esperado verificable:**
  - Todas las ejecuciones imprimen `exit=0`.
  - `cpu`: solo `cpu.cores cpu.usage`.
  - `ram,disk`: solo `disk.free disk.total disk.used memory.available memory.total memory.used`.
  - `disk,disk`: solo `disk.free disk.total disk.used`.
  - `cpu,ram,disk`: las ocho métricas.
  - `otros` es mayor que `0` en las cuatro ejecuciones.

### PULSE-CLI-15: `--metrics` con valores inválidos

- **Tipo:** Inválido
- **Escenario:** nombres desconocidos, mayúsculas, elementos vacíos o lista vacía se rechazan.
- **Datos de entrada concretos:** `gpu`, `CPU`, `cpu,`, `cpu,,ram` y cadena vacía.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `for m in gpu CPU 'cpu,' 'cpu,,ram' ''; do "$BIN" --once --format json --metrics "$m" > out.txt 2> err.txt; echo "[$m] exit=$? metricas=$(grep -c '"nombre":' out.txt)"; cat err.txt; done`
- **Resultado esperado verificable:**
  - Todas imprimen `exit=1` y `metricas=0`.
  - `gpu` y `CPU`: `Error: metricas desconocidas: <valor>`.
  - `cpu,` y `cpu,,ram`: `Error: metricas desconocidas: ""`.
  - Cadena vacía: `Error: la lista de --metrics esta vacia`.
  - Todas muestran `Metricas validas: cpu, ram, disk`.

### PULSE-CLI-16: `--format` con valores no soportados

- **Tipo:** Inválido
- **Escenario:** solo se aceptan `json`, `csv`, `prometheus` y `text` en minúsculas.
- **Datos de entrada concretos:** `xml`, `JSON` y `yaml`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `for f in xml JSON yaml; do "$BIN" --once --format "$f" > out.txt 2> err.txt; echo "[$f] exit=$? bytes_stdout=$(wc -c < out.txt)"; cat err.txt; done`
- **Resultado esperado verificable:**
  - Todas imprimen `exit=1`.
  - Cada una muestra `Error: formato no soportado: <valor>` y `Formatos validos: json, csv, prometheus, text`.
  - `out.txt` no contiene métricas.

### PULSE-CLI-17: argumentos desconocidos

- **Tipo:** Inválido
- **Escenario:** cualquier argumento fuera de la lista, incluidas variantes de mayúsculas, la sintaxis con `=` y argumentos posicionales, se rechaza.
- **Datos de entrada concretos:** `--foo`, `-x`, `extra`, `--ONCE`, `-once`, `--format=json` y `--interval=1000`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `for a in --foo -x extra --ONCE -once --format=json --interval=1000; do "$BIN" "$a" > out.txt 2> err.txt; echo "[$a] exit=$?"; cat err.txt; done`
  3. `ls -A`
- **Resultado esperado verificable:**
  - Todas imprimen `exit=1` y `Error: argumento desconocido -> <argumento>` con el argumento exacto.
  - El paso 3 no lista `chuspapulse.db` (no arrancó ningún agente).

### PULSE-CLI-18: argumentos sin su valor

- **Tipo:** Inválido
- **Escenario:** las opciones que requieren valor fallan si están al final o, en `--config`, si el siguiente argumento empieza con `-`.
- **Datos de entrada concretos:** `--interval`, `--metrics`, `--format` y `--config` al final; `--config --once`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `for a in --interval --metrics --format --config; do "$BIN" --once "$a" > out.txt 2> err.txt; echo "[$a] exit=$?"; cat err.txt; done`
  3. `"$BIN" --config --once > out.txt 2> err.txt; echo "[config once] exit=$?"; cat err.txt`
- **Resultado esperado verificable:**
  - Todas imprimen `exit=1`.
  - `--interval`: `Error: falta valor para --interval`. `--metrics`: `Error: falta valor para --metrics`. `--format`: `Error: falta valor para --format`.
  - `--config` (al final y seguido de `--once`): `Error: falta ruta para --config` y `Uso: --config <ruta>`.

### PULSE-CLI-19: `--config` con una ruta que no es un archivo

- **Tipo:** Inválido
- **Escenario:** la ruta de `--config` debe ser un archivo regular existente.
- **Datos de entrada concretos:** `/tmp/no-existe-cli.toml` y el propio directorio de trabajo.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; rm -f /tmp/no-existe-cli.toml`
  2. `"$BIN" --config /tmp/no-existe-cli.toml --once > out.txt 2> err.txt; echo "[inexistente] exit=$?"; cat err.txt`
  3. `"$BIN" --config "$PWD" --once > out.txt 2> err.txt; echo "[directorio] exit=$?"; cat err.txt`
- **Resultado esperado verificable:**
  - Ambos imprimen `exit=1`.
  - Paso 2: `Error: el archivo de configuracion no existe: /tmp/no-existe-cli.toml`.
  - Paso 3: `Error: el archivo de configuracion no existe: <ruta del directorio>`.

## Plantilla de registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-CLI-01 | | | | |
| PULSE-CLI-02 | | | | |
| PULSE-CLI-03 | | | | |
| PULSE-CLI-04 | | | | |
| PULSE-CLI-05 | | | | |
| PULSE-CLI-06 | | | | |
| PULSE-CLI-07 | | | | |
| PULSE-CLI-08 | | | | |
| PULSE-CLI-09 | | | | |
| PULSE-CLI-10 | | | | |
| PULSE-CLI-11 | | | | |
| PULSE-CLI-12 | | | | |
| PULSE-CLI-13 | | | | |
| PULSE-CLI-14 | | | | |
| PULSE-CLI-15 | | | | |
| PULSE-CLI-16 | | | | |
| PULSE-CLI-17 | | | | |
| PULSE-CLI-18 | | | | |
| PULSE-CLI-19 | | | | |
