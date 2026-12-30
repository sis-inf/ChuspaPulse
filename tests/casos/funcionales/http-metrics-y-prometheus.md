# Plan de pruebas manuales: endpoints HTTP `/metrics` y `/metrics/prometheus`

## 1. Objetivo y alcance

Verificar manualmente el comportamiento de los endpoints HTTP `GET /metrics` y `GET /metrics/prometheus` de ChuspaPulse.

Las pruebas cubren:

- Disponibilidad de los endpoints al iniciar la aplicación.
- Respuesta cuando todavía no existen snapshots almacenados.
- Respuestas después de que el sampler haya generado mediciones.
- Códigos HTTP y encabezados `Content-Type`.
- Estructura básica de la exposición en formato Prometheus.
- Rechazo de parámetros de consulta no soportados.
- Actualización de las mediciones después de dos ciclos del sampler.
- Registro y avance de timestamps en SQLite.
- Comportamiento ante solicitudes consecutivas.

Este plan verifica la integración HTTP y el acceso a los datos almacenados. No sustituye las pruebas específicas del formateador Prometheus.

**Consideración sobre timestamps:** las muestras que genera `FormatterPrometheus` no incluyen timestamps explícitos. La actualización temporal se comprobará consultando la columna `snapshots.timestamp` de SQLite. La respuesta HTTP se utilizará para verificar que se expone el estado más reciente.

## 2. Entorno y precondiciones

### 2.1. Entorno requerido

- Sistema operativo Linux Ubuntu/Debian o WSL, o un entorno Docker construido con el Dockerfile del repositorio.
- Repositorio ChuspaPulse actualizado con la rama `dev` que contiene los cambios que se desean probar.
- Compilador y herramientas de CMake necesarias para construir el proyecto.
- Binario `chuspapulse` compilado.
- `curl` instalado.
- `sqlite3` instalado.

### 2.2. Preparación

1. Obtener el código actualizado de la rama `dev`.
2. Compilar el proyecto utilizando CMake.
3. Identificar la configuración del servidor HTTP: dirección, puerto e intervalo de muestreo.
4. Identificar la ruta del archivo SQLite configurado para almacenar los snapshots.
5. Iniciar ChuspaPulse y comprobar que el servidor HTTP está escuchando.
6. Tener disponible una terminal adicional para ejecutar las solicitudes HTTP y las consultas SQLite.

Ejemplo de compilación:

```bash
cmake -S . -B build
cmake --build build -j
```

Los ejemplos siguientes utilizan `http://127.0.0.1:8080` como dirección base y `chuspapulse.db` como ruta ilustrativa de la base de datos. Si la configuración del entorno utiliza otros valores, deben sustituirse antes de ejecutar las pruebas.

Definir las variables de trabajo:

```bash
BASE_URL="http://127.0.0.1:8080"
DB_PATH="chuspapulse.db"
```

Comprobar las herramientas:

```bash
curl --version
sqlite3 --version
```

Comprobar la estructura de la base de datos:

```bash
sqlite3 "$DB_PATH" ".schema snapshots"
```

Consulta para revisar los snapshots almacenados:

```bash
sqlite3 -header -column "$DB_PATH" \
"SELECT timestamp, cpu_usage, memory_used, disk_used
 FROM snapshots
 ORDER BY timestamp DESC
 LIMIT 5;"
```

## 3. Casos de prueba

### PULSE-HTTP2-01 — Consulta inmediata después del inicio

- **Tipo:** Borde
- **Escenario:** Consultar los endpoints inmediatamente después de iniciar el servidor, antes de que necesariamente exista un snapshot.
- **Entrada concreta:** Solicitudes GET sin parámetros a `/metrics` y `/metrics/prometheus`.
- **Pasos:**
  1. Iniciar ChuspaPulse utilizando una base de datos nueva o sin snapshots.
  2. Realizar una solicitud a `/metrics` tan pronto como el servidor acepte conexiones.
  3. Realizar una solicitud a `/metrics/prometheus`.
  4. Registrar los códigos HTTP, encabezados y cuerpos recibidos.
- **Resultado esperado:**
  - Si todavía no existe un snapshot, `/metrics` responde `503` con un error JSON que indica `no data available`.
  - En esa misma condición, `/metrics/prometheus` responde `200`, con cuerpo vacío y tipo de contenido Prometheus.
  - Si el sampler ya generó un snapshot antes de las solicitudes, ambos endpoints pueden responder `200` con las métricas disponibles.
  - No deben producirse cierres inesperados ni errores de conexión atribuibles al servidor.

### PULSE-HTTP2-02 — Consulta después del primer muestreo

- **Tipo:** Válido
- **Escenario:** Consultar ambos endpoints después de que el sampler haya almacenado al menos un snapshot.
- **Entrada concreta:** GET sin parámetros a `/metrics` y `/metrics/prometheus`.
- **Pasos:**
  1. Esperar a que se complete al menos un ciclo del sampler.
  2. Consultar la tabla `snapshots` para confirmar que existe un registro.
  3. Ejecutar `curl -i "$BASE_URL/metrics"`.
  4. Ejecutar `curl -i "$BASE_URL/metrics/prometheus"`.
- **Resultado esperado:**
  - Ambos endpoints responden con código `200`.
  - Ambos devuelven contenido de métricas en formato Prometheus.
  - No se devuelve el error `no data available`.

### PULSE-HTTP2-03 — Content-Type de `/metrics`

- **Tipo:** Válido
- **Escenario:** Verificar el encabezado HTTP del endpoint `/metrics`.
- **Entrada concreta:** GET a `/metrics` sin parámetros.
- **Pasos:**
  1. Esperar a que exista al menos un snapshot.
  2. Ejecutar:

     ```bash
     curl -sS -D - -o /dev/null "$BASE_URL/metrics"
     ```

  3. Revisar el encabezado `Content-Type`.
- **Resultado esperado:**
  - La respuesta exitosa utiliza el tipo de contenido Prometheus `text/plain; version=0.0.4`.
  - No se devuelve `application/json` cuando la solicitud termina correctamente.

### PULSE-HTTP2-04 — Content-Type de `/metrics/prometheus`

- **Tipo:** Válido
- **Escenario:** Verificar el encabezado HTTP del endpoint `/metrics/prometheus`.
- **Entrada concreta:** GET a `/metrics/prometheus` sin parámetros.
- **Pasos:**
  1. Ejecutar:

     ```bash
     curl -sS -D - -o /dev/null "$BASE_URL/metrics/prometheus"
     ```

  2. Revisar el encabezado `Content-Type`.
- **Resultado esperado:**
  - La respuesta utiliza `text/plain; version=0.0.4`.
  - El tipo de contenido se conserva incluso cuando el cuerpo está vacío por no existir snapshots.

### PULSE-HTTP2-05 — Formato válido de la respuesta Prometheus

- **Tipo:** Válido
- **Escenario:** Comprobar que `/metrics/prometheus` entrega una exposición de métricas con estructura reconocible.
- **Entrada concreta:** GET a `/metrics/prometheus` sin parámetros, con snapshots disponibles.
- **Pasos:**
  1. Ejecutar:

     ```bash
     curl -sS "$BASE_URL/metrics/prometheus"
     ```

  2. Guardar la respuesta en un archivo:

     ```bash
     curl -sS "$BASE_URL/metrics/prometheus" \
       -o /tmp/chuspapulse-metrics.prom
     ```

  3. Revisar el archivo y localizar las líneas `# HELP`, `# TYPE` y las muestras.
- **Resultado esperado:**
  - La respuesta contiene las declaraciones `# HELP` y `# TYPE` para las métricas disponibles.
  - Las muestras contienen nombres de métricas normalizados con el prefijo `chuspapulse_`.
  - Los valores se presentan en una línea de exposición Prometheus.
  - No se incluyen mensajes de error JSON en una respuesta exitosa.

### PULSE-HTTP2-06 — Rechazo de un parámetro no soportado en `/metrics`

- **Tipo:** Inválido
- **Escenario:** Enviar un parámetro de consulta no soportado al endpoint `/metrics`.
- **Entrada concreta:** `/metrics?foo=bar`.
- **Pasos:**
  1. Ejecutar:

     ```bash
     curl -i "$BASE_URL/metrics?foo=bar"
     ```

  2. Revisar el código HTTP y el cuerpo de la respuesta.
- **Resultado esperado:**
  - El servidor responde con código `400`.
  - El cuerpo contiene un error JSON indicando `parametros no soportados`.
  - No se entrega una exposición de métricas como si la solicitud fuera válida.

### PULSE-HTTP2-07 — Rechazo de múltiples parámetros en `/metrics/prometheus`

- **Tipo:** Inválido
- **Escenario:** Enviar más de un parámetro de consulta no soportado.
- **Entrada concreta:** `/metrics/prometheus?foo=bar&baz=qux`.
- **Pasos:**
  1. Ejecutar:

     ```bash
     curl -i "$BASE_URL/metrics/prometheus?foo=bar&baz=qux"
     ```

  2. Revisar el código HTTP y el cuerpo de la respuesta.
- **Resultado esperado:**
  - El servidor responde con código `400`.
  - El cuerpo contiene un error JSON indicando `parametros no soportados`.
  - La solicitud no se procesa como una consulta válida de métricas.

### PULSE-HTTP2-08 — Rechazo de parámetros repetidos

- **Tipo:** Inválido
- **Escenario:** Enviar un mismo parámetro varias veces.
- **Entrada concreta:** `/metrics?foo=bar&foo=baz`.
- **Pasos:**
  1. Ejecutar:

     ```bash
     curl -i "$BASE_URL/metrics?foo=bar&foo=baz"
     ```

  2. Revisar la respuesta HTTP.
- **Resultado esperado:**
  - El servidor responde con código `400`.
  - El cuerpo informa que los parámetros no están soportados.
  - No se devuelve una respuesta exitosa con métricas.

### PULSE-HTTP2-09 — Actualización después de dos ciclos del sampler

- **Tipo:** Válido
- **Escenario:** Comprobar que se almacenan nuevos snapshots y que el endpoint expone el estado más reciente después de dos ciclos adicionales del sampler.
- **Entrada concreta:** Solicitudes GET a `/metrics` y `/metrics/prometheus`, junto con consultas a la tabla SQLite `snapshots`.
- **Pasos:**
  1. Esperar a que exista al menos un snapshot.
  2. Registrar el timestamp más reciente:

     ```bash
     sqlite3 "$DB_PATH" \
       "SELECT MAX(timestamp) FROM snapshots;"
     ```

  3. Registrar también los valores actuales de las métricas:

     ```bash
     sqlite3 -header -column "$DB_PATH" \
       "SELECT timestamp, cpu_usage, memory_used, disk_used
        FROM snapshots
        ORDER BY timestamp DESC
        LIMIT 1;"
     ```

  4. Esperar al menos dos intervalos completos de muestreo, más un pequeño margen para la ejecución del sampler. Si el intervalo configurado es de 10 segundos, esperar aproximadamente 22 segundos.
  5. Consultar nuevamente el timestamp:

     ```bash
     sqlite3 "$DB_PATH" \
       "SELECT MAX(timestamp) FROM snapshots;"
     ```

  6. Consultar los últimos registros:

     ```bash
     sqlite3 -header -column "$DB_PATH" \
       "SELECT timestamp, cpu_usage, memory_used, disk_used
        FROM snapshots
        ORDER BY timestamp DESC
        LIMIT 5;"
     ```

  7. Consultar ambos endpoints:

     ```bash
     curl -sS "$BASE_URL/metrics"
     curl -sS "$BASE_URL/metrics/prometheus"
     ```

  8. Comparar las métricas expuestas con los valores del snapshot más reciente almacenado.
- **Resultado esperado:**
  - Se registran nuevos snapshots después de los ciclos adicionales.
  - El timestamp máximo de SQLite avanza respecto al registrado inicialmente.
  - Los timestamps corresponden a los nuevos muestreos.
  - Ambos endpoints responden con código `200`.
  - Las respuestas exponen el estado más reciente almacenado.
  - No se exige que todos los valores numéricos cambien: algunas métricas pueden conservar el mismo valor entre ciclos.
  - No se espera encontrar timestamps explícitos al final de las muestras Prometheus, porque el formateador actual no los incluye.

### PULSE-HTTP2-10 — Solicitudes consecutivas a `/metrics`

- **Tipo:** Válido
- **Escenario:** Verificar que el endpoint `/metrics` soporta varias solicitudes consecutivas.
- **Entrada concreta:** Tres solicitudes GET consecutivas sin parámetros.
- **Pasos:**
  1. Ejecutar:

     ```bash
     for i in 1 2 3; do
       echo "Solicitud $i"
       curl -sS -o /tmp/metrics-$i.txt \
         -w "HTTP %{http_code}\n" \
         "$BASE_URL/metrics"
     done
     ```

  2. Revisar los códigos HTTP.
  3. Revisar los archivos de respuesta.
- **Resultado esperado:**
  - Las tres solicitudes responden con código `200`, siempre que existan snapshots.
  - Las respuestas contienen métricas en formato Prometheus.
  - No se producen errores internos ni interrupciones del servidor.

### PULSE-HTTP2-11 — Solicitudes consecutivas a `/metrics/prometheus`

- **Tipo:** Válido
- **Escenario:** Verificar que el endpoint `/metrics/prometheus` permite consultas repetidas.
- **Entrada concreta:** Tres solicitudes GET consecutivas sin parámetros.
- **Pasos:**
  1. Ejecutar:

     ```bash
     for i in 1 2 3; do
       echo "Solicitud $i"
       curl -sS -o /tmp/prometheus-$i.txt \
         -w "HTTP %{http_code}\n" \
         "$BASE_URL/metrics/prometheus"
     done
     ```

  2. Revisar los códigos HTTP.
  3. Comparar las respuestas obtenidas.
- **Resultado esperado:**
  - Las tres solicitudes responden con código `200`.
  - Las respuestas mantienen el formato Prometheus.
  - El servidor continúa disponible después de las solicitudes consecutivas.

### PULSE-HTTP2-12 — Respuesta de `/metrics/prometheus` sin snapshots

- **Tipo:** Borde
- **Escenario:** Comprobar el comportamiento del endpoint cuando la base de datos no contiene snapshots.
- **Entrada concreta:** GET a `/metrics/prometheus` con la tabla `snapshots` vacía.
- **Pasos:**
  1. Preparar una base de datos de prueba sin registros en `snapshots`.
  2. Iniciar ChuspaPulse con esa base de datos.
  3. Ejecutar:

     ```bash
     curl -i "$BASE_URL/metrics/prometheus"
     ```

  4. Revisar el código HTTP, el encabezado y el cuerpo.
- **Resultado esperado:**
  - El servidor responde con código `200`.
  - El encabezado indica `text/plain; version=0.0.4`.
  - El cuerpo de la respuesta está vacío.
  - No se devuelve un error JSON por ausencia de snapshots.

## 4. Registro de resultados

Registrar cada caso después de ejecutarlo. No marcar una prueba como aprobada sin evidencia verificable.

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-HTTP2-01 | | | | |
| PULSE-HTTP2-02 | | | | |
| PULSE-HTTP2-03 | | | | |
| PULSE-HTTP2-04 | | | | |
| PULSE-HTTP2-05 | | | | |
| PULSE-HTTP2-06 | | | | |
| PULSE-HTTP2-07 | | | | |
| PULSE-HTTP2-08 | | | | |
| PULSE-HTTP2-09 | | | | |
| PULSE-HTTP2-10 | | | | |
| PULSE-HTTP2-11 | | | | |
| PULSE-HTTP2-12 | | | | |

### 4.1. Criterios para registrar el estado

- **Pasa:** el resultado real coincide con el resultado esperado y existe evidencia.
- **Falla:** el resultado real no coincide con el esperado y se puede reproducir.
- **Bloqueado:** no fue posible ejecutar el caso por una dependencia, configuración o problema del entorno.

### 4.2. Evidencias

Guardar las evidencias de ejecución en el directorio:

```text
tests/manuales/evidencias/http-metrics-y-prometheus/
```

Se aceptan como evidencia:

- Salidas reales de `curl` que incluyan código HTTP, encabezados y cuerpo.
- Consultas SQLite que permitan verificar los snapshots y sus timestamps.
- Capturas de terminal cuando ayuden a documentar el resultado.
- Registros relevantes de la aplicación.

Si se confirma un defecto, crear un issue de tipo `bug` independiente y registrar su número en la columna `Bug (#)`.

### 4.3. Datos generales de la ejecución

Registrar junto con los resultados:

- Sistema operativo y versión.
- Versión de CMake.
- Versión del compilador.
- Versión de curl.
- Versión de SQLite.
- Commit SHA de ChuspaPulse probado.
- Dirección y puerto HTTP utilizados.
- Intervalo de muestreo configurado.
- Ruta de la base de datos utilizada.
- Fecha de ejecución.
- Persona que ejecutó las pruebas.