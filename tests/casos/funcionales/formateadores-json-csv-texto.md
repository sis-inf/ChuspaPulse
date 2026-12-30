# Plan de pruebas manuales: formateadores JSON, CSV y texto plano

## 1. Objetivo y alcance

**Objetivo:** validar manualmente la salida de `chuspapulse --once` en los formatos `json`, `csv` y `text`: sintaxis, columnas, timestamps, unidades, comportamiento con métricas ausentes (snapshot parcial o vacío) y errores de uso.

**Cubre:**
- `src/formatters/formatter_json.cpp`, `src/formatters/formatter_csv.cpp` y `src/formatters/formatter_text.cpp`.
- Comando `./build/chuspapulse --once --format <json|csv|text>`, con y sin `--metrics`.
- Validación del flag `--format` en `src/cli/arg_parser.cpp` (valor inválido o ausente).
- Consistencia de timestamps y unidades entre los 3 formatos.
- Comportamiento con snapshot parcial y con historial vacío (`formatearHistorial`).

**Comportamiento vigente en `dev` en el que se basan los casos:**
- JSON: `{"timestamp":<epoch>,"metricas":[{"nombre","valor","unidad","timestamp"}]}`; los valores van crudos (bytes, porcentaje, etc.).
- CSV: cabecera `timestamp,cpu_pct,ram_used_mb,ram_total_mb,disk_used_gb,disk_total_gb,net_rx_kb,net_tx_kb` (8 columnas), valores con 2 decimales y punto decimal, cabecera emitida una sola vez. Las columnas sin métrica valen `0.00`.
- Texto: primera línea con la fecha en ISO 8601 UTC (`YYYY-MM-DDTHH:MM:SSZ`) y luego 4 líneas fijas: `CPU`, `RAM`, `Disco`, `Red`. RAM, Disco y Red se muestran en unidades legibles con formato `usado/total` (o `rx/tx`). Ancho menor a 80 columnas.
- Con `--once` se añade un salto de línea final si la salida no lo trae.

**Fuera de alcance:**
- Formato `prometheus` (tiene su propio plan: `formateador-prometheus.md`).
- Endpoints HTTP, sistema de alertas, modo daemon y almacenamiento en SQLite.
- Rendimiento, macOS y pruebas automatizadas (ctest), salvo su revisión en PULSE-FMT1-10.

## 2. Entorno y precondiciones

- Linux (Ubuntu/Debian o WSL) o contenedor construido con el `Dockerfile` del repositorio.
- Rama `dev` actualizada y binario `chuspapulse` compilado con CMake: `cmake -S . -B build && cmake --build build`. Ruta usada en este plan: `./build/chuspapulse` (si el binario queda en otra ruta, sustituirla y anotarlo en el informe).
- Herramientas instaladas: `curl`, `sqlite3`, `jq`, `python3`, `awk`, `date` (GNU).
- Registrar en el informe: sistema operativo, `cmake --version`, `jq --version`, `python3 --version`, `sqlite3 --version`, `curl --version` y `git rev-parse HEAD`.
- Crear una carpeta de trabajo para las salidas: `mkdir -p /tmp/fmt1`.

## 3. Casos de prueba

### PULSE-FMT1-01
- **Tipo:** Válido
- **Escenario:** La salida JSON de `--once` es sintácticamente válida.
- **Datos de entrada:** `./build/chuspapulse --once --format json`
- **Pasos de ejecución:**
  1. Ejecutar `./build/chuspapulse --once --format json > /tmp/fmt1/out.json`.
  2. Ejecutar `jq . /tmp/fmt1/out.json; echo "jq=$?"`.
  3. Ejecutar `python3 -m json.tool /tmp/fmt1/out.json > /dev/null; echo "json.tool=$?"`.
- **Resultado esperado:** `jq=0` y `json.tool=0`, sin mensajes de error de parseo.

### PULSE-FMT1-02
- **Tipo:** Válido
- **Escenario:** El JSON tiene la estructura y los tipos de campo esperados.
- **Datos de entrada:** `/tmp/fmt1/out.json` del caso 01.
- **Pasos de ejecución:**
  1. Ejecutar `jq -e '(.timestamp|type=="number") and (.metricas|type=="array") and (.metricas|length>0)' /tmp/fmt1/out.json; echo $?`.
  2. Ejecutar `jq -e 'all(.metricas[]; has("nombre") and has("valor") and has("unidad") and has("timestamp"))' /tmp/fmt1/out.json; echo $?`.
  3. Ejecutar `jq -r '.metricas[].nombre' /tmp/fmt1/out.json` y anotar los nombres (por ejemplo `cpu.usage`, `memory.used`, `memory.total`, `disk.used`, `disk.total`).
- **Resultado esperado:** Ambos comandos devuelven `0`; `timestamp` es un número entero (epoch en segundos) y cada métrica tiene `nombre`, `valor`, `unidad` y `timestamp`.

### PULSE-FMT1-03
- **Tipo:** Válido
- **Escenario:** El CSV tiene la cabecera exacta y una fila de datos.
- **Datos de entrada:** `./build/chuspapulse --once --format csv`
- **Pasos de ejecución:**
  1. Ejecutar `./build/chuspapulse --once --format csv > /tmp/fmt1/out.csv`.
  2. Ejecutar `head -n 1 /tmp/fmt1/out.csv`.
  3. Ejecutar `wc -l < /tmp/fmt1/out.csv`.
- **Resultado esperado:** La línea 1 es exactamente `timestamp,cpu_pct,ram_used_mb,ram_total_mb,disk_used_gb,disk_total_gb,net_rx_kb,net_tx_kb` y el archivo tiene 2 líneas (cabecera + 1 fila; la cabecera aparece una sola vez).

### PULSE-FMT1-04
- **Tipo:** Válido
- **Escenario:** La fila de datos del CSV tiene 8 columnas numéricas con 2 decimales.
- **Datos de entrada:** `/tmp/fmt1/out.csv` del caso 03.
- **Pasos de ejecución:**
  1. Ejecutar `awk -F',' '{print NR": "NF" columnas"}' /tmp/fmt1/out.csv`.
  2. Ejecutar `sed -n '2p' /tmp/fmt1/out.csv`.
  3. Ejecutar `sed -n '2p' /tmp/fmt1/out.csv | grep -E '^[0-9]+(,[0-9]+\.[0-9]{2}){7}$'; echo $?`.
- **Resultado esperado:** Las líneas 1 y 2 muestran `8 columnas`; la fila cumple el patrón (timestamp entero y 7 valores con exactamente 2 decimales y punto decimal) y `grep` devuelve `0`.

### PULSE-FMT1-05
- **Tipo:** Válido
- **Escenario:** La salida en texto plano es legible y estable.
- **Datos de entrada:** `./build/chuspapulse --once --format text`
- **Pasos de ejecución:**
  1. Ejecutar `./build/chuspapulse --once --format text | tee /tmp/fmt1/out.txt`.
  2. Ejecutar `wc -l < /tmp/fmt1/out.txt`.
  3. Ejecutar `awk 'length>=80{print "LARGA: "NR}' /tmp/fmt1/out.txt`.
  4. Ejecutar `cat -A /tmp/fmt1/out.txt`.
- **Resultado esperado:** 5 líneas: fecha ISO 8601 (`YYYY-MM-DDTHH:MM:SSZ`) y las etiquetas `CPU`, `RAM`, `Disco` y `Red`, cada una con `:` y su valor. La línea de CPU termina en `%` con 1 decimal. Ninguna línea llega a 80 caracteres y `cat -A` no muestra caracteres de control (solo `$` al final de línea).

### PULSE-FMT1-06
- **Tipo:** Válido
- **Escenario:** Consistencia de timestamps entre JSON, CSV y texto.
- **Datos de entrada:** Tres ejecuciones seguidas, una por formato.
- **Pasos de ejecución:**
  1. Ejecutar `./build/chuspapulse --once --format json | jq '.timestamp'`.
  2. Ejecutar `./build/chuspapulse --once --format csv | sed -n '2p' | cut -d',' -f1`.
  3. Ejecutar `./build/chuspapulse --once --format text | head -n 1`.
  4. Convertir el epoch de los pasos 1 y 2 con `date -u -d @<epoch> +%Y-%m-%dT%H:%M:%SZ`.
  5. Comparar los tres valores.
- **Resultado esperado:** El epoch es entero en JSON y CSV; la fecha convertida tiene el mismo formato ISO 8601 UTC que la línea del texto, con una diferencia máxima de 5 segundos entre ejecuciones.

### PULSE-FMT1-07
- **Tipo:** Válido
- **Escenario:** Consistencia de valores y unidades entre los 3 formatos (JSON en bytes, CSV en MB/GB/KB, texto en unidades legibles).
- **Datos de entrada:** Salidas de una ejecución por formato.
- **Pasos de ejecución:**
  1. Ejecutar `./build/chuspapulse --once --format json | jq '.metricas[] | select(.nombre=="memory.used" or .nombre=="memory.total" or .nombre=="cpu.usage") | {nombre,valor,unidad}'`.
  2. Calcular `memory.used / 1048576` (MB) y compararlo con `ram_used_mb` del CSV (`./build/chuspapulse --once --format csv | sed -n '2p' | cut -d',' -f3`).
  3. Comparar `cpu.usage` del JSON con `cpu_pct` del CSV y con el valor de la línea `CPU` del texto.
  4. Comparar la línea `RAM` del texto (`usado/total`) con los valores de los pasos anteriores.
- **Resultado esperado:** CPU coincide en los 3 formatos y la RAM coincide al convertir unidades (bytes → MB en CSV, bytes → unidad legible en texto), con una tolerancia de ±5 puntos de CPU y ±5 % en RAM por el tiempo entre ejecuciones.

### PULSE-FMT1-08
- **Tipo:** Borde
- **Escenario:** Snapshot parcial: solo la métrica `cpu`.
- **Datos de entrada:** `./build/chuspapulse --once --metrics cpu --format <json|csv|text>`
- **Pasos de ejecución:**
  1. Ejecutar `./build/chuspapulse --once --metrics cpu --format json | jq -r '.metricas[].nombre'`.
  2. Ejecutar `./build/chuspapulse --once --metrics cpu --format csv`.
  3. Ejecutar `./build/chuspapulse --once --metrics cpu --format text`.
- **Resultado esperado:** El JSON es válido y no incluye métricas de memoria ni disco. El CSV mantiene la cabecera y 8 columnas con `0.00` en las columnas de RAM y disco. El texto mantiene las 4 líneas (`CPU`, `RAM`, `Disco`, `Red`) con valores en cero para lo que falta. No hay errores ni salida truncada.

### PULSE-FMT1-09
- **Tipo:** Borde
- **Escenario:** Snapshot parcial sin CPU: solo `ram,disk`.
- **Datos de entrada:** `./build/chuspapulse --once --metrics ram,disk --format <csv|text>`
- **Pasos de ejecución:**
  1. Ejecutar `./build/chuspapulse --once --metrics ram,disk --format csv | sed -n '2p'`.
  2. Ejecutar `./build/chuspapulse --once --metrics ram,disk --format text`.
  3. Ejecutar `./build/chuspapulse --once --metrics ram,disk --format json | jq .`.
- **Resultado esperado:** En el CSV `cpu_pct` vale `0.00` y RAM y disco tienen valores reales. En el texto la línea `CPU` muestra `0.0` seguido de `%`. El JSON es válido y no incluye `cpu.usage`.

### PULSE-FMT1-10
- **Tipo:** Borde
- **Escenario:** Comportamiento con snapshot vacío e historial vacío. `--once` siempre recolecta métricas, por lo que este caso se verifica con las pruebas unitarias y la revisión del código.
- **Datos de entrada:** Pruebas del repositorio y `formatearHistorial` con vector vacío.
- **Pasos de ejecución:**
  1. Ejecutar `grep -rn -i "vacio\|empty" tests/ src/formatters/`.
  2. Compilar con `cmake -S . -B build -DBUILD_TESTS=ON && cmake --build build` y ejecutar `cd build && ctest --output-on-failure`.
  3. Si existe una prueba de formateadores con snapshot o historial vacío, anotar su nombre y resultado. Si no existe, marcar el caso como Bloqueado e indicarlo en el informe.
- **Resultado esperado:** Según el código vigente: JSON de historial vacío = `{"snapshots":[],"total":0}`; JSON de snapshot sin métricas = `"metricas":[]`; CSV de historial vacío = solo la cabecera; CSV de snapshot vacío = fila con `timestamp` y siete `0.00`; texto de snapshot vacío = 5 líneas con ceros; texto de historial vacío = cadena vacía. Ningún formateador falla ni se cierra.

### PULSE-FMT1-11
- **Tipo:** Inválido
- **Escenario:** Formato no soportado.
- **Datos de entrada:** `./build/chuspapulse --once --format xml`
- **Pasos de ejecución:**
  1. Ejecutar `./build/chuspapulse --once --format xml > /tmp/fmt1/stdout.txt 2> /tmp/fmt1/stderr.txt; echo "codigo=$?"`.
  2. Ejecutar `cat /tmp/fmt1/stderr.txt`.
  3. Ejecutar `wc -c < /tmp/fmt1/stdout.txt`.
- **Resultado esperado:** `codigo` distinto de 0. stderr contiene `Error: formato no soportado: xml` y `Formatos validos: json, csv, prometheus, text`. stdout queda vacío (0 bytes) y no hay crash.

### PULSE-FMT1-12
- **Tipo:** Inválido
- **Escenario:** Flag `--format` sin valor.
- **Datos de entrada:** `./build/chuspapulse --once --format`
- **Pasos de ejecución:**
  1. Ejecutar `./build/chuspapulse --once --format; echo "codigo=$?"`.
- **Resultado esperado:** `codigo` distinto de 0 y el mensaje `Error: falta valor para --format`, sin salida de métricas.

### PULSE-FMT1-13
- **Tipo:** Inválido
- **Escenario:** El nombre del formato distingue mayúsculas.
- **Datos de entrada:** `./build/chuspapulse --once --format JSON`
- **Pasos de ejecución:**
  1. Ejecutar `./build/chuspapulse --once --format JSON; echo "codigo=$?"`.
  2. Repetir con `--format Csv` y con `--format texto`.
- **Resultado esperado:** Las tres ejecuciones terminan con código distinto de 0 y muestran `Error: formato no soportado: <valor>` junto con la lista de formatos válidos.

### PULSE-FMT1-14
- **Tipo:** Borde
- **Escenario:** El CSV usa punto decimal aunque la configuración regional del sistema use coma.
- **Datos de entrada:** `LC_ALL=es_ES.UTF-8 ./build/chuspapulse --once --format csv` (si el locale no existe, generarlo con `sudo locale-gen es_ES.UTF-8` o anotar el caso como Bloqueado).
- **Pasos de ejecución:**
  1. Ejecutar `LC_ALL=es_ES.UTF-8 ./build/chuspapulse --once --format csv > /tmp/fmt1/out_es.csv`.
  2. Ejecutar `awk -F',' '{print NR": "NF" columnas"}' /tmp/fmt1/out_es.csv`.
  3. Ejecutar `grep -c '[0-9],[0-9][0-9],' /tmp/fmt1/out_es.csv`.
- **Resultado esperado:** Todas las líneas tienen 8 columnas, los decimales usan punto (`23.50`) y no hay separador de miles; la fila coincide con el patrón del caso 04.

## 4. Plantilla de registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|----|----------------|-------------------------------|-----------|---------|
| PULSE-FMT1-01 |  |  |  |  |
| PULSE-FMT1-02 |  |  |  |  |
| PULSE-FMT1-03 |  |  |  |  |
| PULSE-FMT1-04 |  |  |  |  |
| PULSE-FMT1-05 |  |  |  |  |
| PULSE-FMT1-06 |  |  |  |  |
| PULSE-FMT1-07 |  |  |  |  |
| PULSE-FMT1-08 |  |  |  |  |
| PULSE-FMT1-09 |  |  |  |  |
| PULSE-FMT1-10 |  |  |  |  |
| PULSE-FMT1-11 |  |  |  |  |
| PULSE-FMT1-12 |  |  |  |  |
| PULSE-FMT1-13 |  |  |  |  |
| PULSE-FMT1-14 |  |  |  |  |
