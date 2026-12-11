# Plan de pruebas manuales: colectores de CPU, memoria y disco

## Objetivo y alcance

**Objetivo:** verificar de forma manual que los colectores de CPU, memoria y disco de ChuspaPulse reportan valores coherentes con las herramientas del sistema operativo (`top`/`mpstat`, `free -b` y `df -B1`), que respetan sus rangos válidos (`0..100 %`, `used <= total`), que el uso de CPU reacciona ante una carga sintética y que el disco reportado corresponde al sistema de archivos raíz y no a discos virtuales.

**Cubierto por esta suite** (según la implementación vigente en `dev`):

| Elemento | Archivo de referencia | Qué se verifica |
|---|---|---|
| Colector de CPU (Linux) | `src/platform/linux/collector_cpu.cpp`, `collector_cpu.hpp` | `cpu.usage` (`porcentaje`): `100 × (1 − Δ(idle+iowait) / Δtotal)` a partir de la línea `cpu` de `/proc/stat`, recortado a `0..100`; sin muestra previa (`hayMuestraAnterior_ = false`) o con contadores que retroceden, vale `0`. `cpu.cores` (`cantidad`): número de líneas `cpuN` de `/proc/stat`. |
| Cálculo de uso de CPU | `src/collectors/cpu/cpu_usage.cpp` | Misma fórmula (`CalcularUsoCPU`, `ObtenerUsoCPU`): primera llamada `0.0`, contadores inconsistentes `0.0`, resultado recortado a `0..100`. |
| Colector de memoria | `src/collectors/memory/ram_usage.cpp` | Única métrica `memory.used` (`bytes`) = (`MemTotal` − `MemAvailable`) de `/proc/meminfo`, convertido de kB a bytes. |
| Colector de disco | `src/collectors/disk/disk_usage.cpp` | `disk.total`, `disk.used`, `disk.free` (`bytes`) de `statvfs("/")`: `total = f_blocks × f_frsize`, `free = f_bavail × f_frsize`, `used = total − free`. |
| Selección por CLI | `src/cli/arg_parser.cpp`, `src/collectors/collector_registry.cpp` | `--metrics cpu,ram,disk` habilita colectores; valores desconocidos o vacíos se rechazan. `--format json\|csv\|prometheus\|text` en `--once`. |
| Modo daemon | `src/main.cpp`, `src/http/handler_prometheus.cpp` | Evolución de `cpu_usage` en la tabla `snapshots` de SQLite y exposición en `GET /metrics/prometheus` (prefijo `chuspapulse_`). |

**Notas sobre la implementación (lectura de código, no ejecutada):**

- `--once` crea los colectores y llama a `recolectar()` **una sola vez** (`src/main.cpp`, `run_once_mode`). Como el uso de CPU necesita dos lecturas, es probable que `cpu.usage` salga `0` en `--once` aunque la CPU esté cargada. `PULSE-COL1-04` lo comprueba; si se confirma, se registra como **Falla** y se abre un issue de tipo `bug`.
- El colector de disco **no filtra discos**: solo consulta `/`. El "filtrado de discos virtuales" se verifica comprobando que no aparecen métricas de `tmpfs`, `devtmpfs`, `overlay`, `squashfs` ni dispositivos `loop`, y que `disk.*` coincide con `/`.
- `disk.used` incluye los bloques reservados para root, así que se compara con `Size − Avail` de `df` y **no** con su columna `Used`.
- `free -b` calcula su columna `used` de forma distinta según la versión de `procps`; por eso `memory.used` se compara con `total − available`.
- `--metrics` solo admite `cpu`, `ram` y `disk`; con los tres (o sin la opción) se registra el conjunto completo.

**Fuera de alcance:**

- Colectores de red, procesos, `loadavg`, `uptime`, temperatura y batería.
- Implementaciones de Windows (`src/platform/windows/collector_cpu.cpp` y la sección `_WIN32` de `disk_usage.cpp`); esta suite se ejecuta solo en Linux.
- `src/platform/linux/collector_memory.cpp` (`CollectorMemoryLinux`), que no está registrado en `collector_registry.cpp`.
- Formatos CSV y texto, contenido detallado de los endpoints HTTP (cubierto en `http-metrics-y-prometheus.md`) y pruebas automatizadas de `tests/automatizados/`.
- Rendimiento, seguridad y configuración por archivo TOML.

## Entorno y precondiciones

- **Sistema:** Linux (Ubuntu/Debian o WSL2) o contenedor construido con el `Dockerfile` del repositorio. En el contenedor, `/` suele ser `overlay`; se anota en el informe.
- **Herramientas:** `cmake` (3.16+), `g++`, `curl`, `sqlite3`, `procps` (`free`, `top`, `ps`), `sysstat` (`mpstat`), `coreutils` (`df`, `nproc`, `yes`), `util-linux` (`findmnt`, `lsblk`) y `awk`.

  ```bash
  sudo apt-get install -y cmake g++ curl sqlite3 procps sysstat util-linux
  ```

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

- **Carga sintética de CPU:** un proceso `yes` por núcleo.

  ```bash
  cargar() { for i in $(seq "$(nproc)"); do yes > /dev/null & done; }
  descargar() { pkill -x yes; }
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

- **Esquema SQLite:** tras un arranque (A), `sqlite3 chuspapulse.db '.schema snapshots'` debe mostrar las columnas `timestamp` y `cpu_usage`. Si los nombres difieren, se adaptan las consultas de `PULSE-COL1-08` y se anota en el informe.
- **Inventario del entorno** (se anota en el informe antes de empezar):

  ```bash
  uname -a ; nproc ; grep -c '^cpu[0-9]' /proc/stat ; free -b ; df -B1 / ; findmnt -rn -o TARGET,FSTYPE / ; mpstat -V ; free -V
  ```

- **Sin otra carga:** durante los casos de reposo no se ejecutan compilaciones ni otros procesos pesados.

## Casos de prueba

### PULSE-COL1-01: las métricas de CPU, memoria y disco aparecen con su unidad

- **Tipo:** Válido
- **Escenario:** una ejecución única entrega todas las métricas de los tres colectores en JSON.
- **Datos de entrada concretos:** `--once --format json`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format json > once.json 2> once.err; echo "exit=$?"`
  3. `grep -o '"nombre":"\(cpu\|memory\|disk\)\.[a-z]*"' once.json | sort`
  4. `for m in cpu.usage cpu.cores memory.used disk.total disk.used disk.free; do grep -o "{[^{}]*\"nombre\":\"$m\"[^{}]*}" once.json; done`
- **Resultado esperado verificable:**
  - El paso 2 imprime `exit=0`.
  - El paso 3 lista exactamente `cpu.cores`, `cpu.usage`, `disk.free`, `disk.total`, `disk.used` y `memory.used`, una vez cada una.
  - En el paso 4, `cpu.usage` tiene `"unidad":"porcentaje"`, `cpu.cores` tiene `"unidad":"cantidad"` y `memory.used`, `disk.total`, `disk.used` y `disk.free` tienen `"unidad":"bytes"`.

### PULSE-COL1-02: `cpu.cores` frente a `/proc/stat` y `nproc`

- **Tipo:** Válido
- **Escenario:** el número de núcleos reportado coincide con las líneas `cpuN` de `/proc/stat`.
- **Datos de entrada concretos:** `--once --format json`, `/proc/stat`, `nproc` y `nproc --all`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format json > once.json 2>/dev/null; C=$(valor cpu.cores once.json)`
  3. `echo "json=$C proc_stat=$(grep -c '^cpu[0-9]' /proc/stat) nproc=$(nproc) nproc_all=$(nproc --all)"`
- **Resultado esperado verificable:**
  - `json` es igual a `proc_stat`.
  - `json` es mayor o igual a `1`.
  - Si `nproc` difiere de `proc_stat` (por ejemplo, contenedor con `--cpuset-cpus`), se registran los dos valores en el informe; no es una falla.

### PULSE-COL1-03: `cpu.usage` en reposo frente a `mpstat` y `top`

- **Tipo:** Válido
- **Escenario:** con el sistema en reposo, el uso de CPU de `--once` es coherente con las herramientas del sistema.
- **Datos de entrada concretos:** `--once --format json`, `mpstat 1 5` y `top -bn2 -d1`, sin carga adicional.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format json > once.json 2>/dev/null; U=$(valor cpu.usage once.json); echo "json=$U"`
  3. `M=$(LC_ALL=C mpstat 1 5 | awk '/^Average/ && $2=="all" {print 100-$NF}'); echo "mpstat=$M"`
  4. `LC_ALL=C top -bn2 -d1 | grep '^%Cpu' | tail -1`
  5. `awk -v a="$U" -v b="$M" 'BEGIN {d=a-b; if (d<0) d=-d; print "dif=" d, (d<=15 ? "OK" : "FUERA")}'`
- **Resultado esperado verificable:**
  - `json` está entre `0` y `100`.
  - El paso 5 imprime `OK`: la diferencia con `mpstat` es de 15 puntos porcentuales o menos.
  - El uso de `top` (100 − `id` del paso 4) se registra en el informe como segunda referencia.

### PULSE-COL1-04: `cpu.usage` en `--once` bajo carga sintética

- **Tipo:** Borde
- **Escenario:** con todos los núcleos ocupados, `--once` debe reflejar un uso alto, igual que `mpstat`.
- **Datos de entrada concretos:** un `yes > /dev/null` por núcleo (`cargar`), `--once --format json` y `mpstat 1 5`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `cargar; sleep 3`
  3. `"$BIN" --once --format json > once.json 2>/dev/null; U=$(valor cpu.usage once.json); echo "json=$U"`
  4. `M=$(LC_ALL=C mpstat 1 5 | awk '/^Average/ && $2=="all" {print 100-$NF}'); echo "mpstat=$M"`
  5. `descargar`
  6. `awk -v a="$U" -v b="$M" 'BEGIN {d=a-b; if (d<0) d=-d; print "dif=" d, (d<=15 ? "OK" : "FUERA")}'`
- **Resultado esperado verificable:**
  - `mpstat` es mayor o igual a `80`. Si no lo es, el entorno no admite la carga y el caso se marca **Bloqueado**.
  - El paso 6 imprime `OK`.
  - Si `json` es `0` con `mpstat` mayor o igual a `80`, el caso se marca **Falla** y se abre un issue de tipo `bug` (ver la nota sobre `--once` en el alcance).

### PULSE-COL1-05: `memory.used` frente a `free -b`

- **Tipo:** Válido
- **Escenario:** la memoria usada coincide con `total − available` de `free -b` y no supera el total.
- **Datos de entrada concretos:** `--once --format json`, `free -b` y `/proc/meminfo`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format json > once.json 2>/dev/null; U=$(valor memory.used once.json)`
  3. `read T A < <(LC_ALL=C free -b | awk '/^Mem:/ {print $2, $7}'); echo "json=$U free_total=$T free_available=$A ref=$((T-A))"`
  4. `awk -v u="$U" -v t="$T" -v a="$A" 'BEGIN {r=t-a; d=u-r; if (d<0) d=-d; print "dif=" d, "limite=" t*0.02, (d<=t*0.02 ? "OK" : "FUERA"), (u<=t ? "used<=total" : "used>total")}'`
- **Resultado esperado verificable:**
  - El paso 4 imprime `OK` (diferencia de 2 % del total o menos, por la memoria que cambia entre lecturas) y `used<=total`.
  - `json` es mayor que `0`.

### PULSE-COL1-06: `disk.total`, `disk.free` y `disk.used` frente a `df -B1 /`

- **Tipo:** Válido
- **Escenario:** las métricas de disco coinciden con `df` sobre el sistema de archivos raíz.
- **Datos de entrada concretos:** `--once --format json` y `df -B1 --output=size,used,avail /`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format json > once.json 2>/dev/null; DT=$(valor disk.total once.json); DU=$(valor disk.used once.json); DF=$(valor disk.free once.json); echo "total=$DT used=$DU free=$DF"`
  3. `read S U A < <(df -B1 --output=size,used,avail / | tail -1); echo "df_size=$S df_used=$U df_avail=$A size_menos_avail=$((S-A))"`
  4. `awk -v dt="$DT" -v du="$DU" -v df="$DF" -v s="$S" -v u="$U" -v a="$A" 'BEGIN {lim=s*0.005; t=dt-s; if (t<0) t=-t; f=df-a; if (f<0) f=-f; x=du-(s-a); if (x<0) x=-x; print "total:", (t<=lim ? "OK" : "FUERA"), "free:", (f<=lim ? "OK" : "FUERA"), "used:", (x<=lim ? "OK" : "FUERA"), "used>=df_used:", (du>=u-lim ? "OK" : "FUERA")}'`
- **Resultado esperado verificable:**
  - El paso 4 imprime `OK` en las cuatro comprobaciones (tolerancia de 0,5 % del tamaño por escrituras entre lecturas).
  - `disk.used` puede ser mayor que `df_used`: la diferencia corresponde a los bloques reservados para root y no es una falla.

### PULSE-COL1-07: rangos válidos en 20 ejecuciones consecutivas

- **Tipo:** Borde
- **Escenario:** en ejecuciones repetidas, ningún valor sale de su rango ni es no numérico.
- **Datos de entrada concretos:** 20 ejecuciones de `--once --format json`; `MemTotal` de `/proc/meminfo`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `for i in $(seq 20); do "$BIN" --once --format json > r$i.json 2>/dev/null; done`
  3. `MT=$(awk '/^MemTotal:/ {print $2*1024}' /proc/meminfo); echo "memtotal_bytes=$MT"`
  4. `for f in r*.json; do awk -v c="$(valor cpu.usage $f)" -v k="$(valor cpu.cores $f)" -v u="$(valor memory.used $f)" -v t="$(valor disk.total $f)" -v du="$(valor disk.used $f)" -v df="$(valor disk.free $f)" -v mt="$MT" 'BEGIN {n="^[0-9]+([.][0-9]+)?([eE][-+]?[0-9]+)?$"; ok=(c~n && k~n && u~n && t~n && du~n && df~n); ok=ok && c>=0 && c<=100 && k>=1 && u>0 && u<=mt && du<=t && df<=t; s=du+df-t; if (s<0) s=-s; ok=ok && s<=t*0.0001; print (ok ? "OK" : "FUERA")}'; done | sort | uniq -c`
- **Resultado esperado verificable:**
  - El paso 4 imprime exactamente `20 OK`.
  - Esto cubre: `0 <= cpu.usage <= 100`, `memory.used <= MemTotal`, `disk.used <= disk.total`, `disk.free <= disk.total`, `disk.used + disk.free = disk.total` y ningún valor `NaN`, `null` o vacío.

### PULSE-COL1-08: reacción de `cpu_usage` bajo carga sintética en modo daemon

- **Tipo:** Válido
- **Escenario:** con muestreo cada 1000 ms, el uso de CPU almacenado sube con la carga y vuelve a bajar al retirarla.
- **Datos de entrada concretos:** arranque (A), `cargar` durante 20 s, `mpstat 1 15` en paralelo y consultas a la tabla `snapshots`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. Arranque (A) y `sleep 10`.
  3. `B=$(sqlite3 chuspapulse.db "SELECT AVG(cpu_usage) FROM (SELECT cpu_usage FROM snapshots ORDER BY timestamp DESC LIMIT 5);"); echo "base=$B"`
  4. `cargar; LC_ALL=C mpstat 1 15 | awk '/^Average/ && $2=="all" {print 100-$NF}' > mpstat.txt; sleep 5`
  5. `L=$(sqlite3 chuspapulse.db "SELECT AVG(cpu_usage) FROM (SELECT cpu_usage FROM snapshots ORDER BY timestamp DESC LIMIT 10);"); M=$(cat mpstat.txt); echo "carga=$L mpstat=$M"`
  6. `curl -sS "$BASE/metrics/prometheus" | grep -E '^chuspapulse_cpu'`
  7. `descargar; sleep 10`
  8. `R=$(sqlite3 chuspapulse.db "SELECT AVG(cpu_usage) FROM (SELECT cpu_usage FROM snapshots ORDER BY timestamp DESC LIMIT 5);"); echo "recuperado=$R"`
  9. `awk -v b="$B" -v l="$L" -v m="$M" -v r="$R" 'BEGIN {d=l-m; if (d<0) d=-d; print "sube:", (l>=b+30 ? "OK" : "FUERA"), "vs_mpstat:", (d<=15 ? "OK" : "FUERA"), "baja:", (r<=b+15 ? "OK" : "FUERA")}'`
  10. Detención (D).
- **Resultado esperado verificable:**
  - `mpstat` del paso 5 es mayor o igual a `80`. Si no lo es, el caso se marca **Bloqueado**.
  - El paso 6 muestra al menos una línea `chuspapulse_cpu...` con un valor numérico entre `0` y `100`.
  - El paso 9 imprime `OK` en las tres comprobaciones.

### PULSE-COL1-09: el disco reportado es `/` y no un disco virtual

- **Tipo:** Borde
- **Escenario:** aunque existan montajes `tmpfs`, `devtmpfs`, `overlay`, `squashfs` o dispositivos `loop`, solo se reporta un juego de métricas de disco y corresponde a `/`.
- **Datos de entrada concretos:** `findmnt`, `lsblk`, `--once --format json`, `--once --format prometheus` y `df -B1 --output=size / /dev/shm`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `findmnt -rn -t tmpfs,devtmpfs,overlay,squashfs -o TARGET,FSTYPE | head -20; lsblk -rn -o NAME,TYPE 2>/dev/null | grep -w loop | head`
  3. `"$BIN" --once --format json > once.json 2>/dev/null; grep -o '"nombre":"disk[^"]*"' once.json | sort | uniq -c`
  4. `"$BIN" --once --format prometheus 2>/dev/null | grep -i 'disk'`
  5. `echo "json_total=$(valor disk.total once.json)"; df -B1 --output=target,size / /dev/shm`
- **Resultado esperado verificable:**
  - El paso 3 lista exactamente tres líneas con conteo `1`: `disk.free`, `disk.total` y `disk.used`. No hay métricas `disk` con nombres de montaje o de dispositivo.
  - El paso 4 no contiene nombres ni etiquetas de `tmpfs`, `devtmpfs`, `squashfs`, `loop` ni de los montajes listados en el paso 2 (salvo `/`).
  - En el paso 5, `json_total` coincide con el tamaño de `/` (tolerancia 0,5 %) y, si `/dev/shm` tiene otro tamaño, no coincide con el de `/dev/shm`.
  - Si el paso 2 no muestra ningún montaje virtual, se registra en el informe y el caso se evalúa solo con los pasos 3 a 5.

### PULSE-COL1-10: `--metrics` habilita solo los colectores pedidos

- **Tipo:** Borde
- **Escenario:** con una lista parcial, solo aparecen las métricas de los colectores elegidos.
- **Datos de entrada concretos:** `--metrics ram` y `--metrics cpu,disk`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `"$BIN" --once --format json --metrics ram > ram.json 2>/dev/null; echo "exit=$?"; grep -o '"nombre":"\(cpu\|memory\|disk\)\.[a-z]*"' ram.json | sort`
  3. `"$BIN" --once --format json --metrics cpu,disk > cd.json 2>/dev/null; echo "exit=$?"; grep -o '"nombre":"\(cpu\|memory\|disk\)\.[a-z]*"' cd.json | sort`
- **Resultado esperado verificable:**
  - Los pasos 2 y 3 imprimen `exit=0`.
  - El paso 2 lista solo `memory.used`.
  - El paso 3 lista `cpu.cores`, `cpu.usage`, `disk.free`, `disk.total` y `disk.used`, sin `memory.used`.
  - Las métricas de otros colectores (red, procesos, etc.) pueden aparecer y no se evalúan.

### PULSE-COL1-11: `--metrics` con valores inválidos

- **Tipo:** Inválido
- **Escenario:** nombres desconocidos, elementos vacíos o lista vacía se rechazan sin emitir métricas.
- **Datos de entrada concretos:** `--metrics gpu`, `--metrics 'cpu,'`, `--metrics ''` y `--metrics 'cpu,,ram'`.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `for v in gpu 'cpu,' '' 'cpu,,ram'; do "$BIN" --once --format json --metrics "$v" > out.txt 2> err.txt; e=$?; echo "[$v] exit=$e metricas_en_stdout=$(grep -c '"nombre":"' out.txt)"; cat err.txt; done`
- **Resultado esperado verificable:**
  - Las cuatro ejecuciones tienen `exit` distinto de `0` y `metricas_en_stdout=0`.
  - `gpu` muestra `Error: metricas desconocidas: gpu`.
  - `cpu,` y `cpu,,ram` muestran `Error: metricas desconocidas: ""`.
  - `''` muestra `Error: la lista de --metrics esta vacia`.
  - Todas muestran `Metricas validas: cpu, ram, disk`.

### PULSE-COL1-12: `--format` inválido o sin valor en `--once`

- **Tipo:** Inválido
- **Escenario:** un formato no soportado o ausente se rechaza sin recolectar ni imprimir métricas.
- **Datos de entrada concretos:** `--format xml`, `--format JSON` (mayúsculas) y `--format` sin valor.
- **Pasos de ejecución:**
  1. `cd "$(mktemp -d)"`
  2. `for f in xml JSON; do "$BIN" --once --format "$f" > out.txt 2> err.txt; e=$?; echo "[$f] exit=$e metricas_en_stdout=$(grep -c 'cpu\|memory\|disk' out.txt)"; cat err.txt; done`
  3. `"$BIN" --once --format > out.txt 2> err.txt; echo "exit=$?"; cat err.txt`
- **Resultado esperado verificable:**
  - En el paso 2, ambas ejecuciones tienen `exit` distinto de `0`, `metricas_en_stdout=0` y muestran `Error: formato no soportado: <valor>` seguido de `Formatos validos: json, csv, prometheus, text`.
  - El paso 3 tiene `exit` distinto de `0` y muestra `Error: falta valor para --format`.

## Plantilla de registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-COL1-01 | | | | |
| PULSE-COL1-02 | | | | |
| PULSE-COL1-03 | | | | |
| PULSE-COL1-04 | | | | |
| PULSE-COL1-05 | | | | |
| PULSE-COL1-06 | | | | |
| PULSE-COL1-07 | | | | |
| PULSE-COL1-08 | | | | |
| PULSE-COL1-09 | | | | |
| PULSE-COL1-10 | | | | |
| PULSE-COL1-11 | | | | |
| PULSE-COL1-12 | | | | |
