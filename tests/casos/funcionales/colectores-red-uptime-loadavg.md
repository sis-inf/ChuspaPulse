# Plan de pruebas manuales: colectores de red, uptime y load average

## Objetivo y alcance

**Objetivo:** verificar de forma manual que los colectores de red, uptime y carga promedio reportan unidades y valores coherentes con `/proc`, que evolucionan correctamente en el tiempo (contadores de red crecientes, uptime que avanza, carga que reacciona a la actividad) y que ante entradas inválidas no se caen ni exponen valores engañosos (negativos o inventados).

**Cubierto por esta suite** (según la implementación vigente en `dev`):

| Elemento | Archivo de referencia | Qué se verifica |
|---|---|---|
| Colector de red | `src/collectors/network/net_usage.cpp`, `net_usage.h`, `network_io.cpp` | `network.rx_bytes` y `network.tx_bytes` en `bytes`: suma de todas las interfaces excepto `lo`, a partir de `/proc/net/dev` (campo 1 = bytes recibidos, campo 9 = bytes transmitidos). |
| Colector de uptime | `src/collectors/uptime/uptime_collector.cpp`, `collector_uptime.cpp` | `uptime.seconds` en `segundos`: primer campo de `/proc/uptime`, truncado a entero. |
| Colector de carga promedio | `src/collectors/loadavg/loadavg_collector.cpp`, `collector_loadavg.cpp` | `loadavg.1`, `loadavg.5` y `loadavg.15` en `carga`: tres primeros campos de `/proc/loadavg`, redondeados a 2 decimales. |
| Salida `--once` | binario `chuspapulse` | Las métricas se observan con `--once --format json`. |

**Notas sobre la implementación:**

- `net_usage.cpp` y `network_io.cpp` leen el mismo archivo y excluyen `lo`, pero difieren al fallar: `net_usage.cpp` lanza `ErrorRecoleccion`, mientras que `network_io.cpp` devuelve `{-1, -1}`. `src/core/SystemMonitor.cpp` (líneas 121 y 122) también asigna `net.rx` y `net.tx`. Esta suite verifica solo lo observable por `--once`, sin suponer cuál de las rutas produce la salida; por eso los casos `PULSE-COL2-14` y `PULSE-COL2-15` comprueban que nunca se exponga un valor negativo.
- `network.rx_bytes` y `network.tx_bytes` son **contadores acumulados desde el arranque**, no tasas.
- Como `lo` está excluida, el tráfico hacia `127.0.0.1` **no** incrementa `network.rx_bytes` ni `network.tx_bytes`: para generar tráfico medible hay que salir por otra interfaz (`PULSE-COL2-08` usa internet).
- `uptime.seconds` se trunca (no se redondea). Ante un `/proc/uptime` ilegible o negativo devuelve `0` y deja un aviso en `stderr`, sin lanzar excepción.
- `loadavg.*` se lee como `float` y se pasa a `double`, por lo que puede verse una representación binaria (por ejemplo `0.3499999940395355` en lugar de `0.35`); los casos toleran esa diferencia.
- Ante un `/proc/loadavg` inválido, el colector lanza `ErrorRecoleccion`.

**Fuera de alcance:**

- Colectores de CPU, memoria, disco, procesos, temperatura y batería (los de procesos, temperatura y batería están en `colectores-procesos-temperatura-bateria.md`).
- Formateadores CSV, texto y Prometheus, y persistencia en SQLite.
- Endpoints HTTP (`/metrics`, `/metrics/history`, `/health`); el servicio solo se arranca en `PULSE-COL2-09` para generar tráfico por `lo`.
- Cálculo de tasas de red (bytes por segundo), rendimiento y seguridad.
- Windows y macOS: esta suite se ejecuta solo en Linux.
- Pruebas automatizadas existentes (`tests/automatizados/`).

## Entorno y precondiciones

- **Sistema:** Linux (Ubuntu/Debian o WSL2) o contenedor construido con el `Dockerfile` del repositorio. La imagen final del `Dockerfile` no incluye `curl`, `sqlite3` ni `cmake`: en contenedor se instalan dentro (`apt-get install -y curl`) o los casos se ejecutan en el anfitrión.
- **Herramientas:** `cmake` (3.16+), `g++`, `curl`, `sqlite3`, `awk`, `ss`, `yes` y `nproc`. Los casos `PULSE-COL2-12` a `PULSE-COL2-15` usan además `sudo` y `unshare` (paquete `util-linux`); si no están disponibles, esos casos se marcan **Bloqueado**.
- **Red:** `PULSE-COL2-08` necesita salida a internet (`https://example.com`); sin ella se marca **Bloqueado**.
- **Binario compilado**, directorio de trabajo limpio y commit probado (se ejecuta una sola vez por terminal, desde la raíz del repositorio):

  ```bash
  cmake -S . -B build && cmake --build build
  export BIN="$PWD/build/bin/chuspapulse" BASE="http://127.0.0.1:18080"
  git rev-parse --short HEAD
  cd "$(mktemp -d)"
  ```

  El comando `git rev-parse` da el commit SHA que se registra en el informe. El directorio temporal no contiene `chuspapulse.toml` ni `pulso.toml`.

- **Funciones auxiliares** (se pegan una sola vez por terminal, después del `cd`):

  ```bash
  j() { "$BIN" --once --format json 2>/dev/null; }
  valor() { grep -o "{[^{}]*\"nombre\":\"$1\"[^{}]*}" "$2" | sed 's/.*"valor"://; s/[},].*//'; }
  cerca() { awk -v a="$1" -v b="$2" -v t="$3" 'BEGIN{d=a-b;if(d<0)d=-d;print (d<=t?"OK":"FALLA"),"dif="d}'; }
  pn() { awk 'NR>2{gsub(":"," ");if($1!="lo"){r+=$2;t+=$10}}END{print r,t}' /proc/net/dev; }
  lo() { awk '$1=="lo:"{print $2}' /proc/net/dev; }
  nn() { for m in network.rx_bytes network.tx_bytes; do echo "$m=[$(valor $m x.json)]"; done | awk -F'[][]' '{print} $2!=""&&$2+0<0{m++} END{print (m?"FALLA":"OK")}'; }
  falso() { rm -f x.json x.err; sudo env BIN="$BIN" F="$PWD/f" unshare -m sh -c 'T=$(echo "$0"|sed "s/PID/$$/"); mount --bind "$F" "$T" && exec "$BIN" --once --format json >x.json 2>x.err' "$1"; echo "exit=$?"; }
  ```

  - `j` ejecuta una muestra única en JSON; `valor NOMBRE ARCHIVO` imprime el campo `valor` de una métrica.
  - `cerca A B TOL` imprime `OK` si `|A-B| <= TOL`, o `FALLA`.
  - `pn` imprime los bytes RX y TX de `/proc/net/dev` sin `lo`; `lo` imprime los bytes RX de `lo`.
  - `falso RUTA` ejecuta el binario con el archivo `f` montado sobre `RUTA` solo dentro de un espacio de montaje aislado (no modifica el sistema); imprime `exit=<código>` y deja la salida en `x.json` y `x.err`. En `RUTA`, el texto `PID` se sustituye por el PID del proceso.
  - `nn` imprime `network.rx_bytes` y `network.tx_bytes` de `x.json` y `OK` si ninguno es negativo (ausente cuenta como válido; `PULSE-COL2-15` exige además que aparezcan).

- **Arranque del servicio (A)** y **detención (D)**, usados solo en `PULSE-COL2-09`:

  ```bash
  CHUSPAPULSE_SERVIDOR_PUERTO=18080 "$BIN" --interval 1000 > s.log 2>&1 & echo $! > pid; sleep 3
  kill $(cat pid)
  ```

  Antes del arranque, `ss -ltn | grep ':18080 '` no debe mostrar nada.

- **Evidencia:** cada caso está diseñado para terminar en una línea `OK` o `FALLA` junto con los valores usados. Con **una captura de pantalla por caso** (comandos y salida) basta como evidencia.
- **Inventario del entorno** (se anota en el informe antes de empezar):

  ```bash
  uname -a; nproc; cat /proc/uptime /proc/loadavg; awk 'NR>2{print $1}' /proc/net/dev
  ```

## Casos de prueba

### PULSE-COL2-01: `uptime.seconds` frente a `/proc/uptime`

- **Tipo:** Válido
- **Escenario:** el uptime reportado coincide con el primer campo de `/proc/uptime`.
- **Datos de entrada concretos:** `--once --format json` y `/proc/uptime`.
- **Pasos de ejecución:**
  1. `j > o.json; U=$(valor uptime.seconds o.json); P=$(cut -d' ' -f1 /proc/uptime)`
  2. `echo "json=$U proc=$P"; cerca "$P" "$U" 2`
- **Resultado esperado verificable:**
  - El paso 2 imprime `OK`: la diferencia entre `proc` y `json` es menor o igual a `2` segundos.
  - `json` es la parte entera de `proc` en el instante de la lectura (por ejemplo, `proc=5821.37` → `json=5821`).

### PULSE-COL2-02: unidad y formato entero de `uptime.seconds`

- **Tipo:** Válido
- **Escenario:** la métrica declara la unidad `segundos` y su valor es un entero positivo.
- **Datos de entrada concretos:** `--once --format json`.
- **Pasos de ejecución:**
  1. `j > o.json; grep -o '"nombre":"uptime.seconds"[^}]*' o.json`
  2. `awk -v u="$(valor uptime.seconds o.json)" 'BEGIN{print (u>0 && u==int(u) ? "OK":"FALLA"), u}'`
- **Resultado esperado verificable:**
  - El paso 1 muestra una única entrada que contiene `"unidad":"segundos"`.
  - El paso 2 imprime `OK` seguido del valor.

### PULSE-COL2-03: el uptime avanza entre dos muestreos separados por 5 segundos

- **Tipo:** Borde
- **Escenario:** consistencia temporal: el uptime del segundo muestreo es mayor que el del primero en aproximadamente el tiempo transcurrido.
- **Datos de entrada concretos:** dos ejecuciones de `--once` separadas por `sleep 5`.
- **Pasos de ejecución:**
  1. `j > a.json; sleep 5; j > b.json`
  2. `awk -v a="$(valor uptime.seconds a.json)" -v b="$(valor uptime.seconds b.json)" 'BEGIN{d=b-a;print (d>=4&&d<=7?"OK":"FALLA"),"a="a,"b="b,"d="d}'`
- **Resultado esperado verificable:**
  - El paso 2 imprime `OK`: la diferencia `d` está entre `4` y `7` segundos (5 s de espera más el tiempo de ejecución, con truncamiento a entero) y `b` es mayor que `a`.

### PULSE-COL2-04: `loadavg.1/5/15` frente a `/proc/loadavg`

- **Tipo:** Válido
- **Escenario:** los tres promedios coinciden con los tres primeros campos de `/proc/loadavg`.
- **Datos de entrada concretos:** `--once --format json` y `/proc/loadavg`.
- **Pasos de ejecución:**
  1. `j > o.json; read a b c _ < /proc/loadavg; echo "proc=$a $b $c"; grep -o '"nombre":"loadavg[^}]*' o.json`
  2. `cerca $(valor loadavg.1 o.json) $a 0.5; cerca $(valor loadavg.5 o.json) $b 0.1; cerca $(valor loadavg.15 o.json) $c 0.1`
- **Resultado esperado verificable:**
  - El paso 1 muestra tres entradas (`loadavg.1`, `loadavg.5`, `loadavg.15`), todas con `"unidad":"carga"`.
  - El paso 2 imprime tres líneas `OK`. Las tolerancias (`0.5` para el promedio de 1 minuto y `0.1` para los otros dos) cubren el cambio entre ambas lecturas y el redondeo a 2 decimales.

### PULSE-COL2-05: redondeo a dos decimales de `loadavg.*`

- **Tipo:** Borde
- **Escenario:** cada promedio de carga tiene como máximo dos decimales significativos, aun si el valor se imprime con la representación binaria del `float`.
- **Datos de entrada concretos:** `--once --format json`.
- **Pasos de ejecución:**
  1. `j > o.json`
  2. `for k in 1 5 15; do valor loadavg.$k o.json; done | awk '{x=$1*100; d=x-int(x+0.5); if(d<0)d=-d; print $1, (d<0.01?"OK":"FALLA")}'`
- **Resultado esperado verificable:**
  - El paso 2 imprime tres líneas, cada una con el valor y `OK`. Una representación como `0.3499999940395355` se acepta como `0.35`.

### PULSE-COL2-06: seis métricas presentes y no negativas

- **Tipo:** Válido
- **Escenario:** `uptime.seconds`, `loadavg.1/5/15`, `network.rx_bytes` y `network.tx_bytes` aparecen en una misma muestra con valores numéricos mayores o iguales a `0` (sin `null`, `NaN`, `inf` ni signo negativo).
- **Datos de entrada concretos:** `--once --format json`.
- **Pasos de ejecución:**
  1. `j > o.json`
  2. `for m in uptime.seconds loadavg.1 loadavg.5 loadavg.15 network.rx_bytes network.tx_bytes; do echo "$m $(valor $m o.json)"; done | awk '{print} $2!~/^[0-9.eE+]+$/ || $2<0 {m++} END{print NR, (m?"FALLA":"OK")}'`
- **Resultado esperado verificable:**
  - El paso 2 lista las seis métricas con su valor y termina con la línea `6 OK`.

### PULSE-COL2-07: `network.rx_bytes` y `network.tx_bytes` frente a `/proc/net/dev` (sin `lo`)

- **Tipo:** Válido
- **Escenario:** los bytes reportados coinciden con la suma de todas las interfaces excepto `lo`.
- **Datos de entrada concretos:** `--once --format json` y `/proc/net/dev`.
- **Pasos de ejecución:**
  1. `j > o.json; read pr pt < <(pn); echo "proc rx=$pr tx=$pt"`
  2. `cerca $(valor network.rx_bytes o.json) $pr 1048576; cerca $(valor network.tx_bytes o.json) $pt 1048576`
  3. `grep -o '"nombre":"network\.[rt]x_bytes"[^}]*' o.json`
- **Resultado esperado verificable:**
  - El paso 2 imprime dos líneas `OK`: la diferencia con `/proc/net/dev` es menor o igual a 1 MiB (1048576 bytes), margen por el tráfico entre ambas lecturas.
  - El paso 3 muestra `network.rx_bytes` y `network.tx_bytes` con `"unidad":"bytes"` (valor tomado de `net_usage.cpp`). Si la unidad difiere, se registra el texto real en el informe.

### PULSE-COL2-08: incremento de RX y TX tras generar tráfico con `curl`

- **Tipo:** Válido
- **Escenario:** los contadores aumentan después de descargar contenido por una interfaz distinta de `lo`.
- **Datos de entrada concretos:** 20 solicitudes `curl` a `https://example.com`.
- **Pasos de ejecución:**
  1. `j > a.json`
  2. `S=$(for i in $(seq 20); do curl -s -o /dev/null -w '%{size_download}\n' https://example.com; done | awk '{s+=$1}END{print s}')`
  3. `j > b.json`
  4. `awk -v a=$(valor network.rx_bytes a.json) -v b=$(valor network.rx_bytes b.json) -v c=$(valor network.tx_bytes a.json) -v d=$(valor network.tx_bytes b.json) -v s=$S 'BEGIN{print (a!="" && b!="" && c!="" && d!="" && b-a>=s && s>0 && d-c>0 ? "OK":"FALLA"), "dRX=" (b-a), "dTX=" (d-c), "cuerpo=" s}'`
- **Resultado esperado verificable:**
  - El paso 4 imprime `OK`: el incremento de RX es mayor o igual a los bytes del cuerpo descargado (`cuerpo`, mayor que `0`) y el incremento de TX es mayor que `0`. Si falta algún valor, imprime `FALLA`.
  - Si `cuerpo=0` (sin acceso a internet), el caso se marca **Bloqueado**.

### PULSE-COL2-09: el tráfico por loopback no se suma

- **Tipo:** Borde
- **Escenario:** 500 solicitudes al propio servicio por `127.0.0.1` generan tráfico en `lo` pero no deben incrementar `network.rx_bytes`.
- **Datos de entrada concretos:** 500 solicitudes `GET /health` al puerto `18080`.
- **Pasos de ejecución:**
  1. Arranque del servicio (A).
  2. `j > a.json; L1=$(lo)`
  3. `for i in $(seq 500); do curl -s -o /dev/null $BASE/health; done`
  4. `j > b.json; L2=$(lo)`
  5. `awk -v a=$(valor network.rx_bytes a.json) -v b=$(valor network.rx_bytes b.json) -v l=$((L2-L1)) 'BEGIN{print (a!="" && b!="" && l>100000 && b-a<l ? "OK":"FALLA"), "dRX=" (b-a), "dLo=" l}'`
  6. Detención del servicio (D).
- **Resultado esperado verificable:**
  - El paso 5 imprime `OK`: el tráfico medido en `lo` (`dLo`) es mayor que `100000` bytes y el incremento de `network.rx_bytes` (`dRX`) es menor que `dLo`. Si falta algún valor, imprime `FALLA`.
  - Si `dLo` es menor o igual a `100000`, o hay otras descargas activas que invaliden la comparación, se repite con el equipo sin otro tráfico o se marca **Bloqueado**.

### PULSE-COL2-10: contadores de red no decrecientes en 5 muestreos consecutivos

- **Tipo:** Válido
- **Escenario:** entre muestras consecutivas, `network.rx_bytes` y `network.tx_bytes` nunca disminuyen.
- **Datos de entrada concretos:** 5 ejecuciones de `--once`, una por segundo.
- **Pasos de ejecución:**
  1. `for i in 1 2 3 4 5; do j > o.json; echo "$(valor network.rx_bytes o.json) $(valor network.tx_bytes o.json)"; sleep 1; done | awk '{print} NF!=2||(NR>1&&($1<pr||$2<pt)){bad=1} {pr=$1;pt=$2} END{print NR, (bad?"FALLA":"OK")}'`
- **Resultado esperado verificable:**
  - Se imprimen 5 pares `rx tx` no decrecientes y la última línea es `5 OK`. Si falta algún valor, la última línea es `5 FALLA`.

### PULSE-COL2-11: `loadavg.1` sube con carga de CPU sostenida

- **Tipo:** Borde
- **Escenario:** al saturar todos los núcleos durante 70 segundos, el promedio de 1 minuto aumenta y sigue coincidiendo con `/proc/loadavg`.
- **Datos de entrada concretos:** `nproc` procesos `yes > /dev/null` durante 70 s.
- **Pasos de ejecución:**
  1. `j > a.json`
  2. `for i in $(seq $(nproc)); do yes > /dev/null & done; sleep 70`
  3. `j > b.json; read x _ < /proc/loadavg; kill $(jobs -p)`
  4. `awk -v a=$(valor loadavg.1 a.json) -v b=$(valor loadavg.1 b.json) -v p=$x 'BEGIN{d=b-p;if(d<0)d=-d;print (b-a>=0.3&&d<=0.5?"OK":"FALLA"),"antes="a,"despues="b,"proc="p}'`
- **Resultado esperado verificable:**
  - El paso 4 imprime `OK`: `despues` supera a `antes` en al menos `0.3` y difiere de `proc` en como máximo `0.5`.
  - Si `antes` ya es mayor que `0.7 × nproc`, se repite con el equipo en reposo. Si `/proc/loadavg` permanece en `0.00` aun con carga (por ejemplo WSL1), se marca **Bloqueado**.

### PULSE-COL2-12: `/proc/uptime` ilegible o negativo

- **Tipo:** Inválido
- **Escenario:** con contenido inválido en `/proc/uptime` el colector devuelve un estado controlado (`0`) sin caerse. El archivo se sustituye solo dentro de un espacio de montaje aislado.
- **Datos de entrada concretos:** `abc`, línea vacía y `-5`.
- **Pasos de ejecución:**
  1. `for v in abc '' -5; do printf '%s\n' "$v" > f; echo "== '$v'"; falso /proc/uptime; valor uptime.seconds x.json; grep -h 'uptime_collector' x.err; done`
- **Resultado esperado verificable:**
  - Para los tres valores se imprime `exit=0` y `valor` igual a `0`.
  - Para `abc` y la línea vacía, `x.err` contiene `[uptime_collector] Fallo de lectura`.
  - Para `-5`, `x.err` contiene `[uptime_collector] Error de validacion: valor de tiempo activo fuera de rango (-5)`.
  - Si `sudo`, `unshare` o `mount` fallan (`Operation not permitted`), se marca **Bloqueado** y se anota el mensaje.

### PULSE-COL2-13: `/proc/loadavg` inválido

- **Tipo:** Inválido
- **Escenario:** con contenido inválido en `/proc/loadavg` el colector lanza un error controlado: el proceso no se cae, no aparecen métricas `loadavg.*` y los demás colectores siguen funcionando.
- **Datos de entrada concretos:** `abc`, `1.00 2.00` (incompleto) y `-1.00 0.50 0.25` (negativo).
- **Pasos de ejecución:**
  1. `for v in abc '1.00 2.00' '-1.00 0.50 0.25'; do printf '%s\n' "$v" > f; echo "== '$v'"; falso /proc/loadavg; echo "loadavg=$(grep -c 'loadavg\.' x.json) uptime=$(grep -c 'uptime.seconds' x.json)"; grep -h '/proc/loadavg' x.json x.err; done`
- **Resultado esperado verificable:**
  - Para los tres valores, `exit` es menor que `128` (el proceso no termina por señal).
  - `loadavg=0` (no hay métricas `loadavg.*`) y `uptime=1` (el colector de uptime sigue funcionando).
  - El texto del error aparece en `x.json` o `x.err`: `Formato invalido o datos incompletos en /proc/loadavg` para `abc` y `1.00 2.00`, y `Valores de carga invalidos en /proc/loadavg` para `-1.00 0.50 0.25`. Si el texto no aparece en ninguna de las dos salidas, se registra como hallazgo en el informe.

### PULSE-COL2-14: valor no numérico en `/proc/net/dev`

- **Tipo:** Inválido
- **Escenario:** una interfaz con un campo de bytes no numérico no debe producir valores de red negativos ni romper el proceso.
- **Datos de entrada concretos:** archivo con dos líneas de encabezado y la línea `  eth0: abc 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0`.
- **Pasos de ejecución:**
  1. `printf 'h1\nh2\n  eth0: abc 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n' > f`
  2. `falso /proc/PID/net/dev; nn; grep -h 'Valor invalido' x.json x.err`
- **Resultado esperado verificable:**
  - El paso 2 imprime `exit` menor que `128` y `nn` termina en `OK`: `network.rx_bytes` y `network.tx_bytes` están ausentes o son mayores o iguales a `0`. Una métrica con valor `-1` es **Falla** (valor centinela expuesto como dato).
  - Aparece el texto `Valor invalido en /proc/net/dev: eth0: abc` en `x.json` o `x.err`.
  - Si ese texto no aparece y `network.rx_bytes` muestra los bytes reales del equipo, el montaje no surtió efecto en ese sistema: se marca **Bloqueado**.

### PULSE-COL2-15: solo existe la interfaz loopback

- **Tipo:** Borde
- **Escenario:** sin interfaces distintas de `lo` no hay tráfico que sumar; el colector no debe exponer valores negativos. Se simula con un espacio de red aislado que solo tiene `lo`.
- **Datos de entrada concretos:** `sudo unshare -n` (espacio de red nuevo, solo con `lo`).
- **Pasos de ejecución:**
  1. `sudo unshare -n sh -c 'awk "NR>2{print \$1}" /proc/net/dev'`
  2. `rm -f x.json x.err; sudo unshare -n "$BIN" --once --format json > x.json 2> x.err; echo "exit=$?"`
  3. `nn; grep -h 'network_io\|net_usage' x.json x.err`
- **Resultado esperado verificable:**
  - El paso 1 lista únicamente `lo:`.
  - El paso 2 imprime `exit` menor que `128`.
  - El paso 3 termina en `OK` y muestra `network.rx_bytes` y `network.tx_bytes` con valor `0`. Si alguno está ausente (`[]`) o es distinto de `0`, es **Falla** aunque `nn` imprima `OK`. Un valor `-1` es **Falla**; en ese caso `x.json` o `x.err` mostrará `No se encontraron interfaces de red validas en /proc/net/dev`.

## Plantilla de registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-COL2-01 | | | | |
| PULSE-COL2-02 | | | | |
| PULSE-COL2-03 | | | | |
| PULSE-COL2-04 | | | | |
| PULSE-COL2-05 | | | | |
| PULSE-COL2-06 | | | | |
| PULSE-COL2-07 | | | | |
| PULSE-COL2-08 | | | | |
| PULSE-COL2-09 | | | | |
| PULSE-COL2-10 | | | | |
| PULSE-COL2-11 | | | | |
| PULSE-COL2-12 | | | | |
| PULSE-COL2-13 | | | | |
| PULSE-COL2-14 | | | | |
| PULSE-COL2-15 | | | | |
