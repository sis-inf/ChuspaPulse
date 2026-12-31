# Plan de pruebas manuales: configuración TOML, variables de entorno y recarga con SIGHUP

## Objetivo y alcance

**Objetivo:** verificar de forma manual que ChuspaPulse carga la configuración desde un archivo TOML, usa valores por defecto cuando el archivo no existe, rechaza con un mensaje claro los TOML y variables de entorno inválidos, aplica las variables `CHUSPAPULSE_*` con prioridad sobre el TOML y, al recibir `SIGHUP`, relee el archivo: si es válido lo adopta como configuración activa y si es inválido conserva la anterior sin detener el proceso.

**Cubierto por esta suite** (según la implementación vigente en `dev`):

| Elemento | Archivo de referencia | Qué se verifica |
|---|---|---|
| Carga del TOML | `src/config/config.cpp` (`cargar`, `mapear`), `src/config/config.hpp` | Lectura de `[general]`, `[http]`, `[sampler]`, `[storage]` y `[alertas]`; formas alternativas `[servidor]`, `[umbrales]` y claves en la raíz, con prioridad de `[http]`, `[alertas]` y `[general]`. Validación de puerto (entero de 1 a 65535), `intervalo_segundos > 0`, umbrales de 0 a 100, `nivel_log` (`debug`, `info`, `warn`, `error`) y `output_format` (`json`, `csv`, `prometheus`, `text`). |
| Archivo inexistente | `src/config/config.cpp` (`cargar`), `src/config/config.hpp` | Valores por defecto: host `0.0.0.0`, puerto `8080`, intervalo `10` s, base `chuspapulse.db`, umbrales `80/85/90`, `nivel_log = "info"`, `output_format = "json"`. |
| Ruta del archivo | `src/cli/arg_parser.h` (`config_path_por_defecto`), `src/cli/arg_parser.cpp` | Sin `--config` se usa `chuspapulse.toml` del directorio de trabajo; si no existe y sí existe `pulso.toml` (nombre histórico), se usa `pulso.toml`. Con `--config <ruta>` la ruta debe existir o el programa termina con error. |
| Variables de entorno | `src/config/config.cpp` (`aplicarEnv`, `parsearPuerto`, `parsearIntervaloEnv`) | `CHUSPAPULSE_SERVIDOR_HOST`, `CHUSPAPULSE_SERVIDOR_PUERTO`, `CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS`, `CHUSPAPULSE_STORAGE_RUTA_DB`, `CHUSPAPULSE_NIVEL_LOG` y `CHUSPAPULSE_OUTPUT_FORMAT`, con prioridad sobre el TOML. |
| Error de carga | `src/main.cpp` | Cualquier error de configuración imprime `[chuspapulse] Error al cargar configuracion: <motivo>` y termina con código `1`, también en `--once`. |
| Recarga con `SIGHUP` | `src/main.cpp`, `src/config/config.cpp` (`recargar`, `camposModificados`), `src/utils/signal_handler.cpp` | Mensajes de log de recarga válida (sin cambios o con campos modificados) e inválida; el proceso sigue vivo. |
| `GET /config` | `src/http/handler_config.cpp`, `src/main.cpp` | Muestra la configuración activa: `interval_ms` (`intervalo_segundos × 1000`), `http_port`, `log_level`, `output_format` y `version`. |

**Notas sobre la implementación (lectura de código, no ejecutada):**

- **`CHUSPAPULSE_PORT` no existe en el código.** El puerto por entorno es `CHUSPAPULSE_SERVIDOR_PUERTO`. `PULSE-CFG-12` comprueba que `CHUSPAPULSE_PORT=abc` se ignora y `PULSE-CFG-11` cubre `CHUSPAPULSE_SERVIDOR_PUERTO=abc`.
- Las variables de entorno se aplican **antes** de validar el intervalo y los umbrales, pero **después** de validar el puerto del TOML. Por eso una variable de intervalo válida tapa un intervalo negativo del TOML, mientras que un puerto inválido del TOML falla aunque exista `CHUSPAPULSE_SERVIDOR_PUERTO` (`PULSE-CFG-14`).
- Tras un `SIGHUP` válido, la nueva configuración pasa a ser la activa (la refleja `GET /config`). El muestreador aplica el nuevo `sampler.intervalo_segundos` sin reiniciar el agente. El servidor HTTP, la base de datos, el nivel del logger y los umbrales de alertas siguen con los valores del arranque hasta reiniciar. El log avisa con `Campos modificados que requieren reiniciar el agente: ...`, incluyendo únicamente los campos que necesitan reinicio.
- La recarga vuelve a aplicar las variables de entorno del proceso, así que un valor fijado por entorno no cambia al editar el TOML (`PULSE-CFG-19`).
- El `pulso.toml` del repositorio empieza con una marca BOM UTF-8; `PULSE-CFG-02` comprueba que se carga sin error.

**Fuera de alcance:**

- Opciones de línea de comandos distintas de `--config` (`--interval`, `--metrics`, `--format`), salvo su uso como apoyo en `--once`.
- Contenido de las métricas, alertas disparadas y resto de endpoints HTTP (cubiertos en otras suites).
- Comportamiento en Windows (`SIGHUP` no existe allí).
- Pruebas automatizadas de `tests/automatizados/`, rendimiento y seguridad.

## Entorno y precondiciones

- **Sistema:** Linux (Ubuntu/Debian o WSL2). Si se usa el `Dockerfile` del repositorio, se ejecuta dentro de la etapa de compilación, que ya tiene el binario:

  ```bash
  docker build --target builder -t chuspapulse-builder .
  docker run --rm -it chuspapulse-builder bash
  apt-get update && apt-get install -y curl sqlite3 procps
  ```

  Dentro del contenedor, el repositorio está en `/src` y el binario en `/src/build/bin/chuspapulse`.

- **Herramientas:** `cmake` (3.16+), `g++`, `curl`, `sqlite3`, `ss` (paquete `iproute2`), `kill`, `sed` y `grep`.
- **Binario compilado** desde la raíz del repositorio:

  ```bash
  cmake -S . -B build && cmake --build build
  export REPO="$PWD"
  export BIN="$PWD/build/bin/chuspapulse"
  export BASE="http://127.0.0.1:18080"
  export INS="$HOME/insumos-cfg"
  mkdir -p "$INS"
  git rev-parse --short HEAD
  "$BIN" --version
  ```

  El commit SHA y la versión se registran en el informe.

- **Sin variables heredadas:** antes de empezar, `env | grep '^CHUSPAPULSE_'` no debe mostrar nada. Si muestra algo, se eliminan con `unset NOMBRE`.
- **Puertos libres:** `ss -ltn | grep -E ':(8080|18080|18081|18082|18083) '` no debe mostrar nada antes de cada caso.
- **Directorio limpio por caso:** cada caso empieza con `cd "$(mktemp -d)"`. Ahí no existen `chuspapulse.toml` ni `pulso.toml` salvo que el caso los copie.
- **Insumos:** los archivos de la sección siguiente se crean una sola vez en `$INS`.
- **Arranque con configuración (A):** el archivo del caso se llama `cfg.toml`.

  ```bash
  "$BIN" --config "$PWD/cfg.toml" > server.log 2>&1 & echo $! > pid; sleep 3
  ```

- **Detención (D):**

  ```bash
  kill "$(cat pid)"; while kill -0 "$(cat pid)" 2>/dev/null; do sleep 0.5; done
  ```

- **Proceso vivo:** `kill -0 "$(cat pid)" && echo VIVO || echo MUERTO`.

## Insumos embebidos listos para copiar

Cada bloque crea un archivo en `$INS`. Se copian y ejecutan tal cual en la terminal.

### TOML válido completo (`valido.toml`)

```bash
cat > "$INS/valido.toml" <<'EOF'
# Configuracion valida completa para PULSE-CFG
[general]
nivel_log = "debug"
output_format = "csv"

[http]
host = "127.0.0.1"
puerto = 18080

[sampler]
intervalo_segundos = 2

[storage]
ruta_db = "cfg-prueba.db"

[alertas]
cpu_max = 70.0
ram_max = 75.0
disco_max = 95.0
EOF
```

### TOML con secciones alternativas y prioridades (`precedencia.toml`)

```bash
cat > "$INS/precedencia.toml" <<'EOF'
# Claves en la raiz y secciones alternativas
nivel_log = "error"
output_format = "text"

[general]
nivel_log = "debug"

[servidor]
host = "0.0.0.0"
puerto = 18081

[http]
host = "127.0.0.1"
puerto = 18080

[sampler]
intervalo_segundos = 2

[umbrales]
cpu_max = 50.0

[alertas]
cpu_max = 70.0
EOF
```

### TOML inválido: puerto fuera de rango (`puerto-99999.toml`)

```bash
cat > "$INS/puerto-99999.toml" <<'EOF'
[general]
nivel_log = "debug"

[http]
host = "127.0.0.1"
puerto = 99999

[sampler]
intervalo_segundos = 2
EOF
```

### TOML inválido: intervalo negativo (`intervalo-negativo.toml`)

```bash
cat > "$INS/intervalo-negativo.toml" <<'EOF'
[general]
nivel_log = "debug"

[http]
host = "127.0.0.1"
puerto = 18080

[sampler]
intervalo_segundos = -5
EOF
```

### TOML inválido: sintaxis rota (`sintaxis-rota.toml`)

```bash
cat > "$INS/sintaxis-rota.toml" <<'EOF'
[general
nivel_log = "debug"

[http]
host = "127.0.0.1"
puerto = 18080
EOF
```

**Comprobación de insumos:** `ls "$INS"` debe listar los cinco archivos.

## Casos de prueba

### PULSE-CFG-01: carga de un TOML válido completo

- **Tipo:** Válido
- **Escenario:** el agente arranca con `--config` y adopta todos los valores del archivo.
- **Datos de entrada concretos:** `valido.toml` (puerto `18080`, host `127.0.0.1`, intervalo `2`, base `cfg-prueba.db`, umbrales `70/75/95`, `debug`, `csv`).
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; cp "$INS/valido.toml" cfg.toml`
  2. Arranque (A).
  3. `curl -sS "$BASE/config"; echo`
  4. `grep -E 'Puerto:|Base de datos:|Umbrales:|Intervalo de muestreo:|escuchando en' server.log`
  5. `ls cfg-prueba.db chuspapulse.db 2>&1; sqlite3 cfg-prueba.db '.tables'`
  6. `"$BIN" --config "$PWD/cfg.toml" --once 2>/dev/null | head -3`
  7. Detención (D).
- **Resultado esperado verificable:**
  - El paso 3 devuelve `"interval_ms":2000`, `"http_port":18080`, `"log_level":"debug"` y `"output_format":"csv"`, y `"version"` igual a la versión de `"$BIN" --version`.
  - El paso 4 muestra `Puerto: 18080`, `Base de datos: cfg-prueba.db`, `CPU=70.000000%, RAM=75.000000%, Disco=95.000000%`, `Intervalo de muestreo: 2000 ms` y `escuchando en 127.0.0.1:18080`.
  - En el paso 5 existe `cfg-prueba.db` con tablas y no existe `chuspapulse.db`.
  - El paso 6 no es JSON (no empieza con `{`): sin `--format`, `--once` usa el `output_format = "csv"` del archivo.

### PULSE-CFG-02: carga del `pulso.toml` del repositorio sin `--config` (nombre histórico)

- **Tipo:** Válido
- **Escenario:** sin `--config` y sin `chuspapulse.toml`, el agente lee `pulso.toml` (nombre histórico) del directorio de trabajo, incluida su marca BOM UTF-8.
- **Datos de entrada concretos:** copia de `pulso.toml` de la raíz del repositorio; puerto `8080`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; cp "$REPO/pulso.toml" .; head -c 3 pulso.toml | od -An -tx1`
  2. `"$BIN" > server.log 2>&1 & echo $! > pid; sleep 3`
  3. `curl -sS http://127.0.0.1:8080/config; echo`
  4. `grep -E 'Error|Puerto:|Intervalo de muestreo:' server.log`
  5. Detención (D).
- **Resultado esperado verificable:**
  - El paso 1 muestra `ef bb bf` (BOM presente).
  - El paso 3 devuelve `"interval_ms":10000`, `"http_port":8080`, `"log_level":"info"` y `"output_format":"json"`.
  - El paso 4 muestra `Puerto: 8080` e `Intervalo de muestreo: 10000 ms` y ninguna línea con `Error`.
  - Si el proceso termina con `Error parseando`, el caso se marca **Falla** y se abre un issue de tipo `bug`.

### PULSE-CFG-03: archivo inexistente, valores por defecto

- **Tipo:** Válido
- **Escenario:** sin `chuspapulse.toml`, sin `pulso.toml` y sin `--config`, el agente arranca con los valores por defecto.
- **Datos de entrada concretos:** directorio vacío, sin variables `CHUSPAPULSE_*`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; ls -A`
  2. `"$BIN" > server.log 2>&1 & echo $! > pid; sleep 3`
  3. `curl -sS http://127.0.0.1:8080/config; echo`
  4. `grep -E 'Error|Puerto:|Base de datos:|Umbrales:|escuchando en' server.log`
  5. `ls chuspapulse.db`
  6. Detención (D).
- **Resultado esperado verificable:**
  - El paso 1 no muestra nada.
  - El paso 3 devuelve `"interval_ms":10000`, `"http_port":8080`, `"log_level":"info"` y `"output_format":"json"`.
  - El paso 4 muestra `Puerto: 8080`, `Base de datos: chuspapulse.db`, `CPU=80.000000%, RAM=85.000000%, Disco=90.000000%` y `escuchando en 0.0.0.0:8080`, sin líneas con `Error`.
  - El paso 5 lista `chuspapulse.db`.

### PULSE-CFG-04: `--config` con una ruta inexistente

- **Tipo:** Inválido
- **Escenario:** a diferencia del caso anterior, una ruta explícita que no existe es un error.
- **Datos de entrada concretos:** `--config /tmp/no-existe-cfg.toml`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; rm -f /tmp/no-existe-cfg.toml`
  2. `"$BIN" --config /tmp/no-existe-cfg.toml --once --format json > out.txt 2> err.txt; echo "exit=$?"; cat err.txt; wc -c < out.txt`
- **Resultado esperado verificable:**
  - `exit=1`.
  - `err.txt` contiene `Error: el archivo de configuracion no existe: /tmp/no-existe-cfg.toml`.
  - `out.txt` no contiene métricas (no aparece `"nombre":`).

### PULSE-CFG-05: TOML con puerto 99999

- **Tipo:** Inválido
- **Escenario:** un puerto fuera de 1 a 65535 impide arrancar.
- **Datos de entrada concretos:** `puerto-99999.toml`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; cp "$INS/puerto-99999.toml" cfg.toml`
  2. `"$BIN" --config "$PWD/cfg.toml" --once --format json > out.txt 2> err.txt; echo "exit=$?"; cat err.txt`
  3. `"$BIN" --config "$PWD/cfg.toml" > server.log 2>&1; echo "exit=$?"; cat server.log`
- **Resultado esperado verificable:**
  - Los pasos 2 y 3 imprimen `exit=1` (el paso 3 termina solo, sin quedarse escuchando).
  - Ambos muestran `[chuspapulse] Error al cargar configuracion: Valor inválido para puerto: 99999 (debe estar entre 1 y 65535)`.

### PULSE-CFG-06: TOML con intervalo negativo

- **Tipo:** Inválido
- **Escenario:** un `intervalo_segundos` menor o igual a cero impide arrancar.
- **Datos de entrada concretos:** `intervalo-negativo.toml` (`intervalo_segundos = -5`).
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; cp "$INS/intervalo-negativo.toml" cfg.toml`
  2. `"$BIN" --config "$PWD/cfg.toml" --once --format json > out.txt 2> err.txt; echo "exit=$?"; cat err.txt`
- **Resultado esperado verificable:**
  - `exit=1`.
  - `err.txt` contiene `[chuspapulse] Error al cargar configuracion: Valor inválido para intervalo_segundos: -5`.

### PULSE-CFG-07: TOML con sintaxis rota

- **Tipo:** Inválido
- **Escenario:** un archivo que no es TOML válido se rechaza indicando la ruta.
- **Datos de entrada concretos:** `sintaxis-rota.toml` (encabezado `[general` sin cerrar).
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; cp "$INS/sintaxis-rota.toml" cfg.toml`
  2. `"$BIN" --config "$PWD/cfg.toml" --once --format json > out.txt 2> err.txt; echo "exit=$?"; cat err.txt`
- **Resultado esperado verificable:**
  - `exit=1`.
  - `err.txt` contiene `[chuspapulse] Error al cargar configuracion: Error parseando '` seguido de la ruta completa de `cfg.toml` y una descripción del error de sintaxis.
  - `out.txt` no contiene métricas.

### PULSE-CFG-08: límites del puerto y del intervalo en el TOML

- **Tipo:** Borde
- **Escenario:** se prueban los valores en el borde del rango y un puerto escrito como texto.
- **Datos de entrada concretos:** `puerto` = `1`, `65535`, `0`, `65536`, `"8080"`; `intervalo_segundos` = `1`, `0`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `for v in 1 65535 0 65536 '"8080"'; do sed "s/^puerto = .*/puerto = $v/" "$INS/valido.toml" > p.toml; "$BIN" --config "$PWD/p.toml" --once --format json > out.txt 2> err.txt; echo "[puerto=$v] exit=$?"; grep -h 'Error' err.txt; done`
  3. `for v in 1 0; do sed "s/^intervalo_segundos = .*/intervalo_segundos = $v/" "$INS/valido.toml" > i.toml; "$BIN" --config "$PWD/i.toml" --once --format json > out.txt 2> err.txt; echo "[intervalo=$v] exit=$?"; grep -h 'Error' err.txt; done`
- **Resultado esperado verificable:**
  - `puerto=1` y `puerto=65535`: `exit=0` y sin líneas `Error`.
  - `puerto=0` y `puerto=65536`: `exit=1` con `Valor inválido para puerto: <valor> (debe estar entre 1 y 65535)`.
  - `puerto="8080"`: `exit=1` con `Valor inválido para puerto: debe ser un entero entre 1 y 65535`.
  - `intervalo=1`: `exit=0`. `intervalo=0`: `exit=1` con `Valor inválido para intervalo_segundos: 0`.

### PULSE-CFG-09: prioridad entre secciones alternativas

- **Tipo:** Borde
- **Escenario:** cuando una clave está en dos formas, prevalece `[http]` sobre `[servidor]`, `[alertas]` sobre `[umbrales]` y `[general]` sobre la raíz.
- **Datos de entrada concretos:** `precedencia.toml`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; cp "$INS/precedencia.toml" cfg.toml`
  2. Arranque (A).
  3. `curl -sS "$BASE/config"; echo`
  4. `curl -s -o /dev/null -w 'puerto_18081=%{http_code}\n' http://127.0.0.1:18081/config`
  5. `grep -E 'Umbrales:|escuchando en' server.log`
  6. Detención (D).
- **Resultado esperado verificable:**
  - El paso 3 devuelve `"http_port":18080`, `"log_level":"debug"`, `"output_format":"text"` (de la raíz, porque `[general]` no lo define) e `"interval_ms":2000`.
  - El paso 4 imprime `puerto_18081=000` (nadie escucha ahí).
  - El paso 5 muestra `CPU=70.000000%, RAM=85.000000%, Disco=90.000000%` y `escuchando en 127.0.0.1:18080`.

### PULSE-CFG-10: variables de entorno válidas sobrescriben el TOML

- **Tipo:** Válido
- **Escenario:** cada variable `CHUSPAPULSE_*` reemplaza el valor del archivo.
- **Datos de entrada concretos:** `valido.toml` con `CHUSPAPULSE_SERVIDOR_PUERTO=18082`, `CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS=3`, `CHUSPAPULSE_STORAGE_RUTA_DB=env.db`, `CHUSPAPULSE_NIVEL_LOG=info` y `CHUSPAPULSE_OUTPUT_FORMAT=prometheus`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; cp "$INS/valido.toml" cfg.toml`
  2. `CHUSPAPULSE_SERVIDOR_PUERTO=18082 CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS=3 CHUSPAPULSE_STORAGE_RUTA_DB=env.db CHUSPAPULSE_NIVEL_LOG=info CHUSPAPULSE_OUTPUT_FORMAT=prometheus "$BIN" --config "$PWD/cfg.toml" > server.log 2>&1 & echo $! > pid; sleep 3`
  3. `curl -sS http://127.0.0.1:18082/config; echo`
  4. `curl -s -o /dev/null -w 'puerto_18080=%{http_code}\n' "$BASE/config"`
  5. `ls env.db cfg-prueba.db 2>&1; grep -E 'Intervalo de muestreo:' server.log`
  6. Detención (D).
- **Resultado esperado verificable:**
  - El paso 3 devuelve `"interval_ms":3000`, `"http_port":18082`, `"log_level":"info"` y `"output_format":"prometheus"`.
  - El paso 4 imprime `puerto_18080=000`.
  - En el paso 5 existe `env.db`, no existe `cfg-prueba.db` y aparece `Intervalo de muestreo: 3000 ms`.

### PULSE-CFG-11: `CHUSPAPULSE_SERVIDOR_PUERTO` inválido (incluye `abc`)

- **Tipo:** Inválido
- **Escenario:** valores no numéricos, fuera de rango o vacíos en la variable de puerto impiden arrancar, con o sin archivo TOML.
- **Datos de entrada concretos:** `abc`, `-1`, `8080abc`, `70000`, `0` y cadena vacía.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; cp "$INS/valido.toml" cfg.toml`
  2. `for v in abc -1 8080abc 70000 0 ''; do CHUSPAPULSE_SERVIDOR_PUERTO="$v" "$BIN" --config "$PWD/cfg.toml" --once --format json > out.txt 2> err.txt; echo "[$v] exit=$?"; cat err.txt; done`
  3. `rm cfg.toml; CHUSPAPULSE_SERVIDOR_PUERTO=abc "$BIN" --once --format json > out.txt 2> err.txt; echo "[sin archivo] exit=$?"; cat err.txt`
- **Resultado esperado verificable:**
  - Todas las ejecuciones imprimen `exit=1` y empiezan con `[chuspapulse] Error al cargar configuracion:`.
  - `abc`, `-1` y `8080abc`: `Valor inválido para puerto: '<valor>' (debe ser un entero entre 1 y 65535)`.
  - `70000` y `0`: `Valor inválido para puerto: <valor> (debe estar entre 1 y 65535)`.
  - Cadena vacía: `Valor inválido para puerto: vacío`.
  - El paso 3 (sin TOML) también falla con el mensaje de `abc`.

### PULSE-CFG-12: `CHUSPAPULSE_PORT=abc` no es una variable reconocida

- **Tipo:** Borde
- **Escenario:** la variable mencionada en el issue no existe en el código; se comprueba que se ignora y no altera el puerto.
- **Datos de entrada concretos:** `CHUSPAPULSE_PORT=abc` con `valido.toml`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; cp "$INS/valido.toml" cfg.toml`
  2. `CHUSPAPULSE_PORT=abc "$BIN" --config "$PWD/cfg.toml" --once --format json > out.txt 2> err.txt; echo "exit=$?"; grep -c '"nombre":' out.txt`
  3. `CHUSPAPULSE_PORT=abc "$BIN" --config "$PWD/cfg.toml" > server.log 2>&1 & echo $! > pid; sleep 3`
  4. `curl -sS "$BASE/config"; echo`
  5. Detención (D).
- **Resultado esperado verificable:**
  - El paso 2 imprime `exit=0` y un conteo mayor que `0`.
  - El paso 4 devuelve `"http_port":18080`.
  - Si el agente rechaza la variable o cambia de puerto, se registra el comportamiento real en el informe y se marca **Falla**.

### PULSE-CFG-13: otras variables de entorno inválidas

- **Tipo:** Inválido
- **Escenario:** intervalo, nivel de log y formato inválidos por entorno impiden arrancar.
- **Datos de entrada concretos:** `CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS` = `0`, `30s`, `abc`, `-5`, `99999999999999999999`; `CHUSPAPULSE_NIVEL_LOG=verbose`; `CHUSPAPULSE_OUTPUT_FORMAT=xml`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; cp "$INS/valido.toml" cfg.toml`
  2. `for v in 0 30s abc -5 99999999999999999999; do CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS="$v" "$BIN" --config "$PWD/cfg.toml" --once --format json > out.txt 2> err.txt; echo "[$v] exit=$?"; cat err.txt; done`
  3. `CHUSPAPULSE_NIVEL_LOG=verbose "$BIN" --config "$PWD/cfg.toml" --once --format json > out.txt 2> err.txt; echo "exit=$?"; cat err.txt`
  4. `CHUSPAPULSE_OUTPUT_FORMAT=xml "$BIN" --config "$PWD/cfg.toml" --once --format json > out.txt 2> err.txt; echo "exit=$?"; cat err.txt`
- **Resultado esperado verificable:**
  - Todas las ejecuciones imprimen `exit=1`.
  - `0`: `Valor inválido para CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS: '0' (debe ser mayor que 0)`.
  - `30s`, `abc` y `-5`: `... '<valor>' (debe ser un entero positivo de segundos)`.
  - `99999999999999999999`: `... (fuera de rango)`.
  - El paso 3 muestra `Valor inválido para nivel_log: verbose` y el paso 4 `Valor inválido para output_format: xml`.

### PULSE-CFG-14: entorno frente a un TOML inválido

- **Tipo:** Borde
- **Escenario:** según el orden de validación, la variable de intervalo tapa un intervalo inválido del TOML, pero la de puerto no tapa un puerto inválido del TOML.
- **Datos de entrada concretos:** `intervalo-negativo.toml` con `CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS=3`; `puerto-99999.toml` con `CHUSPAPULSE_SERVIDOR_PUERTO=18080`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS=3 "$BIN" --config "$INS/intervalo-negativo.toml" --once --format json > out.txt 2> err.txt; echo "[intervalo] exit=$?"; grep -h 'Error' err.txt`
  3. `CHUSPAPULSE_SERVIDOR_PUERTO=18080 "$BIN" --config "$INS/puerto-99999.toml" --once --format json > out.txt 2> err.txt; echo "[puerto] exit=$?"; grep -h 'Error' err.txt`
- **Resultado esperado verificable:**
  - El paso 2 imprime `exit=0` y ninguna línea `Error`.
  - El paso 3 imprime `exit=1` y `Valor inválido para puerto: 99999 (debe estar entre 1 y 65535)`.
  - Si alguno se comporta distinto, se registra el resultado real y se marca **Falla**.

### PULSE-CFG-15: `kill -HUP` con TOML modificado válido

- **Tipo:** Válido
- **Escenario:** tras editar el archivo, `SIGHUP` adopta la nueva configuración, avisa qué campos requieren reiniciar y el proceso sigue vivo.
- **Datos de entrada concretos:** `valido.toml` modificado a `intervalo_segundos = 5`, `nivel_log = "info"` y `puerto = 18083`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; cp "$INS/valido.toml" cfg.toml`
  2. Arranque (A).
  3. `sed -i 's/^intervalo_segundos = 2/intervalo_segundos = 5/; s/^nivel_log = "debug"/nivel_log = "info"/; s/^puerto = 18080/puerto = 18083/' cfg.toml; grep -E '^(intervalo_segundos|nivel_log|puerto)' cfg.toml`
  4. `kill -HUP "$(cat pid)"; sleep 1`
  5. `grep -E 'recibido|Intervalo de muestreo actualizado|Configuracion recargada|No se pudo recargar' server.log`
  6. `curl -sS "$BASE/config"; echo`
  7. `curl -s -o /dev/null -w 'puerto_18083=%{http_code}\n' http://127.0.0.1:18083/config`
  8. `kill -0 "$(cat pid)" && echo VIVO || echo MUERTO`
  9. Detención (D).
- **Resultado esperado verificable:**
  - El paso 5 muestra `SIGHUP recibido: recargando configuracion desde ` con la ruta completa de `cfg.toml`, `Intervalo de muestreo actualizado sin reiniciar: 2000 ms -> 5000 ms` y `Configuracion recargada y valida. Campos modificados que requieren reiniciar el agente: servidor.puerto, nivel_log`.
  - El paso 6, servido todavía en el puerto `18080`, devuelve `"interval_ms":5000`, `"http_port":18083` y `"log_level":"info"`.
  - El paso 7 imprime `puerto_18083=000` (el servidor no cambia de puerto sin reiniciar).
  - El paso 8 imprime `VIVO`.

### PULSE-CFG-16: `kill -HUP` sin cambios en el archivo

- **Tipo:** Borde
- **Escenario:** una recarga sobre el mismo archivo no informa campos modificados.
- **Datos de entrada concretos:** `valido.toml` sin editar.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; cp "$INS/valido.toml" cfg.toml`
  2. Arranque (A).
  3. `kill -HUP "$(cat pid)"; sleep 1`
  4. `grep -E 'SIGHUP recibido|Configuracion recargada|No se pudo recargar' server.log`
  5. `curl -sS "$BASE/config"; echo; kill -0 "$(cat pid)" && echo VIVO || echo MUERTO`
  6. Detención (D).
- **Resultado esperado verificable:**
  - El paso 4 muestra `SIGHUP recibido: ...` y `Configuracion recargada y valida: sin cambios.`
  - El paso 5 devuelve los mismos valores que `PULSE-CFG-01` e imprime `VIVO`.

### PULSE-CFG-17: `kill -HUP` con TOML modificado inválido

- **Tipo:** Inválido
- **Escenario:** si el archivo editado es inválido, la recarga falla, se conserva la configuración activa y el proceso sigue vivo.
- **Datos de entrada concretos:** se reemplaza `cfg.toml` por `puerto-99999.toml`, luego por `intervalo-negativo.toml` y luego por `sintaxis-rota.toml`, con un `SIGHUP` tras cada cambio.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; cp "$INS/valido.toml" cfg.toml`
  2. Arranque (A).
  3. `for f in puerto-99999 intervalo-negativo sintaxis-rota; do cp "$INS/$f.toml" cfg.toml; kill -HUP "$(cat pid)"; sleep 1; done`
  4. `grep -E 'No se pudo recargar' server.log`
  5. `curl -sS "$BASE/config"; echo`
  6. `kill -0 "$(cat pid)" && echo VIVO || echo MUERTO`
  7. Detención (D).
- **Resultado esperado verificable:**
  - El paso 4 muestra tres líneas `No se pudo recargar la configuracion: <motivo>. Se conserva la configuracion activa.`, con estos motivos en orden: `Valor inválido para puerto: 99999 (debe estar entre 1 y 65535)`, `Valor inválido para intervalo_segundos: -5` y `Error parseando '<ruta de cfg.toml>': ...`.
  - El paso 5 devuelve los valores de `valido.toml`: `"interval_ms":2000`, `"http_port":18080`, `"log_level":"debug"` y `"output_format":"csv"`.
  - El paso 6 imprime `VIVO`.

### PULSE-CFG-18: `kill -HUP` con el archivo borrado

- **Tipo:** Inválido
- **Escenario:** en una recarga, a diferencia del arranque, un archivo inexistente es un error y no se vuelve a los valores por defecto.
- **Datos de entrada concretos:** `cfg.toml` eliminado después del arranque.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; cp "$INS/valido.toml" cfg.toml`
  2. Arranque (A).
  3. `rm cfg.toml; kill -HUP "$(cat pid)"; sleep 1`
  4. `grep -E 'No se pudo recargar' server.log`
  5. `curl -sS "$BASE/config"; echo; kill -0 "$(cat pid)" && echo VIVO || echo MUERTO`
  6. Detención (D).
- **Resultado esperado verificable:**
  - El paso 4 muestra `No se pudo recargar la configuracion: El archivo de configuración no existe: <ruta de cfg.toml>. Se conserva la configuracion activa.`
  - El paso 5 devuelve `"http_port":18080` y `"log_level":"debug"` (no los valores por defecto) e imprime `VIVO`.

### PULSE-CFG-19: la recarga mantiene la prioridad de las variables de entorno

- **Tipo:** Borde
- **Escenario:** si un valor viene del entorno, editar ese campo en el TOML y enviar `SIGHUP` no lo cambia.
- **Datos de entrada concretos:** `CHUSPAPULSE_NIVEL_LOG=debug` y `valido.toml` editado a `nivel_log = "warn"`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"; cp "$INS/valido.toml" cfg.toml`
  2. `CHUSPAPULSE_NIVEL_LOG=debug "$BIN" --config "$PWD/cfg.toml" > server.log 2>&1 & echo $! > pid; sleep 3`
  3. `sed -i 's/^nivel_log = "debug"/nivel_log = "warn"/' cfg.toml; kill -HUP "$(cat pid)"; sleep 1`
  4. `grep -E 'Configuracion recargada|No se pudo recargar' server.log`
  5. `curl -sS "$BASE/config"; echo`
  6. Detención (D).
- **Resultado esperado verificable:**
  - El paso 4 muestra `Configuracion recargada y valida: sin cambios.`
  - El paso 5 devuelve `"log_level":"debug"`.

## Plantilla de registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-CFG-01 | | | | |
| PULSE-CFG-02 | | | | |
| PULSE-CFG-03 | | | | |
| PULSE-CFG-04 | | | | |
| PULSE-CFG-05 | | | | |
| PULSE-CFG-06 | | | | |
| PULSE-CFG-07 | | | | |
| PULSE-CFG-08 | | | | |
| PULSE-CFG-09 | | | | |
| PULSE-CFG-10 | | | | |
| PULSE-CFG-11 | | | | |
| PULSE-CFG-12 | | | | |
| PULSE-CFG-13 | | | | |
| PULSE-CFG-14 | | | | |
| PULSE-CFG-15 | | | | |
| PULSE-CFG-16 | | | | |
| PULSE-CFG-17 | | | | |
| PULSE-CFG-18 | | | | |
| PULSE-CFG-19 | | | | |
