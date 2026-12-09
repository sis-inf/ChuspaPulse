# Plan de pruebas manuales: colectores de procesos, temperatura y batería

## Objetivo y alcance

**Objetivo:** verificar de forma manual que los colectores de procesos, temperatura y batería reportan valores coherentes con el sistema operativo cuando el hardware o el entorno los soportan y que, cuando no existen sensores ni batería (VM, WSL, contenedor Docker), degradan de forma segura: sin caída del proceso, sin valores `NaN` o `null` y sin métricas engañosas.

**Cubierto por esta suite** (según la implementación vigente en `dev`):

| Elemento | Archivo de referencia | Qué se verifica |
|---|---|---|
| Colector de procesos | `src/collectors/procesos/proc_collector.cpp`, `proc_collector.h`, `collector_procesos.cpp` | `procesos.running` y `procesos.blocked` (de `/proc/stat`) y `procesos.total` (4.º campo de `/proc/loadavg`); `running` se recorta al `total`. |
| Top de procesos | `src/collectors/procesos/top_procesos.cpp`, `top_procesos.hpp`, y `GET /processes/top` registrado en `src/main.cpp` | Orden descendente por uso combinado (`cpu_porcentaje` más memoria RSS como porcentaje de la memoria total), parámetro `limit` (1 a 100, por defecto 10) y rechazo de otros parámetros con 400. |
| Colector de temperatura | `src/collectors/temperatura/temp_collector.cpp`, `temp_collector.h`, `collector_temperatura.cpp` | Lee solo `/sys/class/thermal/thermal_zone0/temp` (milicelsius); fuera de 0 a 150 °C, ilegible o ausente, no emite métrica. Métrica `temperatura.cpu` en `celsius`. |
| Colector de batería | `src/collectors/bateria/bateria_collector.cpp`, `bateria_collector.hpp` | Lee solo `/sys/class/power_supply/BAT0` (`capacity` y `status`); sin batería no emite métricas. Métricas `bateria.porcentaje` y `bateria.cargando` (1 solo con el estado exacto `Charging`). |
| Salida `--once` | `src/main.cpp` | Los tres colectores están siempre registrados; sus métricas se observan con `--once --format json` y `--once --format prometheus`. |

**Notas sobre la implementación:**

- `procesos.total` sale del 4.º campo de `/proc/loadavg`, que cuenta entidades de planificación del kernel, es decir, **hilos**. Por eso se contrasta con `ps -eL` y no con `ps -e` (`PULSE-COL3-02`).
- Estas métricas **no se guardan en SQLite** (solo se persisten 10 métricas de CPU, memoria, disco y red), así que no aparecen en `/metrics` ni en `/metrics/history`.
- En `GET /processes/top` el parámetro se llama `limit`; en `/metrics/history` se llama `limite`.

**Fuera de alcance:**

- Colectores de CPU, memoria, disco, red, `loadavg` y `uptime`.
- Formateadores CSV y texto, y persistencia en SQLite.
- Implementación de Windows de `top_procesos.cpp` (sección `_WIN32`); esta suite se ejecuta solo en Linux.
- Pruebas automatizadas existentes (`tests/automatizados/`).
- Rendimiento, seguridad y configuración de red (cubiertos en otras suites).

## Entorno y precondiciones

- **Sistema:** Linux (Ubuntu/Debian o WSL2) o contenedor construido con el `Dockerfile` del repositorio. Los casos `PULSE-COL3-04`, `PULSE-COL3-11`, `PULSE-COL3-12`, `PULSE-COL3-14` y `PULSE-COL3-15` también usan `sudo` y `unshare` (paquete `util-linux`) para modificar `/sys` solo dentro de un espacio de montaje aislado; si no están disponibles, esos casos se marcan **Bloqueado**.
- **Herramientas:** `cmake` (3.16+), `g++`, `curl`, `sqlite3`, `ps` (paquete `procps`), `awk`, `dd` y `yes`.
- **Binario compilado** desde la raíz del repositorio:

  ```bash
  cmake -S . -B build && cmake --build build
  export BIN="$PWD/build/bin/chuspapulse"
  export BASE="http://127.0.0.1:18080"
  git rev-parse --short HEAD
  ```

  El último comando da el commit SHA que se registra en el informe.

- **Función auxiliar `valor`:** devuelve el campo `valor` de una métrica dentro de una salida JSON de `--once`. Se define una vez por terminal:

  ```bash
  valor() { grep -o "{[^{}]*\"nombre\":\"$1\"[^{}]*}" "$2" | sed 's/.*"valor"://; s/[},].*//'; }
  ```

- **Directorio limpio por caso:** cada caso empieza con `cd "$(mktemp -d)"`. No existe `chuspapulse.toml` ni `pulso.toml` y `chuspapulse.db` se crea vacía.
- **Puerto de prueba:** `18080`. Antes de cada caso, `ss -ltn | grep ':18080 '` no debe mostrar nada.
- **Arranque estándar (A):** muestreo cada 1000 ms.

  ```bash
  CHUSPAPULSE_SERVIDOR_PUERTO=18080 "$BIN" --interval 1000 > server.log 2>&1 & echo $! > pid; sleep 5
  ```

- **Detención (D):**

  ```bash
  kill "$(cat pid)"; while kill -0 "$(cat pid)" 2>/dev/null; do sleep 0.5; done
  ```

- **Disponibilidad de `/processes/top`:** tras un arranque (A), `curl -s -o /dev/null -w '%{http_code}\n' "$BASE/processes/top"` debe imprimir `200`. Si imprime `404`, los casos `PULSE-COL3-06`, `07`, `08` y `09` se marcan **Bloqueado** y se abre un issue de tipo `bug`.
- **Inventario del entorno** (se anota en el informe antes de empezar):

  ```bash
  ls /sys/class/thermal/ ; ls /sys/class/power_supply/ ; uname -a ; nproc
  ```

## Casos de prueba

### PULSE-COL3-01: las tres métricas de procesos aparecen con su unidad

- **Tipo:** Válido
- **Escenario:** una ejecución única entrega `procesos.running`, `procesos.blocked` y `procesos.total` en JSON.
- **Datos de entrada concretos:** `--once --format json`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format json > once.json 2> once.err; echo "exit=$?"`
  3. `grep -o '"nombre":"procesos\.[a-z]*"' once.json | sort`
  4. `for m in procesos.running procesos.blocked procesos.total; do echo "$m=$(valor $m once.json)"; done`
  5. `grep -o '{[^{}]*"nombre":"procesos.total"[^{}]*}' once.json`
- **Resultado esperado verificable:**
  - El paso 2 imprime `exit=0`.
  - El paso 3 lista exactamente `"nombre":"procesos.blocked"`, `"nombre":"procesos.running"` y `"nombre":"procesos.total"`.
  - El paso 4 muestra tres enteros mayores o iguales a `0`, con `procesos.total` mayor que `0` y `procesos.running` mayor o igual a `1`.
  - El paso 5 contiene `"unidad":"cantidad"`.

### PULSE-COL3-02: `procesos.total` frente a `ps`

- **Tipo:** Válido
- **Escenario:** el total reportado se contrasta con la cantidad de hilos y de procesos que ve `ps`.
- **Datos de entrada concretos:** `--once --format json`, `ps -eL` (hilos) y `ps -e` (procesos).
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format json > once.json 2>/dev/null`
  3. `T=$(valor procesos.total once.json); echo "total=$T"`
  4. `PL=$(ps -eL --no-headers | wc -l); PP=$(ps -e --no-headers | wc -l); echo "hilos=$PL procesos=$PP"`
  5. `awk -v t="$T" -v p="$PL" 'BEGIN {d=t-p; if (d<0) d=-d; lim=p*0.10; if (lim<20) lim=20; print "dif=" d, "limite=" lim, (d<=lim ? "OK" : "FUERA")}'`
- **Resultado esperado verificable:**
  - El paso 5 imprime `OK`: la diferencia con `ps -eL` es menor o igual al 10 % (mínimo 20), por los procesos que nacen o terminan entre ambas lecturas.
  - `hilos` es mayor o igual que `procesos`. Si `total` se parece más a `procesos` que a `hilos` y las dos cifras difieren en más de 20, se registra en el informe como hallazgo.

### PULSE-COL3-03: `procesos.running` frente a `/proc/stat` y `ps`

- **Tipo:** Válido
- **Escenario:** los procesos en ejecución coinciden con la fuente original y con `ps`.
- **Datos de entrada concretos:** `--once --format json`, `/proc/stat` y `ps -eLo stat`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format json > once.json 2>/dev/null; R=$(valor procesos.running once.json)`
  3. `RS=$(awk '/^procs_running/ {print $2}' /proc/stat); echo "json=$R proc_stat=$RS"`
  4. `PR=$(ps -eLo stat --no-headers | grep -c '^R'); echo "ps_R=$PR"`
  5. `awk -v a="$R" -v b="$PR" 'BEGIN {d=a-b; if (d<0) d=-d; print "dif=" d, (d<=3 ? "OK" : "FUERA")}'`
- **Resultado esperado verificable:**
  - `R` es mayor o igual a `1`.
  - La diferencia entre `json` y `proc_stat` del paso 3 es menor o igual a `3`.
  - El paso 5 imprime `OK`.

### PULSE-COL3-04: `procesos.blocked` con y sin carga de E/S

- **Tipo:** Borde
- **Escenario:** el contador de procesos bloqueados sigue a `/proc/stat` en reposo y con escritura intensiva a disco.
- **Datos de entrada concretos:** `dd if=/dev/zero of=carga.bin bs=1M count=1000 oflag=direct` (1 GB de escritura directa).
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format json > a.json 2>/dev/null; echo "json=$(valor procesos.blocked a.json) proc_stat=$(awk '/^procs_blocked/ {print $2}' /proc/stat) ps_D=$(ps -eLo stat --no-headers | grep -c '^D')"`
  3. `dd if=/dev/zero of=carga.bin bs=1M count=1000 oflag=direct status=none & echo $! > dd.pid; sleep 1`
  4. `"$BIN" --once --format json > b.json 2>/dev/null; echo "json=$(valor procesos.blocked b.json) proc_stat=$(awk '/^procs_blocked/ {print $2}' /proc/stat) ps_D=$(ps -eLo stat --no-headers | grep -c '^D')"`
  5. `wait "$(cat dd.pid)"; rm -f carga.bin`
- **Resultado esperado verificable:**
  - En los pasos 2 y 4, `json` es un entero mayor o igual a `0` y su diferencia con `proc_stat` es menor o igual a `3`.
  - En el paso 4 el valor puede subir respecto al paso 2; no se exige que lo haga, pero se registran ambos valores.
  - Si el sistema no tiene 1 GB libres, el caso se marca **Bloqueado**.

### PULSE-COL3-05: cotas de las tres métricas en 20 ejecuciones consecutivas

- **Tipo:** Borde
- **Escenario:** `running` y `blocked` nunca superan a `total` (el código recorta `running` al `total`) y ninguna lectura sale vacía.
- **Datos de entrada concretos:** 20 ejecuciones de `--once --format json`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `for i in $(seq 1 20); do "$BIN" --once --format json > o.json 2>/dev/null; echo "$(valor procesos.running o.json) $(valor procesos.blocked o.json) $(valor procesos.total o.json)"; done | tee rep.txt`
  3. `awk 'NF!=3 || $1>$3 || $2>$3 || $1<0 || $2<0 || $3<1 {bad++} END {print "lineas=" NR, "invalidas=" (bad+0)}' rep.txt`
- **Resultado esperado verificable:**
  - El paso 3 imprime `lineas=20 invalidas=0`.

### PULSE-COL3-06: orden de `/processes/top` con un proceso que consume CPU

- **Tipo:** Válido
- **Escenario:** el proceso que más CPU usa aparece primero y la lista está ordenada por uso combinado de CPU y memoria.
- **Datos de entrada concretos:** `GET /processes/top?limit=5` con `yes > /dev/null` corriendo.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `MEMT=$(awk '/^MemTotal/ {print $2*1024}' /proc/meminfo); echo "$MEMT"`
  3. Arranque estándar (A) y `curl -s -o /dev/null -w '%{http_code}\n' "$BASE/processes/top"`.
  4. `yes > /dev/null & echo $! > hog.pid; sleep 2`
  5. `curl -s "$BASE/processes/top?limit=5" > top.json; cat top.json`
  6. `grep -o '{[^{}]*}' top.json | sed -E 's/.*"cpu":([^,}]*).*"memoria":([^,}]*).*"nombre":"([^"]*)".*"pid":([0-9]+).*/\1 \2 \3 \4/' > top.txt; cat top.txt`
  7. `awk -v mt="$MEMT" '{u=$1+$2/mt*100; print NR, "uso=" u; if (NR>1 && u>prev+0.5) bad=1; prev=u} END {print "orden_ok=" (bad ? 0 : 1)}' top.txt`
  8. `awk -v h="$(cat hog.pid)" '$NF==h {print "posicion_yes=" NR}' top.txt`
  9. `kill "$(cat hog.pid)"` y Detención (D).
- **Resultado esperado verificable:**
  - El paso 3 imprime `200`. Si imprime `404`, ver las precondiciones.
  - El paso 6 produce entre `1` y `5` líneas. Si el archivo queda vacío porque el JSON tiene otra forma, se pega el JSON real del paso 5 en el informe y el caso se marca **Falla**.
  - El paso 7 imprime `orden_ok=1`.
  - El paso 8 imprime `posicion_yes=` con un valor de `1` a `3`.

### PULSE-COL3-07: límites de `limit` en `/processes/top`

- **Tipo:** Borde
- **Escenario:** valores en los extremos del rango permitido (1 a 100) y valor por defecto sin parámetro.
- **Datos de entrada concretos:** `limit=1`, `limit=5`, `limit=100` y sin parámetro.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A).
  3. `for q in 'limit=1' 'limit=5' 'limit=100' ''; do curl -s -o r.json -w "q='$q' http=%{http_code} " "$BASE/processes/top?$q"; echo "entradas=$(grep -o '"pid"' r.json | wc -l)"; done`
  4. Detención (D).
- **Resultado esperado verificable:**
  - Las cuatro respuestas son `http=200`.
  - `limit=1` da `entradas=1`; `limit=5` da como máximo `5`; `limit=100` da como máximo `100` y no menos que `limit=5`; sin parámetro da como máximo `10` (valor por defecto).

### PULSE-COL3-08: parámetros inválidos en `/processes/top`

- **Tipo:** Inválido
- **Escenario:** el endpoint solo admite `limit` con un entero de 1 a 100 y rechaza lo demás.
- **Datos de entrada concretos:** `limit=0`, `limit=101`, `limit=-1`, `limit=abc`, `limit=` (vacío), `foo=1` y `limit=5&x=1`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A).
  3. `for q in 'limit=0' 'limit=101' 'limit=-1' 'limit=abc' 'limit=' 'foo=1' 'limit=5&x=1'; do printf '%s -> ' "$q"; curl -s -w ' %{http_code}\n' "$BASE/processes/top?$q"; done`
  4. `kill -0 "$(cat pid)" && echo vivo`
  5. Detención (D).
- **Resultado esperado verificable:**
  - Los cinco primeros valores devuelven `400` con `{"error":"parametro invalido: limit debe ser un entero entre 1 y 100"}`.
  - `foo=1` y `limit=5&x=1` devuelven `400` con `{"error":"parametro no soportado: solo se admite limit"}`.
  - El paso 4 imprime `vivo`.

### PULSE-COL3-09: estructura de `/processes/top` sin `null` ni duplicados

- **Tipo:** Válido
- **Escenario:** cada entrada es completa y los valores numéricos son finitos (un valor no finito aparecería como `null` en el JSON).
- **Datos de entrada concretos:** `GET /processes/top?limit=10`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A).
  3. `curl -s -D h.txt "$BASE/processes/top?limit=10" -o top.json; head -1 h.txt; grep -i '^content-type' h.txt`
  4. `grep -c ':null' top.json`
  5. `grep -o '{[^{}]*}' top.json | awk '!(/"cpu":/ && /"memoria":/ && /"nombre":/ && /"pid":/) {bad++} END {print "entradas=" NR, "incompletas=" (bad+0)}'`
  6. `grep -o '"pid":[0-9]*' top.json | sed 's/.*://' | sort -n | uniq -d | wc -l`
  7. `grep -o '"pid":[0-9]*' top.json | awk -F: '$2<=0' | wc -l`
  8. `grep -c '"nombre":""' top.json`
  9. Detención (D).
- **Resultado esperado verificable:**
  - El paso 3 muestra `200` y `Content-Type: application/json`.
  - Los pasos 4, 6, 7 y 8 imprimen `0`.
  - El paso 5 imprime `incompletas=0` y `entradas` mayor que `0`.

### PULSE-COL3-10: lectura de temperatura cuando existe `thermal_zone0`

- **Tipo:** Válido
- **Escenario:** en un equipo con `/sys/class/thermal/thermal_zone0/temp`, `temperatura.cpu` coincide con el valor del sistema.
- **Datos de entrada concretos:** `--once --format json` y `--once --format prometheus`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `test -r /sys/class/thermal/thermal_zone0/temp && cat /sys/class/thermal/thermal_zone0/temp || echo "no existe"`. Si imprime `no existe`, el caso se marca **Bloqueado** y se ejecuta `PULSE-COL3-11`.
  3. `RAW=$(cat /sys/class/thermal/thermal_zone0/temp); "$BIN" --once --format json > once.json 2>/dev/null; C=$(valor temperatura.cpu once.json); echo "raw=$RAW json=$C"`
  4. `awk -v r="$RAW" -v c="$C" 'BEGIN {d=r/1000-c; if (d<0) d=-d; print "dif=" d, (d<=5 && c>=0 && c<=150 ? "OK" : "FUERA")}'`
  5. `grep -o '{[^{}]*"nombre":"temperatura.cpu"[^{}]*}' once.json`
  6. `"$BIN" --once --format prometheus 2>/dev/null | grep '^chuspapulse_temperatura_cpu '`
- **Resultado esperado verificable:**
  - El paso 4 imprime `OK`.
  - El paso 5 contiene `"unidad":"celsius"`.
  - El paso 6 imprime una sola línea `chuspapulse_temperatura_cpu <valor>`.

### PULSE-COL3-11: ausencia limpia de sensores térmicos

- **Tipo:** Borde
- **Escenario:** sin `thermal_zone0` el proceso no cae, no emite `temperatura.cpu` ni valores `NaN`, y deja un aviso.
- **Datos de entrada concretos:** `--once --format json` sin `/sys/class/thermal`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Si `ls /sys/class/thermal/thermal_zone0/temp` falla (VM, WSL o contenedor), usar la **opción A**. Si existe, usar la **opción B**.
  3. **Opción A:** `"$BIN" --once --format json > once.json 2> once.err; echo "exit=$?"`. En un contenedor también sirve `docker build -t chuspapulse-test .` y `docker run --rm chuspapulse-test --once --format json > once.json 2> once.err; echo "exit=$?"`.
  4. **Opción B:** `sudo env BIN="$BIN" unshare -m sh -c 'mount -t tmpfs tmpfs /sys/class/thermal && "$BIN" --once --format json > once.json 2> once.err; echo "exit=$?"'`
  5. `grep -c 'temperatura\.cpu' once.json`
  6. `grep -c -E ':(null|NaN|nan|inf)' once.json`
  7. `grep -h 'temp_collector' once.json once.err`
  8. `grep -c 'procesos.total' once.json`
- **Resultado esperado verificable:**
  - El paso 3 o 4 imprime `exit=0`.
  - Los pasos 5 y 6 imprimen `0`.
  - El paso 7 muestra una línea `temp_collector: No se pudo abrir el archivo de temperatura [/sys/class/thermal/thermal_zone0/temp]`.
  - El paso 8 imprime `1`: los demás colectores siguen funcionando.
  - Si `sudo` o `unshare` no están disponibles en la opción B, se marca **Bloqueado**.

### PULSE-COL3-12: ausencia limpia de batería

- **Tipo:** Borde
- **Escenario:** sin `/sys/class/power_supply/BAT0` el proceso no cae y no emite métricas de batería.
- **Datos de entrada concretos:** `--once --format json` sin `BAT0`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Si `ls /sys/class/power_supply/BAT0` falla (servidor, VM, WSL o contenedor), usar la **opción A**. Si existe (portátil), usar la **opción B**.
  3. **Opción A:** `"$BIN" --once --format json > once.json 2> once.err; echo "exit=$?"`
  4. **Opción B:** `sudo env BIN="$BIN" unshare -m sh -c 'mount -t tmpfs tmpfs /sys/class/power_supply && "$BIN" --once --format json > once.json 2> once.err; echo "exit=$?"'`
  5. `grep -c 'bateria\.' once.json`
  6. `grep -c -E ':(null|NaN|nan|inf)' once.json`
  7. `grep -h 'bateria_collector' once.json once.err`
  8. `grep -c 'procesos.total' once.json`
- **Resultado esperado verificable:**
  - El paso 3 o 4 imprime `exit=0`.
  - Los pasos 5 y 6 imprimen `0`.
  - El paso 7 muestra una línea `[bateria_collector] Fuente de bateria no disponible en '/sys/class/power_supply/BAT0'`.
  - El paso 8 imprime `1`.

### PULSE-COL3-13: lectura de batería cuando existe `BAT0`

- **Tipo:** Válido
- **Escenario:** en un equipo con batería, porcentaje y estado de carga coinciden con el sistema.
- **Datos de entrada concretos:** `--once --format json`, `capacity` y `status` de `BAT0`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `ls /sys/class/power_supply/BAT0 || echo "no existe"`. Si imprime `no existe`, el caso se marca **Bloqueado**.
  3. `CAP=$(cat /sys/class/power_supply/BAT0/capacity); ST=$(cat /sys/class/power_supply/BAT0/status); echo "capacity=$CAP status=$ST"`
  4. `"$BIN" --once --format json > once.json 2>/dev/null; P=$(valor bateria.porcentaje once.json); CG=$(valor bateria.cargando once.json); echo "porcentaje=$P cargando=$CG"`
  5. `awk -v a="$P" -v b="$CAP" 'BEGIN {d=a-b; if (d<0) d=-d; print "dif=" d, (d<=2 ? "OK" : "FUERA")}'`
  6. `grep -o '"unidad":"[a-z]*","valor"' once.json | sort | uniq -c`
- **Resultado esperado verificable:**
  - El paso 5 imprime `OK`.
  - `cargando` es `1` si `status` es exactamente `Charging` y `0` en cualquier otro estado (`Discharging`, `Full`, `Not charging`, `Unknown`).
  - El paso 6 incluye las unidades `porcentaje` y `booleano`.

### PULSE-COL3-14: lecturas inválidas de temperatura

- **Tipo:** Inválido
- **Escenario:** un archivo de temperatura ilegible, vacío o fuera de rango no debe producir una métrica ni romper el proceso. Se simula con un archivo montado solo dentro de un espacio de montaje aislado.
- **Datos de entrada concretos:** `abc`, vacío, `200000` (200 °C) y `-5000` (-5 °C).
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `test -e /sys/class/thermal/thermal_zone0/temp || echo "no existe"`. Si imprime `no existe`, el caso se marca **Bloqueado** (no hay destino para el montaje).
  3. `for v in abc '' 200000 -5000; do printf '%s\n' "$v" > fake-temp; echo "valor='$v'"; sudo env BIN="$BIN" unshare -m sh -c 'mount --bind "$PWD/fake-temp" /sys/class/thermal/thermal_zone0/temp && "$BIN" --once --format json > o.json 2> o.err; echo "exit=$?"'; echo "metrica=$(grep -c 'temperatura\.cpu' o.json)"; grep -h 'temp_collector' o.json o.err; done`
- **Resultado esperado verificable:**
  - Para los cuatro valores: `exit=0` y `metrica=0`.
  - `abc` y el valor vacío muestran `temp_collector: Error al leer el valor de temperatura`.
  - `200000` muestra `temp_collector: Temperatura fuera del rango plausible: 200.000000 C`.
  - `-5000` muestra `temp_collector: Temperatura fuera del rango plausible: -5.000000 C`.
  - Si el montaje falla (`mount: ... Operation not permitted`), se marca **Bloqueado** y se anota el mensaje.

### PULSE-COL3-15: límites del rango plausible de temperatura

- **Tipo:** Borde
- **Escenario:** los extremos 0 °C y 150 °C son válidos; 150,001 °C no.
- **Datos de entrada concretos:** `0`, `45678`, `150000` y `150001` (milicelsius).
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `test -e /sys/class/thermal/thermal_zone0/temp || echo "no existe"`. Si imprime `no existe`, el caso se marca **Bloqueado**.
  3. `for v in 0 45678 150000 150001; do printf '%s\n' "$v" > fake-temp; echo "raw=$v"; sudo env BIN="$BIN" unshare -m sh -c 'mount --bind "$PWD/fake-temp" /sys/class/thermal/thermal_zone0/temp && "$BIN" --once --format json > o.json 2> o.err; echo "exit=$?"'; echo "valor=$(valor temperatura.cpu o.json)"; done`
- **Resultado esperado verificable:**
  - `0` da `valor=0`.
  - `45678` da `valor` igual a `45.678` con una tolerancia de `0.001`.
  - `150000` da `valor=150`.
  - `150001` da `valor=` vacío y un aviso `Temperatura fuera del rango plausible`.
  - Todas las ejecuciones terminan con `exit=0`.

### PULSE-COL3-16: ejecución del servicio durante 30 segundos con los tres colectores

- **Tipo:** Válido
- **Escenario:** el servicio completo corre con los colectores de procesos, temperatura y batería activos, haya o no sensores, sin errores de recolección.
- **Datos de entrada concretos:** `--interval 1000`, 30 s.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque estándar (A) y `sleep 30`.
  3. `kill -0 "$(cat pid)" && echo vivo`
  4. `curl -s -o /dev/null -w '%{http_code}\n' "$BASE/health"`
  5. `grep -c 'Error en collector' server.log`
  6. `grep -c -i -E 'segmentation|terminate called|abort' server.log`
  7. `grep -h 'temp_collector\|bateria_collector' server.log | sort | uniq -c`
  8. Detención (D) y `sqlite3 chuspapulse.db 'PRAGMA integrity_check; SELECT COUNT(*) FROM snapshots;'`
- **Resultado esperado verificable:**
  - El paso 3 imprime `vivo` y el paso 4 imprime `200`.
  - Los pasos 5 y 6 imprimen `0` en un Linux normal; si el paso 5 es mayor que `0`, se pega el texto de las líneas en el informe.
  - El paso 7 se registra como evidencia (avisos esperados si no hay sensor o batería).
  - El paso 8 imprime `ok` y un número de filas entre `25` y `31`.

## Plantilla de registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-COL3-01 | | | | |
| PULSE-COL3-02 | | | | |
| PULSE-COL3-03 | | | | |
| PULSE-COL3-04 | | | | |
| PULSE-COL3-05 | | | | |
| PULSE-COL3-06 | | | | |
| PULSE-COL3-07 | | | | |
| PULSE-COL3-08 | | | | |
| PULSE-COL3-09 | | | | |
| PULSE-COL3-10 | | | | |
| PULSE-COL3-11 | | | | |
| PULSE-COL3-12 | | | | |
| PULSE-COL3-13 | | | | |
| PULSE-COL3-14 | | | | |
| PULSE-COL3-15 | | | | |
| PULSE-COL3-16 | | | | |
