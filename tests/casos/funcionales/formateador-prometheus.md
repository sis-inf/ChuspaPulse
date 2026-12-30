# Suite manual de pruebas del formateador Prometheus

## 1. Objetivo y alcance

### Objetivo

Verificar que FormatterPrometheus genera una exposición compatible con
el formato de texto Prometheus 0.0.4, conservando la información de las
métricas y respetando las reglas sintácticas necesarias para su lectura
por un scraper.

### Alcance

Componentes cubiertos:

- src/formatters/formatter_prometheus.cpp
- src/formatters/formatter_prometheus.hpp
- FormatterPrometheus::formatear()
- FormatterPrometheus::formatearHistorial()
- FormatterPrometheus::normalizarNombre()
- FormatterPrometheus::formato()
- FormatterPrometheus::contentType()
- CLI: chuspapulse --once --format prometheus
- HTTP GET /metrics
- HTTP GET /metrics/prometheus

Se verificará:

- Presencia, unicidad y orden de HELP y TYPE.
- Normalización de nombres de métricas.
- Agrupación de muestras por familia.
- Valores numéricos finitos durante la recolección normal.
- Representación de valores no finitos intencionales.
- Escapado de etiquetas y texto HELP.
- Tratamiento de etiquetas inválidas.
- Colisiones entre nombres normalizados.
- Snapshots e historiales vacíos.
- Serialización del último snapshot del historial.
- Compatibilidad con promtool check metrics.
- Precisión de valores numéricos.

### Fuera de alcance

- Exactitud física de los valores obtenidos por los colectores.
- Rendimiento bajo carga y concurrencia.
- Formateadores JSON, CSV y texto.
- Configuración de servidores Prometheus externos.
- Dashboards de Grafana.
- Persistencia histórica y funcionamiento interno de SQLite.
- Seguridad, autenticación y autorización HTTP.
- Modificaciones al código fuente y pruebas automatizadas existentes.

### Referencia de implementación

Planificación basada en dev, commit:

74190636d8a599a493fa662f50df2e27a4879229

La implementación vigente:

- Antepone chuspapulse_ a los nombres.
- Conserva letras ASCII, dígitos y guiones bajos.
- Sustituye otros caracteres por guiones bajos.
- Declara cada familia mediante HELP y TYPE gauge.
- Agrupa muestras de una misma familia.
- Escapa barras invertidas, comillas y saltos de línea en labels.
- Normaliza el nombre completo cuando las etiquetas son inválidas.
- Resuelve colisiones mediante un hash FNV-1a de 32 bits.
- Utiliza 15 dígitos significativos para valores finitos.
- Representa valores no finitos como NaN, +Inf y -Inf.
- Devuelve una cadena vacía para snapshots sin métricas.
- Serializa únicamente el último snapshot del historial.

## 2. Entorno y precondiciones

### Entorno requerido

- Linux Ubuntu 22.04, Ubuntu 24.04, Debian o WSL.
- Alternativamente, un entorno Docker construido con el Dockerfile
  del repositorio.
- Git.
- CMake 3.16 o superior.
- Compilador compatible con C++17.
- Binario chuspapulse compilado mediante CMake.
- curl.
- sqlite3.
- Python 3.
- Biblioteca Python prometheus_client.
- promtool.
- Puerto local 8080 disponible.
- Acceso al repositorio y al commit que será probado.

La imagen final del Dockerfile contiene el binario y las bibliotecas
necesarias para ejecutarlo, pero no todas las herramientas de prueba.

Para Docker, curl, sqlite3, Python y promtool pueden utilizarse desde
el host Linux o WSL. El programa auxiliar puede compilarse en el host
o en un contenedor con compilador y acceso al código fuente.

### Instalación de herramientas en Ubuntu o Debian

```bash
sudo apt-get update
sudo apt-get install -y \
  git cmake g++ libsqlite3-dev \
  curl sqlite3 python3 python3-prometheus-client prometheus
```

Si promtool no está disponible mediante el gestor de paquetes,
utilizar una distribución oficial compatible y registrar su versión.

### Registro inicial del entorno

Desde la raíz del repositorio:

```bash
export REPO="$(pwd)"
export FMT_DIR="$(mktemp -d /tmp/pulse-fmt2.XXXXXX)"
export LC_ALL=C

{
  cat /etc/os-release
  uname -a
  git rev-parse HEAD
  cmake --version
  g++ --version
  curl --version
  sqlite3 --version
  python3 --version
  promtool --version
} 2>&1 | tee "$FMT_DIR/entorno.txt"
```

Registrar el SHA real probado, que debe corresponder a una versión
de dev donde esta planificación ya esté fusionada.

### Compilación mediante CMake

```bash
cmake -S "$REPO" -B "$FMT_DIR/build" \
  -DCMAKE_BUILD_TYPE=Release

cmake --build "$FMT_DIR/build" --parallel

export BIN="$FMT_DIR/build/bin/chuspapulse"

test -x "$BIN"
```

Resultado esperado:

- Configuración y compilación finalizadas correctamente.
- Existe un binario ejecutable chuspapulse.

Si no se puede compilar por dependencias o problemas del entorno,
registrar los casos afectados como Bloqueado.

### Alternativa mediante Docker

```bash
docker build -t pulse-fmt2:manual "$REPO"

docker run --rm pulse-fmt2:manual \
  --once --format prometheus \
  > "$FMT_DIR/docker-once.prom" \
  2> "$FMT_DIR/docker-once.log"
```

Para iniciar el servidor:

```bash
docker run -d \
  --name pulse-fmt2-manual \
  -p 127.0.0.1:8080:8080 \
  -e CHUSPAPULSE_SERVIDOR_HOST=0.0.0.0 \
  -e CHUSPAPULSE_SERVIDOR_PUERTO=8080 \
  -e CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS=10 \
  -e CHUSPAPULSE_STORAGE_RUTA_DB=/data/test.db \
  pulse-fmt2:manual
```

No iniciar simultáneamente el servidor nativo y el contenedor
en el mismo puerto.

### Programa auxiliar para entradas controladas

La CLI obtiene métricas reales del sistema y no permite introducir
arbitrariamente todos los valores requeridos por esta suite.

Para verificar entradas concretas se utilizará un programa temporal
que invoque directamente al formateador real del repositorio.

Crear el programa fuera del repositorio:

```bash
cat > "$FMT_DIR/probe.cpp" <<'CPP'
#include <iostream>
#include <limits>
#include <string>
#include <vector>
#include <utility>
#include "core/types.hpp"
#include "formatters/formatter_prometheus.hpp"

using chuspapulse::core::Metrica;
using chuspapulse::core::Snapshot;
using chuspapulse::formatters::FormatterPrometheus;

Metrica crear(const std::string& nombre, double valor) {
    return Metrica{nombre, valor, "unidad", 1700000000};
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        return 2;
    }

    FormatterPrometheus formatter;
    Snapshot s{1700000000, {}};
    std::string caso = argv[1];

    if (caso == "metadata") {
        std::cout << formatter.formato() << "\n";
        std::cout << formatter.contentType() << "\n";
        return 0;
    }

    if (caso == "orden") {
        s.metricas = {
            crear("cpu.usage", 25.5),
            crear("memory.used", 1024)
        };
    }
    else if (caso == "nombres") {
        s.metricas = {
            crear("disk.sda-1 used", 12),
            crear("9cpu", 5),
            crear("net:rx.bytes", 7)
        };
    }
    else if (caso == "finitos") {
        s.metricas = {
            crear("test.zero", 0),
            crear("test.negative", -12.5),
            crear("test.decimal", 3.125),
            crear("test.large", 1000000000)
        };
    }
    else if (caso == "labels") {
        s.metricas = {
            crear("cpu.usage{core=\"0\"}", 10),
            crear("memory.used", 1024),
            crear("cpu.usage{core=\"1\"}", 20)
        };
    }
    else if (caso == "escape") {
        s.metricas = {
            crear(
                "disk.path{path=\"C:\\temp\","
                "text=\"a\"b\",note=\"linea1\nlinea2\"}",
                7
            )
        };
    }
    else if (caso == "malformado") {
        s.metricas = {
            crear("bad{9label=\"x\"}", 4),
            crear("bad{core=1}", 5),
            crear("bad{core=\"x\"", 6)
        };
    }
    else if (caso == "colision" ||
             caso == "colision-inversa") {
        Metrica a = crear("net.rx", 10);
        Metrica b = crear("net-rx", 20);

        if (caso == "colision") {
            s.metricas = {a, b};
        } else {
            s.metricas = {b, a};
        }
    }
    else if (caso == "colision-help") {
        s.metricas = {
            crear("disk\\used", 10),
            crear("disk\nused", 20)
        };
    }
    else if (caso == "vacio") {
        s.metricas.clear();
    }
    else if (caso == "no-finitos") {
        s.metricas = {
            crear("test.nan",
                std::numeric_limits<double>::quiet_NaN()),
            crear("test.positive",
                std::numeric_limits<double>::infinity()),
            crear("test.negative",
                -std::numeric_limits<double>::infinity())
        };
    }
    else if (caso == "historial") {
        Snapshot primero{
            1700000000,
            {crear("test.history", 10)}
        };

        Snapshot ultimo{
            1700000060,
            {crear("test.history", 20)}
        };

        std::cout << formatter.formatearHistorial(
            {primero, ultimo}
        );
        return 0;
    }
    else if (caso == "historial-vacio") {
        std::cout << formatter.formatearHistorial({});
        return 0;
    }
    else if (caso == "precision") {
        s.metricas = {
            crear("test.precision", 1.234567890123456),
            crear("test.small", 0.0000001234567890123456)
        };
    }
    else {
        return 2;
    }

    std::cout << formatter.formatear(s);
    return 0;
}
CPP

g++ -std=c++17 -Wall -Wextra \
  -I "$REPO/src" \
  "$FMT_DIR/probe.cpp" \
  "$REPO/src/formatters/formatter_prometheus.cpp" \
  -o "$FMT_DIR/probe"

export PROBE="$FMT_DIR/probe"

test -x "$PROBE"
```

Este programa no reemplaza ni simula el formateador: utiliza
directamente la implementación del repositorio.

### Función auxiliar para validación con promtool

```bash
validar_prom() {
    local archivo="$1"
    local codigo

    promtool check metrics < "$archivo" \
      > "$archivo.check.log" 2>&1

    codigo=$?

    cat "$archivo.check.log"
    printf 'Codigo promtool: %s\n' "$codigo" \
      | tee "$archivo.check.status"

    return "$codigo"
}
```

Registrar siempre el código de salida y los mensajes reales.

promtool puede informar advertencias de convenciones de nombres
además de errores sintácticos. No confundir una advertencia de estilo
con un error de parsing. Cuando exista esa diferencia, utilizar un
parser equivalente para confirmar la validez sintáctica y conservar
ambos resultados.

Como comprobación complementaria para exposiciones positivas,
utilizar prometheus_client:

```bash
validar_parser() {
    python3 - "$1" <<'PY'
import sys
from prometheus_client.parser import text_string_to_metric_families

with open(sys.argv[1], encoding="utf-8") as archivo:
    familias = list(text_string_to_metric_families(archivo.read()))

print("Familias interpretadas:", len(familias))
for familia in familias:
    print(familia.name, len(familia.samples))
PY
}
```

Ejemplo de utilización:

```bash
validar_parser "$FMT_DIR/03.prom"
```

Registrar el código de salida y los mensajes obtenidos.
Una excepción indica que el parser no pudo interpretar la
exposición.

Una lectura satisfactoria complementa la revisión de promtool,
pero no sustituye todas sus comprobaciones.

Para las entradas negativas de PULSE-FMT2-14 se mantiene
promtool como validador principal.

### Reglas de ejecución

- Ejecutar todos los casos de esta suite.
- Conservar las salidas reales sin modificarlas.
- No sustituir resultados reales por los resultados esperados.
- Registrar Pasa, Falla o Bloqueado según corresponda.
- Registrar la causa de cada bloqueo.
- Abrir un issue de tipo bug por cada fallo confirmado.
- Enlazar los bugs en el informe sin utilizar Closes.
- Guardar evidencias en el directorio autorizado por el issue
  de ejecución.
- Los archivos auxiliares deben permanecer fuera del repositorio.
- No modificar el formateador para conseguir que una prueba pase.

## 3. Casos de prueba

### PULSE-FMT2-01 - Generación Prometheus mediante CLI

**Tipo:** Válido.

**Escenario:** Ejecutar una recolección real y comprobar que la salida
utiliza el formato Prometheus.

**Datos de entrada:**

- Argumentos: --once --format prometheus.
- Formato esperado: prometheus.
- Content-Type declarado: text/plain; version=0.0.4.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   "$BIN" --once --format prometheus \
     > "$FMT_DIR/01.prom" \
     2> "$FMT_DIR/01.log"

   echo "Codigo: $?"
   ```

   Si se utiliza Docker, sustituir el comando anterior por:

   ```bash
   docker run --rm pulse-fmt2:manual \
     --once --format prometheus \
     > "$FMT_DIR/01.prom" \
     2> "$FMT_DIR/01.log"

   echo "Codigo: $?"
   ```

2. Inspeccionar la salida:

   ```bash
   head -n 30 "$FMT_DIR/01.prom"
   test -s "$FMT_DIR/01.prom"
   ```

3. Consultar los metadatos del formateador:

   ```bash
   "$PROBE" metadata
   ```

4. Validar la exposición:

   ```bash
   validar_prom "$FMT_DIR/01.prom"
   ```

**Resultado esperado:**

- El binario termina con código 0.
- La salida contiene métricas reales.
- Los nombres comienzan con chuspapulse_.
- Los metadatos son exactamente prometheus y
  text/plain; version=0.0.4.
- No existen errores sintácticos de exposición.

**Evidencia requerida:** 01.prom, 01.log, resultado del programa
auxiliar y salida del validador.

### PULSE-FMT2-02 - Exposición Prometheus mediante HTTP

**Tipo:** Válido.

**Escenario:** Consultar los dos endpoints que utilizan el
formateador Prometheus.

**Datos de entrada:**

- GET http://127.0.0.1:8080/metrics
- GET http://127.0.0.1:8080/metrics/prometheus
- Puerto: 8080.
- Intervalo de muestreo: 10 segundos.

**Pasos de ejecución:**

1. Iniciar el servidor nativo en un directorio temporal:

   ```bash
   mkdir -p "$FMT_DIR/daemon"

   (
     cd "$FMT_DIR/daemon"
     exec env \
       CHUSPAPULSE_SERVIDOR_HOST=127.0.0.1 \
       CHUSPAPULSE_SERVIDOR_PUERTO=8080 \
       CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS=10 \
       CHUSPAPULSE_STORAGE_RUTA_DB="$FMT_DIR/daemon/test.db" \
       "$BIN"
   ) > "$FMT_DIR/02-daemon.log" 2>&1 &

   export PULSE_PID=$!
   ```

   Si se utiliza Docker, emplear el contenedor indicado en las
   precondiciones en lugar de iniciar otro servidor.

   Después de realizar las solicitudes HTTP, guardar los
   registros del contenedor como evidencia:

   ```bash
   docker logs pulse-fmt2-manual \
     > "$FMT_DIR/02-daemon.log" 2>&1
   ```

2. Esperar hasta aproximadamente 120 segundos a que /metrics entregue datos:

   ```bash
   for intento in $(seq 1 30); do
     codigo=$(curl -sS --max-time 2 \
       -o "$FMT_DIR/02-metrics.prom" \
       -w '%{http_code}' \
       http://127.0.0.1:8080/metrics)

     if [ "$codigo" = "200" ] &&
        [ -s "$FMT_DIR/02-metrics.prom" ]; then
       break
     fi

     sleep 2
   done
   ```

3. Capturar ambos endpoints:

   ```bash
   curl -sS --max-time 5 \
     -D "$FMT_DIR/02-metrics.headers" \
     -o "$FMT_DIR/02-metrics.prom" \
     -w '%{http_code}\n' \
     http://127.0.0.1:8080/metrics

   curl -sS --max-time 5 \
     -D "$FMT_DIR/02-prometheus.headers" \
     -o "$FMT_DIR/02-prometheus.prom" \
     -w '%{http_code}\n' \
     http://127.0.0.1:8080/metrics/prometheus
   ```

4. Inspeccionar las cabeceras y validar ambos cuerpos:

   ```bash
   cat "$FMT_DIR/02-metrics.headers"
   cat "$FMT_DIR/02-prometheus.headers"

   test -s "$FMT_DIR/02-metrics.prom"
   test -s "$FMT_DIR/02-prometheus.prom"

   validar_prom "$FMT_DIR/02-metrics.prom"
   validar_prom "$FMT_DIR/02-prometheus.prom"
   ```

**Resultado esperado:**

- Ambos endpoints responden HTTP 200 cuando existen métricas.
- Content-Type corresponde a text/plain; version=0.0.4.
- Los cuerpos contienen exposición Prometheus válida.
- No se exige igualdad exacta entre los cuerpos, porque el sampler
  puede actualizar el snapshot entre peticiones.
- Antes del primer snapshot, /metrics puede responder 503 y
  /metrics/prometheus puede responder 200 con cuerpo vacío.
- Una respuesta de arranque no se considera fallo si posteriormente
  aparecen métricas dentro del tiempo de espera.

**Evidencia requerida:** cabeceras HTTP, cuerpos, códigos de estado,
log del servidor y resultados del validador.

### PULSE-FMT2-03 - Presencia y orden de HELP y TYPE

**Tipo:** Válido.

**Escenario:** Verificar que cada familia declara HELP y TYPE antes
de sus muestras.

**Datos de entrada:**

- cpu.usage = 25.5.
- memory.used = 1024.

**Pasos de ejecución:**

1. Generar la exposición:

   ```bash
   "$PROBE" orden > "$FMT_DIR/03.prom"
   ```

2. Inspeccionar las líneas numeradas:

   ```bash
   nl -ba "$FMT_DIR/03.prom"
   ```

3. Crear la referencia esperada:

   ```bash
   cat > "$FMT_DIR/03-esperado.prom" <<'EOF'
# HELP chuspapulse_cpu_usage Metrica de chuspapulse
# TYPE chuspapulse_cpu_usage gauge
chuspapulse_cpu_usage 25.5

# HELP chuspapulse_memory_used Metrica de chuspapulse
# TYPE chuspapulse_memory_used gauge
chuspapulse_memory_used 1024
EOF
   ```

4. Comparar:

   ```bash
   diff -u "$FMT_DIR/03-esperado.prom" "$FMT_DIR/03.prom"
   validar_prom "$FMT_DIR/03.prom"
   ```

**Resultado esperado:**

- Exactamente dos declaraciones HELP.
- Exactamente dos declaraciones TYPE.
- TYPE es gauge para ambas familias.
- HELP aparece antes de TYPE y TYPE antes de la muestra.
- Existe una línea vacía entre familias.
- diff termina con código 0.

**Evidencia requerida:** exposición generada, comparación y
resultado del validador.

### PULSE-FMT2-04 - Normalización de nombres de métricas

**Tipo:** Válido.

**Escenario:** Comprobar la transformación de nombres internos
con caracteres no permitidos.

**Datos de entrada:**

- disk.sda-1 used = 12.
- 9cpu = 5.
- net:rx.bytes = 7.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   "$PROBE" nombres > "$FMT_DIR/04.prom"
   cat "$FMT_DIR/04.prom"
   ```

2. Comprobar los nombres esperados:

   ```bash
   grep -Fx 'chuspapulse_disk_sda_1_used 12' "$FMT_DIR/04.prom"
   grep -Fx 'chuspapulse_9cpu 5' "$FMT_DIR/04.prom"
   grep -Fx 'chuspapulse_net_rx_bytes 7' "$FMT_DIR/04.prom"
   ```

3. Verificar la expresión regular de los nombres:

   ```bash
   python3 - "$FMT_DIR/04.prom" <<'PY'
import re
import sys

with open(sys.argv[1]) as archivo:
    muestras = [
        linea.strip() for linea in archivo
        if linea.strip() and not linea.startswith("#")
    ]

assert len(muestras) == 3

for muestra in muestras:
    nombre = muestra.split()[0]
    assert re.fullmatch(r"[a-zA-Z_:][a-zA-Z0-9_:]*", nombre)
    assert nombre.startswith("chuspapulse_")
    print(nombre, "VALIDO")
PY
   ```

4. Ejecutar el validador:

   ```bash
   validar_prom "$FMT_DIR/04.prom"
   ```

**Resultado esperado:**

- Los tres nombres coinciden con los esperados.
- Los nombres cumplen [a-zA-Z_:][a-zA-Z0-9_:]*.
- El prefijo evita que el nombre final comience con un dígito.
- El carácter dos puntos también se normaliza a guion bajo,
  conforme a la implementación vigente.

**Evidencia requerida:** 04.prom y salida de las comprobaciones.

### PULSE-FMT2-05 - Valores numéricos finitos

**Tipo:** Válido.

**Escenario:** Verificar números positivos, negativos, decimales
y cero, además de comprobar que la recolección real no contiene
valores no finitos inesperados.

**Datos de entrada:**

- test.zero = 0.
- test.negative = -12.5.
- test.decimal = 3.125.
- test.large = 1000000000.
- Exposición real obtenida en PULSE-FMT2-01.

**Pasos de ejecución:**

1. Generar los valores controlados:

   ```bash
   "$PROBE" finitos > "$FMT_DIR/05.prom"
   cat "$FMT_DIR/05.prom"
   ```

2. Verificar las muestras exactas:

   ```bash
   grep -Fx 'chuspapulse_test_zero 0' "$FMT_DIR/05.prom"
   grep -Fx 'chuspapulse_test_negative -12.5' "$FMT_DIR/05.prom"
   grep -Fx 'chuspapulse_test_decimal 3.125' "$FMT_DIR/05.prom"
   grep -Fx 'chuspapulse_test_large 1000000000' "$FMT_DIR/05.prom"
   ```

3. Comprobar la finitud de los valores controlados y reales:

   ```bash
   python3 - "$FMT_DIR/05.prom" "$FMT_DIR/01.prom" <<'PY'
import math
import sys

for ruta in sys.argv[1:]:
    cantidad = 0
    with open(ruta) as archivo:
        for linea in archivo:
            linea = linea.strip()
            if not linea or linea.startswith("#"):
                continue
            valor = float(linea.rsplit(None, 1)[1])
            assert math.isfinite(valor), linea
            cantidad += 1
    assert cantidad > 0
    print(ruta, cantidad, "valores finitos")
PY
   ```

4. Validar la sintaxis:

   ```bash
   validar_prom "$FMT_DIR/05.prom"
   ```

**Resultado esperado:**

- Los cuatro valores controlados se conservan.
- Las muestras son numéricas y finitas.
- No aparecen NaN, +Inf ni -Inf inesperados en la recolección real.
- Si aparece un valor no finito real, conservar la evidencia e
  investigar su origen antes de atribuir el defecto al formateador.

**Evidencia requerida:** exposición controlada, exposición real
y resultado de la comprobación de finitud.

### PULSE-FMT2-06 - Agrupación de muestras con labels

**Tipo:** Válido.

**Escenario:** Verificar que dos muestras con el mismo nombre base
y diferentes etiquetas pertenecen a una sola familia, incluso si
están separadas por otra métrica en el snapshot.

**Datos de entrada:**

- cpu.usage{core="0"} = 10.
- memory.used = 1024.
- cpu.usage{core="1"} = 20.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   "$PROBE" labels > "$FMT_DIR/06.prom"
   cat "$FMT_DIR/06.prom"
   ```

2. Contar declaraciones:

   ```bash
   grep -c '^# HELP chuspapulse_cpu_usage ' "$FMT_DIR/06.prom"
   grep -c '^# TYPE chuspapulse_cpu_usage ' "$FMT_DIR/06.prom"
   ```

3. Comprobar las muestras:

   ```bash
   grep -Fx 'chuspapulse_cpu_usage{core="0"} 10' "$FMT_DIR/06.prom"
   grep -Fx 'chuspapulse_cpu_usage{core="1"} 20' "$FMT_DIR/06.prom"
   ```

4. Revisar el orden y validar:

   ```bash
   nl -ba "$FMT_DIR/06.prom"
   validar_prom "$FMT_DIR/06.prom"
   ```

**Resultado esperado:**

- Una sola línea HELP para chuspapulse_cpu_usage.
- Una sola línea TYPE para esa familia.
- Ambas muestras CPU aparecen juntas, en orden core 0 y core 1.
- Las etiquetas conservan sus valores.
- La familia memory.used aparece separada.
- No se pierden muestras.

**Evidencia requerida:** 06.prom, conteos y resultado del validador.

### PULSE-FMT2-07 - Escapado de caracteres especiales en labels

**Tipo:** Borde.

**Escenario:** Verificar valores de etiquetas que contienen
una barra invertida, una comilla y un salto de línea literal.

**Datos de entrada:**

- Nombre base: disk.path.
- Label path: C:\temp, con una barra invertida literal.
- Label text: a"b.
- Label note: linea1 seguida de un salto de línea y linea2.
- Valor: 7.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   "$PROBE" escape > "$FMT_DIR/07.prom"
   cat "$FMT_DIR/07.prom"
   ```

2. Comprobar la muestra exacta:

   ```bash
   grep -Fx 'chuspapulse_disk_path{path="C:\\temp",text="a\"b",note="linea1\nlinea2"} 7' \
     "$FMT_DIR/07.prom"
   ```

3. Verificar la cantidad de líneas:

   ```bash
   wc -l "$FMT_DIR/07.prom"
   ```

4. Ejecutar:

   ```bash
   validar_prom "$FMT_DIR/07.prom"
   ```

**Resultado esperado:**

- La barra invertida se representa mediante dos barras invertidas.
- La comilla interna se representa como \".
- El salto de línea se representa como \n.
- La muestra permanece en una única línea física.
- La exposición contiene tres líneas: HELP, TYPE y muestra.
- El parser acepta la exposición.

**Evidencia requerida:** 07.prom, comparación exacta y validación.

### PULSE-FMT2-08 - Tratamiento de labels mal formados

**Tipo:** Inválido.

**Escenario:** Introducir nombres internos con etiquetas que no
cumplen la estructura admitida por el formateador.

**Datos de entrada:**

- bad{9label="x"} = 4.
- bad{core=1} = 5.
- bad{core="x" = 6.

**Pasos de ejecución:**

1. Generar la exposición:

   ```bash
   "$PROBE" malformado > "$FMT_DIR/08.prom"
   cat "$FMT_DIR/08.prom"
   ```

2. Calcular los nombres esperados y comprobar las muestras:

   ```bash
   python3 - "$FMT_DIR/08.prom" <<'PY'
import re
import sys

entradas = [
    ('bad{9label="x"}', 4),
    ('bad{core=1}', 5),
    ('bad{core="x"', 6)
]

with open(sys.argv[1]) as archivo:
    muestras = [
        linea.strip() for linea in archivo
        if linea.strip() and not linea.startswith("#")
    ]

esperadas = [
    "chuspapulse_" + re.sub(r"[^a-zA-Z0-9_]", "_", nombre)
    + " " + str(valor)
    for nombre, valor in entradas
]

assert muestras == esperadas

for muestra in muestras:
    assert "{" not in muestra and "}" not in muestra
    print(muestra)
PY
   ```

3. Validar:

   ```bash
   validar_prom "$FMT_DIR/08.prom"
   ```

**Resultado esperado:**

- El formateador no emite etiquetas inválidas.
- Normaliza el nombre interno completo.
- Conserva los tres valores numéricos.
- La exposición resultante es sintácticamente válida.
- No se espera un rechazo de la llamada: la normalización es el
  comportamiento definido para estas entradas inválidas.

**Evidencia requerida:** 08.prom y comprobaciones realizadas.

### PULSE-FMT2-09 - Colisiones de nombres normalizados

**Tipo:** Borde.

**Escenario:** Verificar que nombres originales diferentes que
normalizan igual no se fusionan silenciosamente.

**Datos de entrada:**

- net.rx = 10.
- net-rx = 20.
- Los mismos datos en orden inverso.
- disk\used = 10, con barra invertida literal.
- disk seguido de salto de línea y used = 20.

**Pasos de ejecución:**

1. Generar ambas permutaciones:

   ```bash
   "$PROBE" colision > "$FMT_DIR/09.prom"
   "$PROBE" colision-inversa > "$FMT_DIR/09-inversa.prom"
   "$PROBE" colision-help > "$FMT_DIR/09-help.prom"
   ```

2. Comprobar los sufijos FNV-1a:

   ```bash
   python3 - "$FMT_DIR" <<'PY'
import pathlib
import re
import sys

base = pathlib.Path(sys.argv[1])

def fnv(texto):
    h = 2166136261
    for byte in texto.encode("ascii"):
        h = ((h ^ byte) * 16777619) & 0xffffffff
    return f"{h:08x}"

esperadas = {
    "chuspapulse_net_rx_" + fnv("net.rx"): "10",
    "chuspapulse_net_rx_" + fnv("net-rx"): "20"
}

for archivo in ["09.prom", "09-inversa.prom"]:
    texto = (base / archivo).read_text()
    muestras = [
        linea.split()
        for linea in texto.splitlines()
        if linea and not linea.startswith("#")
    ]

    assert len(muestras) == 2
    assert dict(muestras) == esperadas

    for nombre in esperadas:
        assert re.fullmatch(
            r"chuspapulse_net_rx_[0-9a-f]{8}", nombre
        )
        assert texto.count("# HELP " + nombre + " ") == 1
        assert texto.count("# TYPE " + nombre + " gauge") == 1

    print(archivo, dict(muestras))

help_texto = (base / "09-help.prom").read_text()

assert r"nombre original: disk\\used" in help_texto
assert r"nombre original: disk\nused" in help_texto

print("Escapado HELP correcto")
PY
   ```

3. Inspeccionar los textos HELP:

   ```bash
   grep '^# HELP' "$FMT_DIR/09.prom"
   grep '^# HELP' "$FMT_DIR/09-help.prom"
   ```

4. Validar los tres archivos:

   ```bash
   validar_prom "$FMT_DIR/09.prom"
   validar_prom "$FMT_DIR/09-inversa.prom"
   validar_prom "$FMT_DIR/09-help.prom"
   ```

**Resultado esperado:**

- Se generan dos familias distintas para net.rx y net-rx.
- Cada nombre incluye un sufijo hexadecimal de ocho caracteres.
- Los sufijos no cambian al invertir el orden de entrada.
- Los valores 10 y 20 permanecen asociados a su nombre original.
- HELP identifica el nombre original en las colisiones.
- Las barras invertidas y saltos de línea de HELP se escapan.
- Las exposiciones son sintácticamente válidas.

**Evidencia requerida:** tres exposiciones y comprobaciones de
hash, orden y escapado.

### PULSE-FMT2-10 - Snapshot vacío

**Tipo:** Borde.

**Escenario:** Serializar un snapshot que no contiene métricas.

**Datos de entrada:**

- Timestamp: 1700000000.
- Vector de métricas vacío.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   "$PROBE" vacio > "$FMT_DIR/10.prom"
   echo "Codigo: $?"
   ```

2. Verificar el tamaño:

   ```bash
   wc -c "$FMT_DIR/10.prom"
   test ! -s "$FMT_DIR/10.prom"
   ```

3. Validar la exposición vacía:

   ```bash
   validar_prom "$FMT_DIR/10.prom"
   ```

**Resultado esperado:**

- El programa termina con código 0.
- El archivo contiene exactamente cero bytes.
- No se generan HELP, TYPE ni muestras ficticias.
- La exposición vacía es sintácticamente válida.

**Evidencia requerida:** tamaño del archivo, código de salida
y resultado del validador.

### PULSE-FMT2-11 - Representación de valores no finitos

**Tipo:** Borde.

**Escenario:** Introducir intencionalmente valores especiales
de punto flotante y verificar su representación canónica.

**Datos de entrada:**

- test.nan = quiet_NaN().
- test.positive = infinity().
- test.negative = -infinity().

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   "$PROBE" no-finitos > "$FMT_DIR/11.prom"
   cat "$FMT_DIR/11.prom"
   ```

2. Comprobar las representaciones exactas:

   ```bash
   grep -Fx 'chuspapulse_test_nan NaN' "$FMT_DIR/11.prom"
   grep -Fx 'chuspapulse_test_positive +Inf' "$FMT_DIR/11.prom"
   grep -Fx 'chuspapulse_test_negative -Inf' "$FMT_DIR/11.prom"
   ```

3. Validar:

   ```bash
   validar_prom "$FMT_DIR/11.prom"
   ```

**Resultado esperado:**

- NaN se representa exactamente como NaN.
- Infinito positivo se representa como +Inf.
- Infinito negativo se representa como -Inf.
- No aparecen variantes dependientes de plataforma como nan o inf.
- El parser acepta las representaciones canónicas.

Estos valores son intencionales y no constituyen un defecto
por sí mismos. Su aparición inesperada en métricas reales se
evalúa en PULSE-FMT2-05.

**Evidencia requerida:** 11.prom y resultados de validación.

### PULSE-FMT2-12 - Serialización del historial

**Tipo:** Válido.

**Escenario:** Comprobar que el formateador expone únicamente
el último snapshot y trata correctamente un historial vacío.

**Datos de entrada:**

- Primer snapshot: timestamp 1700000000, test.history = 10.
- Último snapshot: timestamp 1700000060, test.history = 20.
- Historial vacío.

**Pasos de ejecución:**

1. Serializar el historial:

   ```bash
   "$PROBE" historial > "$FMT_DIR/12.prom"
   cat "$FMT_DIR/12.prom"
   ```

2. Comprobar las muestras:

   ```bash
   grep -Fx 'chuspapulse_test_history 20' "$FMT_DIR/12.prom"

   if grep -Fxq 'chuspapulse_test_history 10' "$FMT_DIR/12.prom"; then
     echo "FALLA: se incluyo el snapshot anterior"
   else
     echo "No se incluyo el snapshot anterior"
   fi

   grep -c '^chuspapulse_test_history ' "$FMT_DIR/12.prom"
   ```

3. Serializar un historial vacío:

   ```bash
   "$PROBE" historial-vacio > "$FMT_DIR/12-vacio.prom"
   wc -c "$FMT_DIR/12-vacio.prom"
   test ! -s "$FMT_DIR/12-vacio.prom"
   ```

4. Validar:

   ```bash
   validar_prom "$FMT_DIR/12.prom"
   validar_prom "$FMT_DIR/12-vacio.prom"
   ```

**Resultado esperado:**

- Solo aparece la muestra con valor 20.
- No aparece la muestra anterior con valor 10.
- Existe una única muestra de la familia test.history.
- El historial vacío produce exactamente cero bytes.
- Ambas exposiciones son sintácticamente válidas.

**Evidencia requerida:** archivos generados y comprobaciones.

### PULSE-FMT2-13 - Validación integral con promtool

**Tipo:** Válido.

**Escenario:** Verificar mediante un parser real la compatibilidad
de las exposiciones producidas por la CLI, HTTP y entradas
controladas.

**Datos de entrada:**

- Archivos 01.prom, 02-metrics.prom y 02-prometheus.prom.
- Archivos controlados generados en los casos 03 al 12.
- Archivo 15.prom después de ejecutar PULSE-FMT2-15.

**Pasos de ejecución:**

1. Registrar la versión del validador:

   ```bash
   promtool --version
   ```

2. Ejecutar PULSE-FMT2-15 antes de completar este caso.

3. Validar todas las exposiciones:

   ```bash
   for nombre in \
     01.prom \
     02-metrics.prom \
     02-prometheus.prom \
     03.prom \
     04.prom \
     05.prom \
     06.prom \
     07.prom \
     08.prom \
     09.prom \
     09-inversa.prom \
     09-help.prom \
     10.prom \
     11.prom \
     12.prom \
     12-vacio.prom \
     15.prom
   do
     echo "Validando: $nombre"

     if [ ! -f "$FMT_DIR/$nombre" ]; then
       echo "BLOQUEADO: archivo inexistente"
       continue
     fi

     validar_prom "$FMT_DIR/$nombre"
     echo "Resultado: $?"
   done 2>&1 | tee "$FMT_DIR/13-validacion.log"
   ```

4. Revisar todos los códigos y mensajes registrados.

5. Si existe una advertencia de lint, distinguirla de un error
   sintáctico mediante un parser equivalente y documentar
   la diferencia.

**Resultado esperado:**

- Todos los archivos requeridos están disponibles.
- Ninguna exposición generada presenta errores sintácticos.
- Las exposiciones vacías y los valores especiales canónicos
  son aceptados por el parser.
- Las advertencias de estilo se registran separadamente.
- Si falta un archivo o herramienta, el caso queda Bloqueado
  hasta completar la precondición.

**Evidencia requerida:** versión del validador, 13-validacion.log,
códigos de salida y mensajes de diagnóstico.

### PULSE-FMT2-14 - Detección de exposición inválida

**Tipo:** Inválido.

**Escenario:** Comprobar que el validador utilizado detecta
exposiciones sintácticamente incorrectas y no acepta
indiscriminadamente cualquier entrada.

**Datos de entrada:**

- Nombre inválido: 9bad.metric.
- Label con escape inválido: \q.
- Valor no numérico: abc.

Estas entradas son muestras negativas fabricadas exclusivamente
para verificar el parser; no son salidas reales de ChuspaPulse.

**Pasos de ejecución:**

1. Crear tres muestras negativas:

   ```bash
   cat > "$FMT_DIR/14-nombre.prom" <<'EOF'
9bad.metric 1
EOF

   cat > "$FMT_DIR/14-label.prom" <<'EOF'
# HELP chuspapulse_test Metrica de prueba
# TYPE chuspapulse_test gauge
chuspapulse_test{label="a\q"} 1
EOF

   cat > "$FMT_DIR/14-valor.prom" <<'EOF'
# HELP chuspapulse_test Metrica de prueba
# TYPE chuspapulse_test gauge
chuspapulse_test abc
EOF
   ```

2. Ejecutar el validador para cada muestra:

   ```bash
   for nombre in 14-nombre 14-label 14-valor; do
     echo "Entrada negativa: $nombre"
     validar_prom "$FMT_DIR/$nombre.prom"
     echo "Resultado: $?"
   done 2>&1 | tee "$FMT_DIR/14-validacion.log"
   ```

3. Revisar los mensajes y códigos de salida.

4. Comprobar adicionalmente el rechazo de parámetros HTTP:

   ```bash
   curl -sS --max-time 5 \
     -D "$FMT_DIR/14-http-metrics.headers" \
     -o "$FMT_DIR/14-http-metrics.json" \
     -w '%{http_code}\n' \
     'http://127.0.0.1:8080/metrics?format=json'

   curl -sS --max-time 5 \
     -D "$FMT_DIR/14-http-prometheus.headers" \
     -o "$FMT_DIR/14-http-prometheus.json" \
     -w '%{http_code}\n' \
     'http://127.0.0.1:8080/metrics/prometheus?format=json'

   cat "$FMT_DIR/14-http-metrics.json"
   cat "$FMT_DIR/14-http-prometheus.json"
   ```

**Resultado esperado:**

- El parser rechaza las tres exposiciones inválidas.
- Cada validación negativa devuelve un código distinto de 0.
- Los dos endpoints responden HTTP 400.
- Los cuerpos HTTP contienen el JSON:

  {"error":"parametros no soportados"}

- Las respuestas JSON de error no se consideran exposiciones
  Prometheus ni se entregan al parser de métricas.
- El rechazo de las entradas negativas representa un resultado
  satisfactorio del caso de prueba.

**Evidencia requerida:** muestras negativas, mensajes del parser,
códigos de salida, cabeceras y cuerpos HTTP.

### PULSE-FMT2-15 - Precisión numérica

**Tipo:** Válido.

**Escenario:** Verificar la representación de valores finitos
con 15 dígitos significativos.

**Datos de entrada:**

- test.precision = 1.234567890123456.
- test.small = 0.0000001234567890123456.
- Locale: C.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   "$PROBE" precision > "$FMT_DIR/15.prom"
   cat "$FMT_DIR/15.prom"
   ```

2. Verificar los valores esperados:

   ```bash
   grep -Fx 'chuspapulse_test_precision 1.23456789012346' \
     "$FMT_DIR/15.prom"

   grep -Fx 'chuspapulse_test_small 1.23456789012346e-07' \
     "$FMT_DIR/15.prom"
   ```

3. Comprobar los valores numéricos:

   ```bash
   python3 - "$FMT_DIR/15.prom" <<'PY'
import math
import sys

esperados = {
    "chuspapulse_test_precision": 1.234567890123456,
    "chuspapulse_test_small": 0.0000001234567890123456
}

with open(sys.argv[1]) as archivo:
    muestras = [
        linea.split() for linea in archivo
        if linea.strip() and not linea.startswith("#")
    ]

assert len(muestras) == 2

for nombre, texto in muestras:
    valor = float(texto)
    assert math.isfinite(valor)
    assert math.isclose(
        valor,
        esperados[nombre],
        rel_tol=1e-14,
        abs_tol=0
    )
    print(nombre, texto, "VALIDO")
PY
   ```

4. Validar:

   ```bash
   validar_prom "$FMT_DIR/15.prom"
   ```

**Resultado esperado:**

- Los valores utilizan 15 dígitos significativos.
- El separador decimal es un punto.
- La notación científica conserva el valor dentro de la
  tolerancia indicada.
- Los valores son finitos.
- El parser acepta ambas muestras.

**Evidencia requerida:** 15.prom, comparación de valores y
resultado del validador.

### Orden recomendado y cierre del entorno

Ejecutar PULSE-FMT2-01 al PULSE-FMT2-12, luego PULSE-FMT2-15,
PULSE-FMT2-13 y PULSE-FMT2-14.

Mantener el servidor activo hasta finalizar las consultas HTTP.

Para el servidor nativo:

```bash
kill -INT "$PULSE_PID"
wait "$PULSE_PID"
echo "Codigo de cierre: $?"
```

Para Docker:

```bash
docker stop pulse-fmt2-manual
docker logs pulse-fmt2-manual > "$FMT_DIR/docker-daemon.log" 2>&1
docker rm pulse-fmt2-manual
```

Conservar el directorio temporal hasta finalizar el informe
y recopilar las evidencias autorizadas.

## 4. Plantilla de registro de resultados

### Datos de ejecución

- Ejecutor:
- Fecha:
- Sistema operativo:
- Arquitectura:
- Entorno nativo, WSL o Docker:
- Commit SHA probado:
- Versión de CMake:
- Versión del compilador:
- Versión de curl:
- Versión de sqlite3:
- Versión de Python:
- Versión de promtool o parser equivalente:

### Registro

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
| --- | --- | --- | --- | --- |
| PULSE-FMT2-01 | | | | |
| PULSE-FMT2-02 | | | | |
| PULSE-FMT2-03 | | | | |
| PULSE-FMT2-04 | | | | |
| PULSE-FMT2-05 | | | | |
| PULSE-FMT2-06 | | | | |
| PULSE-FMT2-07 | | | | |
| PULSE-FMT2-08 | | | | |
| PULSE-FMT2-09 | | | | |
| PULSE-FMT2-10 | | | | |
| PULSE-FMT2-11 | | | | |
| PULSE-FMT2-12 | | | | |
| PULSE-FMT2-13 | | | | |
| PULSE-FMT2-14 | | | | |
| PULSE-FMT2-15 | | | | |

### Resumen de ejecución

- Total planificado: 15.
- Total ejecutado:
- Pasa:
- Falla:
- Bloqueado:
- Bugs registrados:
- Observaciones:

### Independencia de ejecución

Esta suite deberá ejecutarse únicamente cuando el archivo esté
fusionado en dev y por una persona distinta al autor de la
planificación.

El informe de ejecución se registrará en:

tests/reportes/ejecucion-formateador-prometheus.md

Las evidencias se almacenarán en:

tests/manuales/evidencias/formateador-prometheus/

Cada fallo confirmado deberá contar con un issue de tipo bug,
enlazado desde el informe sin utilizar Closes.

Este documento contiene exclusivamente la planificación.
No representa resultados reales ni pruebas ya ejecutadas.
