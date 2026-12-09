# Plan de pruebas manuales: exposición HTTP y configuración de red

Complementa `tests/casos/no-funcionales/seguridad/caso-fuzzing-http.md`.

## Objetivo y alcance

**Objetivo:** verificar de forma manual que la superficie HTTP expuesta por `chuspapulse` y sus opciones de red no filtran información sensible, rechazan entradas maliciosas o fuera de rango y se publican solo en la interfaz configurada.

**Cubierto por esta suite** (según la implementación vigente en `dev`):

| Elemento | Archivo de referencia | Qué se verifica |
|---|---|---|
| `GET /config` | `src/http/handler_config.cpp`, registro en `src/main.cpp` | Solo expone `interval_ms`, `http_port`, `log_level`, `output_format` y `version`; no filtra `storage.ruta_db`, `servidor.host` ni secretos; comportamiento ante query params. |
| `GET /version` | `src/http/handler_version.cpp`, registro en `src/main.cpp` | Solo expone `version`; rechaza query params con 400. |
| `GET /metrics/history` | `src/http/handler_history.cpp` | Parámetros `desde`, `hasta` y `limite`: inyección SQL, caracteres especiales, parámetros repetidos y límites de `limite` (1 a 10000). |
| Puerto (`CHUSPAPULSE_SERVIDOR_PUERTO`, `puerto` en TOML) | `src/config/config.cpp` | Rechazo de puertos inválidos (fuera de 1–65535, no numéricos, vacíos, desbordados) y comportamiento con puertos privilegiados. |
| Host (`CHUSPAPULSE_SERVIDOR_HOST`, `host` en TOML) | `src/config/config.cpp`, `src/config/config.hpp`, `src/main.cpp` | Binding en `127.0.0.1` frente a `0.0.0.0` (valor por defecto) y hosts inválidos. |
| `nivel_log` sin archivo de configuración | `src/config/config.cpp` (`cargar`) | Que un `CHUSPAPULSE_NIVEL_LOG` con caracteres de control no produzca JSON inválido en `/config`. |

**Nota sobre nombres:** el issue de origen menciona `/history` y el parámetro `limit`. En el código vigente la ruta registrada es `/metrics/history` y el parámetro es `limite`. Los casos usan los nombres reales; `PULSE-SEC-07` verifica el comportamiento con los nombres del issue.

**Fuera de alcance:**

- Fuzzing masivo y headers de seguridad de `/metrics` (cubiertos por `caso-fuzzing-http.md`).
- `/metrics`, `/metrics/prometheus`, `/alerts`, `/alerts/history` y `/health`.
- TLS, autenticación y autorización (no implementadas en el servidor HTTP).
- Pruebas de carga o denegación de servicio.
- Recarga de configuración por `SIGHUP`.

## Entorno y precondiciones

- **Sistema:** Linux (Ubuntu/Debian o WSL2) o contenedor construido con el `Dockerfile` del repositorio.
- **Herramientas:** `cmake` (3.16+), `g++`, `curl`, `sqlite3` y `ss` (paquete `iproute2`).
- **Usuario:** las pruebas se ejecutan como usuario normal, no root (`id -u` distinto de `0`).
- **Binario compilado** desde la raíz del repositorio:

  ```bash
  cmake -S . -B build && cmake --build build
  export BIN="$PWD/build/bin/chuspapulse"
  export BASE="http://127.0.0.1:18080"
  git rev-parse --short HEAD
  ```

  El último comando da el commit SHA que se registra en el informe.

- **Directorio de trabajo limpio por caso:** cada caso empieza con `cd "$(mktemp -d)"`. Así no existe `chuspapulse.toml` ni `pulso.toml` (rutas de configuración por defecto) y `chuspapulse.db` se crea en un directorio vacío.
- **Puerto de prueba:** se usa `18080` para no chocar con un servicio en `8080`. Antes de cada caso, `ss -ltn | grep ':18080 '` no debe mostrar nada.
- **Arranque estándar (A):**

  ```bash
  CHUSPAPULSE_SERVIDOR_PUERTO=18080 "$BIN" > server.log 2>&1 & echo $! > pid; sleep 3
  ```

- **Detención (D):**

  ```bash
  kill "$(cat pid)"
  ```

- **IP de interfaz no loopback:**

  ```bash
  IP=$(hostname -I | awk '{print $1}'); echo "$IP"
  ```

## Casos de prueba

### PULSE-SEC-01: `/config` no filtra rutas sensibles ni secretos

- **Tipo:** Válido
- **Escenario:** el servidor arranca con una ruta de base de datos y un host identificables; `/config` no debe devolverlos.
- **Datos de entrada concretos:** `CHUSPAPULSE_STORAGE_RUTA_DB="$PWD/datos-privados-SEC01.db"`, `CHUSPAPULSE_SERVIDOR_HOST=127.0.0.1`, `CHUSPAPULSE_SERVIDOR_PUERTO=18080`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `CHUSPAPULSE_STORAGE_RUTA_DB="$PWD/datos-privados-SEC01.db" CHUSPAPULSE_SERVIDOR_HOST=127.0.0.1 CHUSPAPULSE_SERVIDOR_PUERTO=18080 "$BIN" > server.log 2>&1 & echo $! > pid; sleep 3`
  3. `curl -s -i "$BASE/config" | tee resp.txt`
  4. `grep -o '"[a-z_]*":' resp.txt`
  5. `grep -i -E 'datos-privados|ruta_db|\.db|/tmp|host|127\.0\.0\.1|password|secret|token' resp.txt; echo "grep=$?"`
  6. Detención (D).
- **Resultado esperado verificable:**
  - El paso 3 devuelve `HTTP/1.1 200` y `Content-Type: application/json`.
  - El paso 4 lista exactamente `"interval_ms":`, `"http_port":`, `"log_level":`, `"output_format":` y `"version":`, sin ninguna otra clave.
  - El paso 5 no imprime coincidencias y termina con `grep=1`.

### PULSE-SEC-02: `/version` expone solo la versión y rechaza parámetros

- **Tipo:** Válido
- **Escenario:** `/version` no debe revelar datos del sistema y debe rechazar cualquier query string.
- **Datos de entrada concretos:** `GET /version` y `GET /version?debug=1`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A).
  3. `curl -s -i "$BASE/version"`
  4. `curl -s -i "$BASE/version?debug=1"`
  5. Detención (D).
- **Resultado esperado verificable:**
  - El paso 3 devuelve `200` con un cuerpo de una sola clave: `{"version": "X.Y.Z"}`.
  - El paso 4 devuelve `400` con el cuerpo `{"error":"parametros no soportados"}`.

### PULSE-SEC-03: `/config` ignora query params sin alterar la respuesta

- **Tipo:** Borde
- **Escenario:** parámetros que intentan activar un modo de depuración o pedir campos ocultos.
- **Datos de entrada concretos:** `GET /config?debug=true&show=all&ruta_db=1&verbose=1`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A).
  3. `curl -s "$BASE/config" > a.json`
  4. `curl -s -o b.json -w '%{http_code}\n' "$BASE/config?debug=true&show=all&ruta_db=1&verbose=1"`
  5. `diff a.json b.json; echo "diff=$?"`
  6. Detención (D).
- **Resultado esperado verificable:**
  - El paso 4 imprime `200`.
  - El paso 5 no muestra diferencias y termina con `diff=0`: los parámetros no añaden campos.

### PULSE-SEC-04: inyección SQL en los parámetros de `/metrics/history`

- **Tipo:** Inválido
- **Escenario:** payloads de inyección SQL en `desde`, `hasta` y `limite`.
- **Datos de entrada concretos:**
  - `desde=1 OR 1=1`
  - `desde=' OR '1'='1`
  - `hasta=0;DROP TABLE metricas;--`
  - `limite=10 UNION SELECT 1`
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A) y luego `sleep 12` para que el sampler escriba al menos un registro.
  3. `sqlite3 chuspapulse.db ".tables" > antes.txt; cat antes.txt`
  4. `curl -s -w '\n%{http_code}\n' -G "$BASE/metrics/history" --data-urlencode "desde=1 OR 1=1"`
  5. `curl -s -w '\n%{http_code}\n' -G "$BASE/metrics/history" --data-urlencode "desde=' OR '1'='1"`
  6. `curl -s -w '\n%{http_code}\n' -G "$BASE/metrics/history" --data-urlencode "hasta=0;DROP TABLE metricas;--"`
  7. `curl -s -w '\n%{http_code}\n' -G "$BASE/metrics/history" --data-urlencode "limite=10 UNION SELECT 1"`
  8. `sqlite3 chuspapulse.db ".tables" > despues.txt; diff antes.txt despues.txt; echo "diff=$?"`
  9. `sqlite3 chuspapulse.db "PRAGMA integrity_check;"`
  10. `kill -0 "$(cat pid)" && echo vivo`
  11. Detención (D).
- **Resultado esperado verificable:**
  - Los pasos 4 a 7 devuelven `400` con un JSON `{"error":"parametro invalido: ..."}`, sin texto de SQL ni de SQLite en la respuesta.
  - El paso 8 termina con `diff=0`.
  - El paso 9 imprime `ok`.
  - El paso 10 imprime `vivo`.

### PULSE-SEC-05: caracteres especiales y parámetros repetidos en `/metrics/history`

- **Tipo:** Inválido
- **Escenario:** byte nulo, comillas y separadores, dígitos Unicode, valor vacío, valor muy largo y parámetro duplicado.
- **Datos de entrada concretos:**
  - `desde=%00`
  - `desde=%27%22%3B%3C%3E`
  - `limite=１０` (dígitos de ancho completo)
  - `desde=` (vacío)
  - `hasta=` seguido de 5000 caracteres `A`
  - `desde=1&desde=2`
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A).
  3. `curl -s -w '\n%{http_code}\n' "$BASE/metrics/history?desde=%00"`
  4. `curl -s -w '\n%{http_code}\n' "$BASE/metrics/history?desde=%27%22%3B%3C%3E"`
  5. `curl -s -w '\n%{http_code}\n' -G "$BASE/metrics/history" --data-urlencode "limite=１０"`
  6. `curl -s -w '\n%{http_code}\n' "$BASE/metrics/history?desde="`
  7. `curl -s -w '\n%{http_code}\n' "$BASE/metrics/history?hasta=$(printf 'A%.0s' $(seq 1 5000))"`
  8. `curl -s -w '\n%{http_code}\n' "$BASE/metrics/history?desde=1&desde=2"`
  9. `kill -0 "$(cat pid)" && echo vivo`
  10. Detención (D).
- **Resultado esperado verificable:**
  - Los pasos 3 a 7 devuelven `400` con un JSON `{"error":"parametro invalido: ..."}`.
  - El paso 8 devuelve `400` con `{"error":"parametro repetido"}`.
  - Ninguna respuesta es `500` ni contiene trazas, rutas de archivos o texto de excepciones.
  - El paso 9 imprime `vivo`.

### PULSE-SEC-06: límites de `limite` y relación `desde`/`hasta`

- **Tipo:** Borde
- **Escenario:** valores en los extremos del rango permitido (1 a 10000) y justo fuera de él.
- **Datos de entrada concretos:** `limite=1`, `limite=10000`, `limite=0`, `limite=10001`, `limite=-1`, `limite=9223372036854775808`, y `desde=200&hasta=100`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A).
  3. `for v in 1 10000 0 10001 -1 9223372036854775808; do printf 'limite=%s -> ' "$v"; curl -s -o /dev/null -w '%{http_code}\n' "$BASE/metrics/history?limite=$v"; done`
  4. `curl -s -w '\n%{http_code}\n' "$BASE/metrics/history?limite=10001"`
  5. `curl -s -w '\n%{http_code}\n' "$BASE/metrics/history?desde=200&hasta=100"`
  6. Detención (D).
- **Resultado esperado verificable:**
  - En el paso 3, `limite=1` y `limite=10000` devuelven `200`; `0`, `10001`, `-1` y `9223372036854775808` devuelven `400`.
  - El paso 4 devuelve `400` con `{"error":"parametro invalido: limite debe ser un entero entre 1 y 10000"}`.
  - El paso 5 devuelve `400` con un mensaje que indica que `hasta` debe ser `0` o mayor o igual a `desde`.

### PULSE-SEC-07: nombres del issue (`/history`, `limit`) frente a los reales

- **Tipo:** Borde
- **Escenario:** comprobar que la ruta `/history` no existe y que un parámetro desconocido (`limit`) no altera la validación.
- **Datos de entrada concretos:** `GET /history?limit=5` y `GET /metrics/history?limit=0`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A).
  3. `curl -s -o /dev/null -w '%{http_code}\n' "$BASE/history?limit=5"`
  4. `curl -s -o /dev/null -w '%{http_code}\n' "$BASE/metrics/history?limit=0"`
  5. Detención (D).
- **Resultado esperado verificable:**
  - El paso 3 imprime `404`.
  - El paso 4 imprime `200`: `limit` se ignora y se aplica el valor por defecto de `limite` (1000), sin error `500`.

### PULSE-SEC-08: puertos inválidos por variable de entorno y por TOML

- **Tipo:** Inválido
- **Escenario:** el servidor no debe arrancar ni quedar escuchando con un puerto inválido.
- **Datos de entrada concretos:**
  - `CHUSPAPULSE_SERVIDOR_PUERTO` con los valores `0`, `65536`, `-1`, `8080abc`, `99999` y vacío.
  - Archivo `malo.toml` con `[servidor]` y `puerto = 4294975376`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `for v in 0 65536 -1 8080abc 99999 ""; do timeout 5 env CHUSPAPULSE_SERVIDOR_PUERTO="$v" "$BIN" > "srv-$v.log" 2>&1; echo "puerto='$v' exit=$?"; grep -i 'puerto' "srv-$v.log"; done`
  3. `printf '[servidor]\npuerto = 4294975376\n' > malo.toml`
  4. `timeout 5 "$BIN" --config malo.toml > srv-toml.log 2>&1; echo "exit=$?"; grep -i 'puerto' srv-toml.log`
  5. `ss -ltn | grep -E ':(8080|65536|0) '; echo "ss=$?"`
- **Resultado esperado verificable:**
  - En el paso 2, cada valor termina con un `exit` distinto de `0` y de `124` (`124` significa que siguió corriendo) y el log contiene `Valor inválido para puerto`.
  - El paso 4 termina igual, con un mensaje de puerto fuera de rango; el valor no se trunca a `8080`.
  - El paso 5 termina con `ss=1`: no queda ningún socket escuchando.

### PULSE-SEC-09: puerto privilegiado como usuario no root

- **Tipo:** Borde
- **Escenario:** el puerto `80` pasa la validación de configuración (1–65535), pero un usuario sin privilegios no puede usarlo; el fallo debe ser visible. El puerto `1024` (primer no privilegiado) debe funcionar.
- **Datos de entrada concretos:** `CHUSPAPULSE_SERVIDOR_PUERTO=80` y `CHUSPAPULSE_SERVIDOR_PUERTO=1024`.
- **Pasos de ejecución:**
  1. `id -u` (debe ser distinto de `0`) y `sysctl net.ipv4.ip_unprivileged_port_start` (debe ser `1024`; si es menor, marcar el caso como Bloqueado). En contenedores Docker este valor suele ser `0`, así que este caso se ejecuta directamente en Linux o WSL2.
  2. `cd "$(mktemp -d)"`
  3. `CHUSPAPULSE_SERVIDOR_PUERTO=80 "$BIN" > server.log 2>&1 & echo $! > pid; sleep 3`
  4. `ss -ltn | grep ':80 '; echo "ss=$?"`
  5. `curl -s --max-time 3 http://127.0.0.1:80/version; echo "curl=$?"`
  6. `cat server.log`
  7. `kill "$(cat pid)" 2>/dev/null`
  8. `CHUSPAPULSE_SERVIDOR_PUERTO=1024 "$BIN" > server1024.log 2>&1 & echo $! > pid; sleep 3`
  9. `curl -s -o /dev/null -w '%{http_code}\n' http://127.0.0.1:1024/version`
  10. Detención (D).
- **Resultado esperado verificable:**
  - El paso 4 termina con `ss=1` y el paso 5 con un `curl` distinto de `0`.
  - El paso 6 muestra un error explícito de arranque del servidor HTTP. Si el log solo dice `Servidor HTTP escuchando en 0.0.0.0:80` sin estar escuchando, el caso falla (mensaje engañoso).
  - El paso 9 imprime `200`.

### PULSE-SEC-10: binding restringido a `127.0.0.1`

- **Tipo:** Válido
- **Escenario:** con host `127.0.0.1`, el servicio solo debe ser accesible desde la propia máquina.
- **Datos de entrada concretos:** `CHUSPAPULSE_SERVIDOR_HOST=127.0.0.1`, `CHUSPAPULSE_SERVIDOR_PUERTO=18080`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `IP=$(hostname -I | awk '{print $1}'); echo "$IP"`
  3. `CHUSPAPULSE_SERVIDOR_HOST=127.0.0.1 CHUSPAPULSE_SERVIDOR_PUERTO=18080 "$BIN" > server.log 2>&1 & echo $! > pid; sleep 3`
  4. `ss -ltn | grep ':18080 '`
  5. `curl -s -o /dev/null -w '%{http_code}\n' http://127.0.0.1:18080/version`
  6. `curl -s --max-time 3 "http://$IP:18080/version"; echo "curl=$?"`
  7. Detención (D).
- **Resultado esperado verificable:**
  - El paso 4 muestra `127.0.0.1:18080` y no `0.0.0.0:18080`.
  - El paso 5 imprime `200`.
  - El paso 6 termina con un `curl` distinto de `0` (conexión rechazada).

### PULSE-SEC-11: binding por defecto en `0.0.0.0`

- **Tipo:** Válido
- **Escenario:** sin host configurado se usa el valor por defecto `0.0.0.0` (`src/config/config.hpp`), que expone el servicio en todas las interfaces. El caso documenta esa exposición.
- **Datos de entrada concretos:** sin `CHUSPAPULSE_SERVIDOR_HOST`; `CHUSPAPULSE_SERVIDOR_PUERTO=18080`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `unset CHUSPAPULSE_SERVIDOR_HOST; IP=$(hostname -I | awk '{print $1}'); echo "$IP"`
  3. Arranque estándar (A).
  4. `ss -ltn | grep ':18080 '`
  5. `curl -s -o /dev/null -w '%{http_code}\n' "http://$IP:18080/version"`
  6. `grep -i 'escuchando' server.log`
  7. Detención (D).
- **Resultado esperado verificable:**
  - El paso 4 muestra `0.0.0.0:18080`.
  - El paso 5 imprime `200`: el servicio es accesible desde la IP de la interfaz.
  - El paso 6 muestra `Servidor HTTP escuchando en 0.0.0.0:18080`.

### PULSE-SEC-12: host inválido o con metacaracteres de shell

- **Tipo:** Inválido
- **Escenario:** `servidor.host` no se valida al cargar la configuración; un valor inválido no debe abrir el puerto en una interfaz inesperada ni ejecutar comandos.
- **Datos de entrada concretos:** `CHUSPAPULSE_SERVIDOR_HOST` con los valores `999.999.999.999`, `127.0.0.1;touch pwned` y vacío.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `for h in "999.999.999.999" "127.0.0.1;touch pwned" ""; do CHUSPAPULSE_SERVIDOR_HOST="$h" CHUSPAPULSE_SERVIDOR_PUERTO=18080 "$BIN" > "srv.log" 2>&1 & echo $! > pid; sleep 3; echo "host='$h'"; ss -ltn | grep ':18080 '; echo "ss=$?"; cat srv.log; kill "$(cat pid)" 2>/dev/null; sleep 1; done`
  3. `ls pwned; echo "ls=$?"`
- **Resultado esperado verificable:**
  - Para cada valor, `ss` termina con `ss=1`: no hay socket en `18080`, y en ningún caso aparece `0.0.0.0:18080`.
  - El log de cada valor muestra un error explícito de arranque o de host inválido.
  - El paso 3 termina con un `ls` distinto de `0`: el archivo `pwned` no existe.

### PULSE-SEC-13: `CHUSPAPULSE_NIVEL_LOG` con salto de línea sin archivo de configuración

- **Tipo:** Borde
- **Escenario:** sin `chuspapulse.toml` ni `pulso.toml`, `cargar()` usa los valores por defecto y aplica las variables de entorno; `nivel_log` se refleja en `/config`, cuyo escape JSON solo trata `"` y `\`. Un salto de línea no debe producir JSON inválido.
- **Datos de entrada concretos:** `CHUSPAPULSE_NIVEL_LOG=$'info\nX'`, `CHUSPAPULSE_SERVIDOR_PUERTO=18080`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `ls chuspapulse.toml pulso.toml; echo "ls=$?"` (debe ser distinto de `0`).
  3. `CHUSPAPULSE_NIVEL_LOG=$'info\nX' CHUSPAPULSE_SERVIDOR_PUERTO=18080 "$BIN" > server.log 2>&1 & echo $! > pid; sleep 3`
  4. `kill -0 "$(cat pid)" && echo vivo || cat server.log`
  5. Si el paso 4 imprimió `vivo`: `curl -s "$BASE/config" > resp.txt; wc -l < resp.txt; cat resp.txt`
  6. `kill "$(cat pid)" 2>/dev/null`
- **Resultado esperado verificable:**
  - El servidor no emite JSON inválido. Se cumple una de estas dos condiciones:
    - el proceso termina en el arranque con un error de `nivel_log` (paso 4, sin `vivo`), igual que cuando el valor viene de un archivo TOML; o
    - el paso 5 imprime `0` en `wc -l` (respuesta en una sola línea) y el valor de `log_level` aparece escapado.
  - Si `/config` devuelve un salto de línea literal dentro del JSON, el caso falla.

## Plantilla de registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-SEC-01 | | | | |
| PULSE-SEC-02 | | | | |
| PULSE-SEC-03 | | | | |
| PULSE-SEC-04 | | | | |
| PULSE-SEC-05 | | | | |
| PULSE-SEC-06 | | | | |
| PULSE-SEC-07 | | | | |
| PULSE-SEC-08 | | | | |
| PULSE-SEC-09 | | | | |
| PULSE-SEC-10 | | | | |
| PULSE-SEC-11 | | | | |
| PULSE-SEC-12 | | | | |
| PULSE-SEC-13 | | | | |
