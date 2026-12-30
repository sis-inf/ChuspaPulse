# Capítulo 2. Primeros pasos y modo de captura única (`--once`)

## Propósito y qué aprenderás en este capítulo

El modo `--once` es tu primer contacto con ChuspaPulse: el programa hace **una sola lectura** de las métricas de tu equipo, la imprime en pantalla y termina. En este capítulo aprenderás a ejecutarlo, a leer cada línea que imprime, a cambiar entre los formatos texto, JSON, CSV y Prometheus, y a usarlo en scripts rápidos de diagnóstico.

**Requisitos previos:**

- Haber compilado ChuspaPulse siguiendo el [Capítulo 1](../01-instalacion-linux-windows-docker/README.md). En este capítulo se asume que el programa está en `./build/bin/chuspapulse`.
- Saber abrir una terminal y moverte a la carpeta del proyecto con `cd`.
- Los comandos y resultados de este capítulo se probaron en Linux (Ubuntu). Los valores que verás en tu equipo serán distintos a los de los ejemplos.

## Explicación detallada paso a paso

### 1. Ejecutar la primera lectura

Desde la carpeta del proyecto, ejecuta:

```bash
./build/bin/chuspapulse --once
```

El programa lee las métricas una vez, las imprime y termina. Si no indicas `--format`, la salida es JSON en una sola línea. Para ver un formato más cómodo de leer, pide texto:

```bash
./build/bin/chuspapulse --once --format text
```

![Salida de chuspapulse --once --format text en la terminal: una línea con la fecha y cuatro líneas con CPU, RAM, Disco y Red](./captura-01-once-texto.png)

**Qué ves en la captura:** mensajes del registro del programa que empiezan con `[INFO]` o `[WARN]` y la fecha y hora (al principio y una última línea al final); son avisos del propio programa (ver el paso 5). En medio está el resultado, en cinco líneas:

1. La fecha y hora de la lectura en formato internacional UTC, por ejemplo `2026-12-03T18:34:46Z`.
2. `CPU`: porcentaje de uso del procesador.
3. `RAM`: memoria usada y total.
4. `Disco`: espacio usado y total.
5. `Red`: datos recibidos y enviados.

### 2. Cómo leer cada línea del formato texto

Ejemplo de una ejecución real:

```text
2026-12-03T18:34:46Z
  CPU       : 0.0     %
  RAM       : 544.7 MB/0.0 B
  Disco     : 222.9 GB/252.0 GB
  Red       : 394.5 MB/1.3 MB
```

| Línea | Qué significa |
| :--- | :--- |
| `CPU` | Porcentaje de uso del procesador. **Con `--once` casi siempre vale `0.0`**: para calcular el uso de CPU hace falta comparar dos lecturas y `--once` solo hace una. Es normal. |
| `RAM` | Memoria usada, seguida de la memoria total. **En esta versión el total aparece como `0.0 B`**; es una limitación conocida del formato, no un error de tu equipo. |
| `Disco` | Espacio usado y capacidad total del disco. |
| `Red` | Datos recibidos y enviados, **acumulados desde que arrancó el equipo** (suma de todas las interfaces, sin contar la interfaz local `lo`). No es una velocidad. |

El formato texto muestra solo estos cuatro grupos. Si necesitas más datos (núcleos de CPU, procesos, carga, tiempo encendido), usa JSON o Prometheus.

### 3. Cambiar de formato con `--format`

Con `--once` puedes elegir cuatro formatos. Los nombres deben escribirse **en minúsculas**:

| Comando | Formato | Para qué sirve |
| :--- | :--- | :--- |
| `./build/bin/chuspapulse --once --format text` | Texto | Leer rápido en pantalla (cuatro grupos) |
| `./build/bin/chuspapulse --once --format json` | JSON | Procesar con otros programas; trae las 15 métricas |
| `./build/bin/chuspapulse --once --format csv` | CSV | Guardar en un archivo y abrir en una hoja de cálculo |
| `./build/bin/chuspapulse --once --format prometheus` | Prometheus | Formato que entiende Prometheus (una métrica por línea) |

Si no escribes `--format`, la salida es JSON.

#### Formato JSON

```bash
./build/bin/chuspapulse --once --format json
```

![Salida de chuspapulse --once --format json: un único objeto JSON con la lista metricas y el timestamp](./captura-02-once-json.png)

**Qué ves en la captura:** una sola línea larga con un objeto JSON. Contiene la lista `metricas` y, al final, el `timestamp` de la lectura (segundos desde 1970, hora UTC). Cada métrica tiene cuatro campos: `nombre`, `timestamp`, `unidad` y `valor`. Las 15 métricas que verás son:

| Nombre | Unidad | Qué es |
| :--- | :--- | :--- |
| `cpu.usage` | porcentaje | Uso del procesador (con `--once` suele ser `0.0`) |
| `cpu.cores` | cantidad | Número de núcleos |
| `memory.used` | bytes | Memoria RAM usada |
| `disk.total`, `disk.used`, `disk.free` | bytes | Capacidad, espacio usado y espacio libre del disco |
| `net.rx`, `net.tx` | bytes | Datos recibidos y enviados desde el arranque |
| `procesos.running`, `procesos.blocked`, `procesos.total` | cantidad | Procesos en ejecución, bloqueados y totales |
| `loadavg.1`, `loadavg.5`, `loadavg.15` | carga | Carga promedio del último minuto, 5 y 15 minutos |
| `uptime.seconds` | segundos | Segundos que lleva encendido el equipo |

Algunos números de carga pueden mostrar muchos decimales (por ejemplo `3.4700000286102295`); es solo la forma en que se escribe el número.

#### Formato CSV

```bash
./build/bin/chuspapulse --once --format csv
```

Imprime dos líneas: los nombres de las columnas y una fila de valores.

```text
timestamp,cpu_pct,ram_used_mb,ram_total_mb,disk_used_gb,disk_total_gb,net_rx_kb,net_tx_kb
1796322886,0.00,544.91,0.00,222.87,251.97,403945.50,1367.97
```

Aquí `ram_total_mb` también aparece como `0.00` en esta versión, y las columnas de red están en kilobytes acumulados.

#### Formato Prometheus

```bash
./build/bin/chuspapulse --once --format prometheus
```

![Salida de chuspapulse --once --format prometheus: líneas HELP y TYPE seguidas del nombre y valor de cada métrica](./captura-03-once-prometheus.png)

**Qué ves en la captura:** para cada métrica hay tres líneas: `# HELP` (descripción), `# TYPE` (siempre `gauge`, un valor que sube y baja) y el nombre con su valor, por ejemplo `chuspapulse_disk_free 31248736256`. El nombre es `chuspapulse_` seguido del nombre de la métrica con los puntos cambiados por guiones bajos: `disk.free` se convierte en `chuspapulse_disk_free`.

### 4. Usar `--once` en scripts rápidos de diagnóstico

ChuspaPulse separa lo que **imprime como resultado** de lo que **imprime como aviso**:

- El resultado (texto, JSON, CSV o Prometheus) sale por la salida normal.
- Los mensajes `[INFO]` y `[WARN]` salen por la salida de errores.

Por eso, en un script puedes descartar los avisos con `2>/dev/null` y quedarte solo con los datos:

```bash
./build/bin/chuspapulse --once --format prometheus 2>/dev/null
```

Además, el programa termina con código `0` si todo salió bien y con código `1` si hubo un error de uso (por ejemplo, un formato inválido). Los scripts pueden revisarlo con `$?`.

### 5. Los avisos `[INFO]` y `[WARN]`

Al ejecutar `--once` verás en pantalla líneas como estas:

```text
[2026-12-03 14:34:46] [INFO] chuspapulse v0.1.0 iniciando
[2026-12-03 14:34:46] [INFO] Modo once: ejecutando coleccion unica...
[bateria_collector] Fuente de bateria no disponible en '/sys/class/power_supply/BAT0'.
[2026-12-03 14:34:46] [WARN] temp_collector: No se pudo abrir el archivo de temperatura [/sys/class/thermal/thermal_zone0/temp]
[2026-12-03 14:34:46] [INFO] Modo once: completado. Saliendo con codigo 0.
```

Los `[WARN]` de batería y temperatura son normales en equipos sin esos sensores (máquinas virtuales, contenedores, WSL, equipos de escritorio): el programa avisa, omite esas métricas y continúa. La última línea confirma que la lectura terminó bien.

## Ejemplos completos

### Ejemplo 1: una primera lectura en texto

**Entrada:** un equipo Linux con ChuspaPulse compilado en `./build/bin/chuspapulse`.

1. Abre una terminal y entra a la carpeta del proyecto:

   ```bash
   cd ChuspaPulse
   ```

2. Pide una lectura en texto, ocultando los avisos:

   ```bash
   ./build/bin/chuspapulse --once --format text 2>/dev/null
   ```

3. Lee el resultado y revisa que el programa terminó bien:

   ```bash
   echo $?
   ```

**Resultado obtenido** (tus valores serán distintos):

```text
2026-12-03T18:34:46Z
  CPU       : 0.0     %
  RAM       : 544.7 MB/0.0 B
  Disco     : 222.9 GB/252.0 GB
  Red       : 394.5 MB/1.3 MB
0
```

El `0` final es el código de salida: la lectura fue correcta. Aquí el disco usa unos 223 GB de 252 GB.

### Ejemplo 2: un diagnóstico rápido del disco en un script

**Entrada:** quieres que un script avise si el disco está al 90 % o más.

1. Crea el archivo `revisar-disco.sh` en la carpeta del proyecto con este contenido:

   ```bash
   #!/bin/bash
   uso=$(./build/bin/chuspapulse --once --format prometheus 2>/dev/null | awk '$1=="chuspapulse_disk_used"{u=$2} $1=="chuspapulse_disk_total"{t=$2} END{printf "%d", u*100/t}')
   if [ "$uso" -ge 90 ]; then
     echo "ALERTA: disco al ${uso}%"
     exit 1
   else
     echo "OK: disco al ${uso}%"
   fi
   ```

2. Ejecútalo:

   ```bash
   bash revisar-disco.sh
   ```

3. Revisa el código de salida:

   ```bash
   echo $?
   ```

**Resultado obtenido** (con un disco usado al 88 %):

```text
OK: disco al 88%
0
```

Si el disco estuviera al 90 % o más, imprimiría `ALERTA: disco al 90%` (o el porcentaje que corresponda) y el código de salida sería `1`.

### Ejemplo 3: guardar lecturas en un archivo CSV

**Entrada:** quieres guardar varias lecturas para abrirlas en una hoja de cálculo.

1. Guarda la primera lectura, con los nombres de las columnas:

   ```bash
   ./build/bin/chuspapulse --once --format csv 2>/dev/null > lecturas.csv
   ```

2. Más tarde, agrega otra lectura **sin repetir** la línea de nombres (`tail -n +2` salta la primera línea):

   ```bash
   ./build/bin/chuspapulse --once --format csv 2>/dev/null | tail -n +2 >> lecturas.csv
   ```

3. Comprueba el archivo:

   ```bash
   cat lecturas.csv
   ```

**Resultado obtenido** (tendrá tres líneas: nombres de columnas y dos lecturas):

```text
timestamp,cpu_pct,ram_used_mb,ram_total_mb,disk_used_gb,disk_total_gb,net_rx_kb,net_tx_kb
1796341028,0.00,450.21,0.00,222.87,251.97,364.02,554.94
1796341030,0.00,451.17,0.00,222.87,251.97,364.02,554.94
```

## Errores frecuentes y consejos prácticos

| Problema | Causa | Cómo resolverlo |
| :--- | :--- | :--- |
| `Error: formato no soportado: xml` (o `JSON`) y el programa termina | El formato no existe, o está escrito en mayúsculas | Usa uno de estos: `json`, `csv`, `prometheus`, `text`, siempre en minúsculas. |
| `Error: falta valor para --format` | Escribiste `--format` sin indicar el formato | Agrega el formato: `--format json`. |
| `Error: argumento desconocido -> --bogus` | Una opción mal escrita | Revisa la ortografía; usa `./build/bin/chuspapulse --help` para ver las opciones válidas. |
| `cpu.usage` o `CPU` siempre vale `0.0` | `--once` hace una sola lectura y el uso de CPU necesita dos | Es normal. Para ver el uso real, ejecuta el modo continuo (sin `--once`). |
| La RAM total aparece como `0.0 B` (texto) o `0.00` (CSV) | Limitación conocida de estos dos formatos en esta versión | Usa `memory.used` en JSON o Prometheus. No indica un fallo de tu equipo. |
| Aparecen líneas `[WARN]` de batería o temperatura | El equipo no tiene esos sensores | Es solo un aviso. Para ocultarlo, agrega `2>/dev/null` al final del comando. |
| `No such file or directory` al ejecutar `./build/bin/chuspapulse` | Estás en otra carpeta, o el programa no está compilado | Entra a la carpeta del proyecto con `cd` y revisa el [Capítulo 1](../01-instalacion-linux-windows-docker/README.md). |

**Consejos:**

- Usa `--format text` para leer rápido en pantalla y `--format json` o `--format prometheus` para scripts.
- En scripts, añade siempre `2>/dev/null` para que los avisos no se mezclen con los datos.
- Para ver todas las opciones disponibles: `./build/bin/chuspapulse --help`. La versión instalada se consulta con `./build/bin/chuspapulse --version`.

## Navegación del manual

- [Índice del manual](../README.md)
- Capítulo anterior: [1. Instalación en Linux, Windows y Docker](../01-instalacion-linux-windows-docker/README.md)
- Capítulo siguiente: [3. Guía completa de opciones CLI](../03-guia-completa-de-opciones-cli/README.md)
