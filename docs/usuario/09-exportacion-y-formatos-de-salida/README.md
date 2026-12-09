# Capítulo 9. Exportación y formatos de salida (JSON, CSV y Prometheus)

## Propósito y qué aprenderás en este capítulo

ChuspaPulse puede entregar la misma lectura en cuatro formatos: texto, JSON, CSV y Prometheus. Este capítulo es un recetario: te muestra cuándo conviene cada uno y cómo usarlos con herramientas comunes. Aprenderás a filtrar JSON con `jq`, a guardar lecturas en un archivo `.csv` y abrirlo en una hoja de cálculo, y a comprobar rápidamente que la salida Prometheus es correcta.

**Requisitos previos:**

- Haber compilado ChuspaPulse (el programa queda en `./build/bin/chuspapulse`) y conocer el modo `--once`. Si no, lee primero el [Capítulo 2](../02-primeros-pasos-y-modo-once/README.md).
- Para las recetas con JSON, tener instalado `jq`. En Ubuntu se instala con:

  ```bash
  sudo apt install -y jq
  ```

- Los comandos y resultados de este capítulo se probaron en Linux (Ubuntu). Los valores que verás en tu equipo serán distintos a los de los ejemplos.

> **Importante:** en todos los comandos se agrega `2>/dev/null`. ChuspaPulse escribe sus avisos (`[INFO]` y `[WARN]`) por la salida de errores, y esta opción los descarta para que solo llegue el resultado a `jq`, al archivo o a la pantalla.

## Explicación detallada paso a paso

### 1. Qué formato elegir

| Formato | Comando | Cuándo usarlo |
| :--- | :--- | :--- |
| Texto | `--format text` | Leer rápido en pantalla. Solo muestra CPU, RAM, disco y red. |
| JSON | `--format json` | Procesar con `jq` o con otros programas. Trae las 15 métricas con su unidad. |
| CSV | `--format csv` | Guardar lecturas en un archivo y abrirlas en una hoja de cálculo. Trae 8 columnas. |
| Prometheus | `--format prometheus` | Alimentar a Prometheus o revisar los valores con `grep`. Trae las 15 métricas. |

Si no escribes `--format`, la salida es JSON.

### 2. Recetas con `jq` sobre JSON

La salida JSON es un objeto con una lista `metricas`. Cada elemento tiene `nombre`, `valor`, `unidad` y `timestamp`. Todas las recetas siguen el mismo patrón: ejecutar ChuspaPulse, descartar los avisos y pasar el resultado a `jq`.

**Receta 1: ver solo las métricas de disco.**

```bash
./build/bin/chuspapulse --once --format json 2>/dev/null | jq -c '.metricas[] | select(.nombre | startswith("disk")) | {nombre, valor}'
```

Resultado:

```text
{"nombre":"disk.total","valor":270553174016.0}
{"nombre":"disk.used","valor":239789305856.0}
{"nombre":"disk.free","valor":30763868160.0}
```

**Receta 2: sacar un solo valor.** Aquí, el total de procesos:

```bash
./build/bin/chuspapulse --once --format json 2>/dev/null | jq '.metricas[] | select(.nombre=="procesos.total") | .valor'
```

Resultado: `112.0`

**Receta 3: calcular el porcentaje de disco usado.**

```bash
./build/bin/chuspapulse --once --format json 2>/dev/null | jq -r '(.metricas | map({(.nombre): .valor}) | add) as $m | "Disco usado: \(($m["disk.used"] / $m["disk.total"] * 100) | floor)%"'
```

Resultado: `Disco usado: 88%`

![Terminal con dos comandos de ChuspaPulse filtrados con jq: las tres métricas de disco y una línea con el porcentaje de disco usado](./captura-01-jq-filtrado.png)

**Qué ves en la captura:** los comandos de las recetas 1 y 3 y, debajo de cada uno, su resultado. La receta 1 imprime tres líneas, una por métrica de disco, con su nombre y su valor en bytes. La receta 3 imprime una sola línea con el porcentaje de disco usado, redondeado hacia abajo.

**Receta 4: listar solo los nombres de las métricas.**

```bash
./build/bin/chuspapulse --once --format json 2>/dev/null | jq -r '.metricas[].nombre'
```

Imprime los 15 nombres, uno por línea.

**Receta 5: una tabla con nombre, valor y unidad separados por tabulador.**

```bash
./build/bin/chuspapulse --once --format json 2>/dev/null | jq -r '.metricas[] | [.nombre, .valor, .unidad] | @tsv'
```

Primeras líneas del resultado:

```text
cpu.usage	0.0	porcentaje
cpu.cores	2.0	cantidad
memory.used	481697792.0	bytes
disk.total	270553174016.0	bytes
```

**Receta 6: convertir el JSON a un CSV con una fila por métrica.**

```bash
./build/bin/chuspapulse --once --format json 2>/dev/null | jq -r '["nombre","valor","unidad"], (.metricas[] | [.nombre,.valor,.unidad]) | @csv'
```

Primeras líneas del resultado:

```text
"nombre","valor","unidad"
"cpu.usage",0.0,"porcentaje"
"cpu.cores",2.0,"cantidad"
"memory.used",482570240.0,"bytes"
```

Este CSV es distinto del que produce `--format csv` (ver el paso siguiente): aquí hay una fila por métrica y todas las métricas, mientras que `--format csv` produce una sola fila con 8 columnas.

### 3. Guardar lecturas en un archivo `.csv`

El formato CSV tiene siempre estas 8 columnas:

```text
timestamp,cpu_pct,ram_used_mb,ram_total_mb,disk_used_gb,disk_total_gb,net_rx_kb,net_tx_kb
```

| Columna | Qué es |
| :--- | :--- |
| `timestamp` | Momento de la lectura (segundos desde 1970, hora UTC) |
| `cpu_pct` | Uso de CPU en porcentaje (con `--once` casi siempre `0.00`) |
| `ram_used_mb` | Memoria usada, en megabytes |
| `ram_total_mb` | Memoria total, en megabytes. **En esta versión siempre es `0.00`.** |
| `disk_used_gb` | Espacio de disco usado, en gigabytes |
| `disk_total_gb` | Capacidad del disco, en gigabytes |
| `net_rx_kb`, `net_tx_kb` | Datos recibidos y enviados desde el arranque, en kilobytes |

Cada ejecución con `--once` imprime la cabecera y una fila. Para juntar varias lecturas en un mismo archivo:

1. Guarda la primera lectura, con la cabecera:

   ```bash
   ./build/bin/chuspapulse --once --format csv 2>/dev/null > lecturas.csv
   ```

2. Agrega las siguientes **sin repetir la cabecera** (`tail -n +2` salta la primera línea):

   ```bash
   ./build/bin/chuspapulse --once --format csv 2>/dev/null | tail -n +2 >> lecturas.csv
   ```

   Repite este comando cada vez que quieras otra lectura.

3. Mira el archivo:

   ```bash
   cat lecturas.csv
   ```

![Terminal mostrando el contenido de lecturas.csv: una fila de cabecera con 8 columnas y tres filas de lecturas](./captura-02-csv-visualizado.png)

**Qué ves en la captura:** el comando `cat lecturas.csv` y su resultado: primero la cabecera con los nombres de las 8 columnas y, debajo, tres filas con los valores de cada lectura. Cada fila empieza con el `timestamp`; las filas se distinguen porque ese número aumenta con el tiempo.

#### Abrir el CSV en una hoja de cálculo

Si usas WSL (Ubuntu dentro de Windows), copia el archivo a una carpeta de Windows para abrirlo con Excel u otra hoja de cálculo. Cambia `TU_USUARIO` por el nombre de tu usuario de Windows:

```bash
cp lecturas.csv /mnt/c/Users/TU_USUARIO/Downloads/lecturas.csv
```

Después abre `lecturas.csv` desde la carpeta Descargas de Windows. En un equipo Linux con entorno gráfico, ábrelo directamente con tu hoja de cálculo.

> **Nota:** el archivo usa **coma** para separar columnas y **punto** para los decimales. Según la configuración regional de tu hoja de cálculo (por ejemplo, en español donde el separador decimal suele ser la coma), puede que todo aparezca en una sola columna o que los números se lean mal. Si ocurre, usa la opción de importar datos de texto o CSV de tu programa y elige "coma" como separador de columnas y "punto" como separador decimal.

### 4. Comprobar rápido la salida Prometheus

El formato Prometheus escribe, para cada métrica, tres líneas: `# HELP` (descripción), `# TYPE` (siempre `gauge`) y el nombre con su valor. Los nombres empiezan con `chuspapulse_` y los puntos se cambian por guiones bajos (`disk.free` pasa a `chuspapulse_disk_free`).

**Comprobación 1: ver el comienzo de la salida.**

```bash
./build/bin/chuspapulse --once --format prometheus 2>/dev/null | head -12
```

**Comprobación 2: contar las métricas.** Cada métrica tiene una línea `# TYPE`, así que contarlas da el número de métricas:

```bash
./build/bin/chuspapulse --once --format prometheus 2>/dev/null | grep -c '^# TYPE'
```

Debe imprimir `15`.

![Terminal con las primeras líneas de la salida Prometheus de ChuspaPulse y debajo el número 15, resultado de contar las líneas TYPE](./captura-03-prometheus-formateada.png)

**Qué ves en la captura:** primero, las 12 primeras líneas de la salida: tres bloques de métricas (`chuspapulse_cpu_usage`, `chuspapulse_cpu_cores` y `chuspapulse_memory_used`), cada uno con su línea `# HELP`, su línea `# TYPE ... gauge` y una línea con el nombre y el valor, separados por una línea en blanco. Después, el resultado del segundo comando: el número `15`, que es la cantidad de métricas.

**Comprobación 3: buscar un valor concreto.**

```bash
./build/bin/chuspapulse --once --format prometheus 2>/dev/null | grep -E '^chuspapulse_disk_(used|total) '
```

Resultado:

```text
chuspapulse_disk_total 270553174016
chuspapulse_disk_used 239789309952
```

**Comprobación 4: verificar que no hay líneas mal formadas.** Cada línea de datos debe tener exactamente un nombre y un número:

```bash
./build/bin/chuspapulse --once --format prometheus 2>/dev/null | grep -v '^#' | grep -v '^$' | awk 'NF!=2 || $2 !~ /^-?[0-9.eE+]+$/ {bad++} END{print (bad?bad:0) " lineas con problema"}'
```

Resultado esperado: `0 lineas con problema`.

#### Prometheus mientras el agente corre

Cuando ChuspaPulse corre en modo continuo (sin `--once`), la misma información en formato Prometheus se ofrece por la dirección `http://localhost:8080/metrics/prometheus`:

```bash
curl -s http://localhost:8080/metrics/prometheus
```

Cómo conectar esa dirección a Prometheus y a Grafana se explica en el [Capítulo 10](../10-integracion-con-prometheus-y-grafana/README.md).

## Ejemplos completos

### Ejemplo 1: ¿cuánto disco estoy usando?

**Entrada:** un equipo con ChuspaPulse compilado y `jq` instalado. Quieres saber el porcentaje de disco usado sin leer todo el JSON.

1. Entra a la carpeta del proyecto:

   ```bash
   cd ChuspaPulse
   ```

2. Ejecuta la lectura y calcula el porcentaje:

   ```bash
   ./build/bin/chuspapulse --once --format json 2>/dev/null | jq -r '(.metricas | map({(.nombre): .valor}) | add) as $m | "Disco usado: \(($m["disk.used"] / $m["disk.total"] * 100) | floor)%"'
   ```

3. Lee el resultado.

**Resultado obtenido:**

```text
Disco usado: 88%
```

### Ejemplo 2: tres lecturas en un CSV

**Entrada:** quieres tres lecturas con un segundo de diferencia para abrirlas en una hoja de cálculo.

1. Guarda la primera lectura:

   ```bash
   ./build/bin/chuspapulse --once --format csv 2>/dev/null > lecturas.csv
   ```

2. Agrega dos lecturas más, esperando un segundo entre cada una:

   ```bash
   for i in 1 2; do sleep 1; ./build/bin/chuspapulse --once --format csv 2>/dev/null | tail -n +2 >> lecturas.csv; done
   ```

3. Comprueba el archivo:

   ```bash
   cat lecturas.csv
   wc -l < lecturas.csv
   ```

**Resultado obtenido:**

```text
timestamp,cpu_pct,ram_used_mb,ram_total_mb,disk_used_gb,disk_total_gb,net_rx_kb,net_tx_kb
1796362827,0.00,460.21,0.00,223.32,251.97,355.20,780.83
1796362828,0.00,460.16,0.00,223.32,251.97,355.66,781.29
1796362829,0.00,460.15,0.00,223.32,251.97,356.12,798.90
4
```

El `4` es el número de líneas: la cabecera y tres lecturas. Fíjate en que `net_rx_kb` y `net_tx_kb` aumentan de una fila a otra, porque son contadores acumulados desde el arranque del equipo.

### Ejemplo 3: comprobar la salida Prometheus antes de usarla

**Entrada:** quieres asegurarte de que la salida Prometheus está completa y bien formada.

1. Cuenta las métricas:

   ```bash
   ./build/bin/chuspapulse --once --format prometheus 2>/dev/null | grep -c '^# TYPE'
   ```

2. Busca líneas mal formadas:

   ```bash
   ./build/bin/chuspapulse --once --format prometheus 2>/dev/null | grep -v '^#' | grep -v '^$' | awk 'NF!=2 || $2 !~ /^-?[0-9.eE+]+$/ {bad++} END{print (bad?bad:0) " lineas con problema"}'
   ```

**Resultado obtenido:**

```text
15
0 lineas con problema
```

Hay 15 métricas y ninguna línea mal formada.

## Errores frecuentes y consejos prácticos

| Problema | Causa | Cómo resolverlo |
| :--- | :--- | :--- |
| `jq: command not found` | `jq` no está instalado | Instálalo con `sudo apt install -y jq`. |
| `jq: parse error: Invalid numeric literal at line 1, column 12` | Los avisos `[INFO]` y `[WARN]` se mezclaron con el JSON (por ejemplo, al escribir `2>&1`) | Usa `2>/dev/null`, no `2>&1`, para descartar los avisos. |
| El CSV tiene la cabecera repetida varias veces | Se agregaron lecturas con `>>` sin quitar la primera línea | Agrega las lecturas con `tail -n +2 >> lecturas.csv`. |
| La hoja de cálculo muestra todo en una sola columna o los números mal | El separador de columnas o decimales no coincide con la configuración regional | Importa el archivo como datos de texto/CSV y elige coma como separador de columnas y punto como decimal. |
| `ram_total_mb` siempre vale `0.00` | Limitación conocida del formato CSV en esta versión | Usa `memory.used` en JSON o Prometheus. No indica un fallo de tu equipo. |
| Los valores del CSV no coinciden con los del JSON | El CSV convierte unidades: megabytes, gigabytes y kilobytes, en vez de bytes | Compara con las unidades correctas: por ejemplo, `disk_used_gb` es el valor en bytes dividido entre 1024 tres veces. |
| `Error: formato no soportado: JSON` | Los nombres de formato deben ir en minúsculas | Usa `json`, `csv`, `prometheus` o `text`. |
| El formato texto no muestra una métrica que buscas | El texto solo muestra CPU, RAM, disco y red | Usa `--format json` o `--format prometheus`, que traen las 15 métricas. |

**Consejos:**

- Usa JSON cuando necesites todos los datos y los vayas a procesar con otro programa.
- Usa CSV cuando solo necesites unas pocas columnas para una hoja de cálculo.
- Agrega siempre `2>/dev/null` en scripts y recetas.
- Para ver todas las opciones: `./build/bin/chuspapulse --help`.

## Navegación del manual

- [Índice del manual](../README.md)
- Capítulo anterior: [8. Configuración y monitoreo de alertas](../08-configuracion-y-monitoreo-de-alertas/README.md)
- Capítulo siguiente: [10. Integración con Prometheus y Grafana](../10-integracion-con-prometheus-y-grafana/README.md)
