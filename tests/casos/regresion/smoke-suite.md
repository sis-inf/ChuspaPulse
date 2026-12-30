# Suite manual de smoke test para binario y servidor HTTP

## 1. Objetivo y alcance

Verificar rápidamente que ChuspaPulse puede compilarse, ejecutarse, recolectar métricas, iniciar su servidor HTTP, almacenar información en SQLite y finalizar correctamente.

La planificación se basa en la revisión de CMakeLists.txt, Dockerfile, src/main.cpp, pulso.toml y src/http/handler_metrics.cpp de la rama dev, correspondiente al commit 74190636d8a599a493fa662f50df2e27a4879229.

### Funcionalidades cubiertas

- Compilación limpia mediante CMake.
- Construcción de la imagen Docker oficial.
- Ejecución del binario en modo once.
- Arranque del agente en modo daemon.
- Disponibilidad del servidor HTTP en el puerto 8080.
- Recolección y exposición básica de métricas.
- Creación y lectura de la base de datos SQLite.
- Manejo de parámetros HTTP no soportados.
- Cierre limpio mediante SIGINT.

### Rutas HTTP cubiertas

- GET /health.
- GET /ready.
- GET /metrics.
- GET /metrics?extra=1.

### Fuera del alcance

- Pruebas exhaustivas de todos los colectores.
- Validación de todos los endpoints HTTP.
- Pruebas de carga, estrés y rendimiento.
- Persistencia después de recrear contenedores.
- Recarga de configuración mediante SIGHUP.
- Evaluación exhaustiva de alertas.
- Compilación nativa en Windows y macOS.
- Interfaces gráficas.

### Duración estimada

La verificación funcional debe completarse en aproximadamente 3 a 5 minutos por entorno, una vez construido el binario o la imagen.

La primera compilación y descarga de dependencias pueden requerir tiempo adicional según el equipo y la conexión a internet.

## 2. Entorno y precondiciones

### Requisitos

- Linux Ubuntu, Debian o WSL con distribución compatible.
- CMake 3.16 o superior.
- Compilador compatible con C++17.
- Git.
- Docker instalado y operativo.
- curl.
- sqlite3.
- Python 3 para comprobar respuestas JSON.
- Conexión a internet para descargar dependencias.
- Puerto 8080 disponible.
- Permisos para ejecutar Docker.
- Binario chuspapulse compilado mediante CMake.
- Suite de planificación previamente fusionada en dev.

Instalar las herramientas necesarias en Ubuntu o Debian:

```bash
sudo apt update
sudo apt install -y git cmake g++ libsqlite3-dev ca-certificates curl sqlite3 python3 iproute2
```

Docker debe estar instalado y configurado previamente.

### Registro del entorno

Registrar las salidas reales de:

```bash
cat /etc/os-release
uname -r
git --version
cmake --version
g++ --version
docker --version
curl --version
sqlite3 --version
python3 --version
```

Obtener el código actualizado:

```bash
git clone --branch dev https://github.com/sis-inf/ChuspaPulse.git ChuspaPulse-smoke
cd ChuspaPulse-smoke
git rev-parse HEAD
git status --short
```

Registrar el SHA completo del commit probado.

### Preparación del entorno

Ejecutar los comandos en Bash desde la raíz del repositorio.

```bash
export REPO="$(pwd)"
export SMOKE_DIR="$(mktemp -d /tmp/chuspapulse-smoke.XXXXXX)"
export BUILD_DIR="$SMOKE_DIR/build"
export BIN="$BUILD_DIR/bin/chuspapulse"
export BASE_URL="http://127.0.0.1:8080"
export IMAGE="chuspapulse:smoke-local"
export CONTAINER="chuspapulse-smoke-$$"

mkdir -p "$SMOKE_DIR/native"
mkdir -p "$SMOKE_DIR/docker"
```

Comprobar que el puerto 8080 está disponible:

```bash
ss -ltn | grep ':8080 '
```

No debe aparecer ningún servicio escuchando en ese puerto.

Utilizar un entorno aislado para las pruebas. No detener procesos ajenos ni utilizar bases de datos existentes.

### Funciones auxiliares

Registrar las cabeceras, cuerpo y código HTTP:

```bash
consultar() {
    local id="$1"
    local ruta="$2"
    local esperado="$3"
    local carpeta="$SMOKE_DIR/$MODO"
    local codigo

    codigo=$(curl -sS --max-time 5 \
        -D "$carpeta/$id.headers" \
        -o "$carpeta/$id.body" \
        -w '%{http_code}' \
        "$BASE_URL$ruta") || return 1

    cat "$carpeta/$id.headers"
    cat "$carpeta/$id.body"
    printf '\nHTTP obtenido: %s; esperado: %s\n' \
        "$codigo" "$esperado"

    test "$codigo" = "$esperado"
}
```

Esperar a que el servidor HTTP esté disponible:

```bash
esperar_http() {
    for intento in $(seq 1 30); do
        if curl -fsS --max-time 2 \
            "$BASE_URL/health" >/dev/null 2>&1; then
            return 0
        fi
        sleep 1
    done

    echo "Servidor HTTP no disponible"
    return 1
}
```

Esperar a que existan métricas almacenadas:

```bash
esperar_metricas() {
    for intento in $(seq 1 30); do
        if curl -fsS --max-time 2 \
            "$BASE_URL/metrics" >/dev/null 2>&1; then
            return 0
        fi
        sleep 1
    done

    echo "No se obtuvieron metricas"
    return 1
}
```

### Orden de ejecución

1. Ejecutar los casos 01 y 02 para preparar el binario y la imagen.
2. Ejecutar los casos 03 y 04 en Linux nativo.
3. Ejecutar el caso 09 inmediatamente después del arranque.
4. Ejecutar los casos 05, 06, 07, 08 y 10.
5. Ejecutar el caso 11 para detener el daemon nativo.
6. Repetir los casos 03 a 11 en Docker, siguiendo el mismo orden funcional.
7. Completar la plantilla de resultados.

Los entornos deben ejecutarse de forma secuencial para evitar conflictos en el puerto 8080.

Si una precondición falla, registrar el caso afectado y marcar como Bloqueado los casos dependientes que no puedan ejecutarse.

## 3. Casos de prueba

### PULSE-SMK-01 - Compilación limpia mediante CMake

**Tipo:** Válido.

**Escenario:** Compilar ChuspaPulse desde un directorio de construcción nuevo.

**Datos de entrada:** CMake, código fuente del commit registrado y BUILD_DIR.

**Pasos de ejecución:**

1. Comprobar que el directorio de compilación no existe:

   ```bash
   test ! -e "$BUILD_DIR"
   ```

2. Configurar el proyecto:

   ```bash
   cmake -S "$REPO" -B "$BUILD_DIR" \
       -DCMAKE_BUILD_TYPE=Release \
       -DBUILD_TESTS=OFF \
       -DCHUSPAPULSE_BUILD_TESTS=OFF
   ```

3. Compilar:

   ```bash
   cmake --build "$BUILD_DIR" --parallel
   ```

4. Comprobar la existencia del binario:

   ```bash
   test -x "$BIN"
   ls -l "$BIN"
   ```

5. Registrar las salidas y códigos de retorno.

**Resultado esperado:** CMake configura y compila correctamente con código 0. Existe el binario ejecutable en BUILD_DIR/bin/chuspapulse.

### PULSE-SMK-02 - Construcción de imagen Docker

**Tipo:** Válido.

**Escenario:** Construir una imagen utilizando el Dockerfile oficial.

**Datos de entrada:** Dockerfile del repositorio e imagen chuspapulse:smoke-local.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   docker build --no-cache -t "$IMAGE" -f Dockerfile .
   ```

2. Inspeccionar la imagen:

   ```bash
   docker image inspect "$IMAGE"
   ```

3. Verificar el binario:

   ```bash
   docker run --rm --entrypoint /bin/sh "$IMAGE" \
       -c 'test -x /usr/local/bin/chuspapulse'
   ```

4. Registrar los resultados.

**Resultado esperado:** La construcción finaliza con código 0. La imagen existe y contiene el binario ejecutable en /usr/local/bin/chuspapulse.

### PULSE-SMK-03 - Ejecución en modo once

**Tipo:** Válido.

**Escenario:** Obtener una única colección de métricas sin iniciar el daemon.

**Datos de entrada:** Argumento --once y formato JSON predeterminado.

**Pasos de ejecución:**

1. Para Linux nativo, ejecutar:

   ```bash
   export MODO=native

   (
       cd "$SMOKE_DIR/native"
       CHUSPAPULSE_OUTPUT_FORMAT=json "$BIN" --once
   ) > "$SMOKE_DIR/native/once.json" \
     2> "$SMOKE_DIR/native/once.log"

   echo "Codigo de salida: $?"
   ```

2. Para Docker, ejecutar durante la segunda fase:

   ```bash
   export MODO=docker

   docker run --rm \
       -e CHUSPAPULSE_OUTPUT_FORMAT=json \
       "$IMAGE" --once \
       > "$SMOKE_DIR/docker/once.json" \
       2> "$SMOKE_DIR/docker/once.log"

   echo "Codigo de salida: $?"
   ```

3. Validar el JSON correspondiente al entorno:

   ```bash
   python3 -m json.tool "$SMOKE_DIR/$MODO/once.json"
   ```

4. Comprobar que existe timestamp y que metricas contiene al menos un elemento:

   ```bash
   python3 -c 'import json,sys; d=json.load(open(sys.argv[1])); assert "timestamp" in d; assert isinstance(d["metricas"],list) and len(d["metricas"])>0; print("JSON valido")' \
       "$SMOKE_DIR/$MODO/once.json"
   ```

**Resultado esperado:** El proceso termina con código 0, imprime JSON válido con métricas y no permanece ejecutándose como daemon.

### PULSE-SMK-04 - Arranque del servidor HTTP

**Tipo:** Válido.

**Escenario:** Iniciar ChuspaPulse en modo daemon utilizando el puerto 8080.

**Datos de entrada:** Puerto 8080, intervalo de muestreo de 2 segundos y nivel de log info.

**Pasos de ejecución:**

1. Para Linux nativo, habilitar el control de trabajos de Bash y ejecutar:

   ```bash
   export MODO=native
   set -m

   CHUSPAPULSE_SERVIDOR_HOST=127.0.0.1 \
   CHUSPAPULSE_SERVIDOR_PUERTO=8080 \
   CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS=2 \
   CHUSPAPULSE_STORAGE_RUTA_DB="$SMOKE_DIR/native/chuspapulse.db" \
   CHUSPAPULSE_NIVEL_LOG=info \
   "$BIN" > "$SMOKE_DIR/native/daemon.log" 2>&1 &

   NATIVE_PID=$!
   echo "$NATIVE_PID"
   ```

2. Para Docker, ejecutar durante la segunda fase:

   ```bash
   export MODO=docker

   docker run -d --name "$CONTAINER" \
       -p 127.0.0.1:8080:8080 \
       -e CHUSPAPULSE_SERVIDOR_HOST=0.0.0.0 \
       -e CHUSPAPULSE_SERVIDOR_PUERTO=8080 \
       -e CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS=2 \
       -e CHUSPAPULSE_STORAGE_RUTA_DB=/data/chuspapulse.db \
       -e CHUSPAPULSE_NIVEL_LOG=info \
       "$IMAGE"
   ```

3. Ejecutar:

   ```bash
   esperar_http
   ss -ltn | grep ':8080 '
   ```

4. En Linux nativo comprobar:

   ```bash
   kill -0 "$NATIVE_PID"
   cat "$SMOKE_DIR/native/daemon.log"
   ```

5. En Docker comprobar:

   ```bash
   docker inspect -f '{{.State.Running}}' "$CONTAINER"
   docker port "$CONTAINER" 8080/tcp
   docker logs "$CONTAINER"
   ```

**Resultado esperado:** El agente permanece activo, escucha en el puerto 8080 y registra el inicio del servidor HTTP. La consulta de salud permite confirmar que el puerto es accesible.

### PULSE-SMK-05 - Verificación de health

**Tipo:** Válido.

**Escenario:** Consultar el estado general del servidor.

**Datos de entrada:** GET http://127.0.0.1:8080/health.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   consultar PULSE-SMK-05 /health 200
   ```

2. Validar el cuerpo:

   ```bash
   python3 -m json.tool \
       "$SMOKE_DIR/$MODO/PULSE-SMK-05.body"
   ```

3. Revisar las cabeceras y registrar la respuesta.

**Resultado esperado:** HTTP 200, Content-Type application/json y cuerpo JSON válido.

### PULSE-SMK-06 - Verificación de ready

**Tipo:** Válido.

**Escenario:** Confirmar que el almacenamiento y sampler están disponibles.

**Datos de entrada:** GET http://127.0.0.1:8080/ready.

**Pasos de ejecución:**

1. Confirmar que el daemon está activo.
2. Ejecutar:

   ```bash
   consultar PULSE-SMK-06 /ready 200
   ```

3. Validar el cuerpo:

   ```bash
   python3 -m json.tool \
       "$SMOKE_DIR/$MODO/PULSE-SMK-06.body"
   ```

4. Registrar el código HTTP y contenido.

**Resultado esperado:** HTTP 200 y JSON válido. El almacenamiento y sampler se encuentran disponibles.

### PULSE-SMK-07 - Verificación de metrics

**Tipo:** Válido.

**Escenario:** Consultar las métricas después del primer muestreo.

**Datos de entrada:** GET http://127.0.0.1:8080/metrics.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   esperar_metricas
   ```

2. Consultar:

   ```bash
   consultar PULSE-SMK-07 /metrics 200
   ```

3. Comprobar que el cuerpo no está vacío:

   ```bash
   test -s "$SMOKE_DIR/$MODO/PULSE-SMK-07.body"
   ```

4. Revisar las líneas de métricas y sus valores numéricos.

**Resultado esperado:** HTTP 200 y cuerpo no vacío con métricas en formato Prometheus. No deben aparecer errores internos HTTP 500.

### PULSE-SMK-08 - Existencia de la base de datos SQLite

**Tipo:** Válido.

**Escenario:** Comprobar que el daemon crea la base de datos y almacena snapshots.

**Datos de entrada:** Archivo chuspapulse.db y tabla snapshots.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   esperar_metricas
   ```

2. En Linux nativo comprobar:

   ```bash
   test -s "$SMOKE_DIR/native/chuspapulse.db"

   ls -l "$SMOKE_DIR/native/chuspapulse.db"

   sqlite3 -readonly "$SMOKE_DIR/native/chuspapulse.db" \
       'PRAGMA integrity_check;'

   sqlite3 -readonly "$SMOKE_DIR/native/chuspapulse.db" \
       'SELECT COUNT(*) FROM snapshots;'
   ```

3. En Docker comprobar la existencia del archivo:

   ```bash
   docker exec "$CONTAINER" \
       sh -c 'test -s /data/chuspapulse.db'

   docker exec "$CONTAINER" \
       ls -l /data/chuspapulse.db
   ```

4. Completar la verificación SQLite de Docker después del cierre limpio del caso 11:

   ```bash
   docker cp "$CONTAINER:/data/chuspapulse.db" \
       "$SMOKE_DIR/docker/chuspapulse.db"

   sqlite3 -readonly "$SMOKE_DIR/docker/chuspapulse.db" \
       'PRAGMA integrity_check;'

   sqlite3 -readonly "$SMOKE_DIR/docker/chuspapulse.db" \
       'SELECT COUNT(*) FROM snapshots;'
   ```

5. Registrar las salidas.

**Resultado esperado:** Existe un archivo SQLite no vacío en ambos entornos. La comprobación de integridad devuelve ok y la tabla snapshots contiene al menos un registro.

### PULSE-SMK-09 - Consulta de métricas durante el arranque

**Tipo:** Borde.

**Escenario:** Consultar /metrics inmediatamente después de que el servidor HTTP esté disponible.

**Datos de entrada:** GET /metrics antes o durante el primer ciclo de muestreo.

**Pasos de ejecución:**

1. Ejecutar inmediatamente después del caso 04:

   ```bash
   CODIGO=$(curl -sS --max-time 5 \
       -D "$SMOKE_DIR/$MODO/PULSE-SMK-09.headers" \
       -o "$SMOKE_DIR/$MODO/PULSE-SMK-09.body" \
       -w '%{http_code}' \
       "$BASE_URL/metrics")

   echo "HTTP: $CODIGO"
   cat "$SMOKE_DIR/$MODO/PULSE-SMK-09.body"
   ```

2. Si devuelve HTTP 503, verificar el mensaje:

   ```bash
   python3 -c 'import json,sys; d=json.load(open(sys.argv[1])); assert d["error"]=="no data available"; print(d)' \
       "$SMOKE_DIR/$MODO/PULSE-SMK-09.body"
   ```

3. Si devuelve HTTP 200, comprobar que el cuerpo contiene métricas:

   ```bash
   test -s "$SMOKE_DIR/$MODO/PULSE-SMK-09.body"
   ```

4. Esperar la disponibilidad de métricas:

   ```bash
   esperar_metricas
   ```

5. Consultar nuevamente:

   ```bash
   consultar PULSE-SMK-09-RECUPERACION /metrics 200
   ```

**Resultado esperado:** La primera respuesta puede ser HTTP 503 con el mensaje no data available si todavía no existen snapshots, o HTTP 200 con métricas si el primer muestreo ya terminó.

La consulta posterior debe devolver HTTP 200. Registrar cuál de los dos comportamientos iniciales se observó, sin simular un HTTP 503.

### PULSE-SMK-10 - Parámetro HTTP no soportado

**Tipo:** Inválido.

**Escenario:** Enviar un parámetro que no admite el endpoint /metrics.

**Datos de entrada:** GET /metrics?extra=1.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   consultar PULSE-SMK-10 '/metrics?extra=1' 400
   ```

2. Validar el mensaje de error:

   ```bash
   python3 -c 'import json,sys; d=json.load(open(sys.argv[1])); assert d["error"]=="parametros no soportados"; print(d)' \
       "$SMOKE_DIR/$MODO/PULSE-SMK-10.body"
   ```

3. Comprobar que el servicio sigue disponible:

   ```bash
   consultar PULSE-SMK-10-RECUPERACION /health 200
   ```

**Resultado esperado:** La solicitud inválida devuelve HTTP 400 con el mensaje parametros no soportados. El servidor permanece activo y /health devuelve HTTP 200.

### PULSE-SMK-11 - Cierre limpio mediante SIGINT

**Tipo:** Válido.

**Escenario:** Detener el agente mediante la señal SIGINT y comprobar que libera sus recursos.

**Datos de entrada:** PID del daemon nativo o nombre del contenedor iniciado en el caso 04.

**Pasos de ejecución:**

1. Confirmar que el servicio está activo:

   ```bash
   consultar PULSE-SMK-11-INICIO /health 200
   ```

2. Para Linux nativo enviar SIGINT:

   ```bash
   kill -INT "$NATIVE_PID"
   ```

3. Esperar hasta 30 segundos y comprobar la terminación:

   ```bash
   for intento in $(seq 1 30); do
       if ! kill -0 "$NATIVE_PID" 2>/dev/null; then
           break
       fi
       sleep 1
   done

   if kill -0 "$NATIVE_PID" 2>/dev/null; then
       echo "FALLO: el proceso no termino"
   else
       wait "$NATIVE_PID"
       echo "Codigo de salida: $?"
   fi
   ```

4. Para Docker enviar SIGINT:

   ```bash
   docker kill --signal=SIGINT "$CONTAINER"
   timeout 30s docker wait "$CONTAINER"

   docker inspect -f '{{.State.Running}} {{.State.ExitCode}}' \
       "$CONTAINER"
   ```

5. Obtener los logs:

   ```bash
   # Linux nativo
   cat "$SMOKE_DIR/native/daemon.log"

   # Docker
   docker logs "$CONTAINER" \
       > "$SMOKE_DIR/docker/daemon.log" 2>&1

   cat "$SMOKE_DIR/docker/daemon.log"
   ```

   Ejecutar únicamente los comandos correspondientes al entorno probado.

6. Buscar el mensaje de cierre:

   ```bash
   grep -F 'chuspapulse detenido correctamente.' \
       "$SMOKE_DIR/$MODO/daemon.log"
   ```

7. Comprobar que el servidor ya no responde:

   ```bash
   curl -sS --max-time 3 "$BASE_URL/health"
   echo "Codigo curl: $?"

   ss -ltn | grep ':8080 '
   ```

8. En Docker completar las consultas SQLite pendientes del caso 08 antes de eliminar el contenedor.

**Resultado esperado:** El agente recibe SIGINT, detiene el servidor HTTP y sampler, termina con código 0 y registra el mensaje chuspapulse detenido correctamente.

El contenedor queda detenido cuando corresponde. El puerto 8080 queda libre y curl no puede establecer conexión.

### Finalización

Conservar los archivos de evidencia antes de limpiar el entorno.

Después de completar las verificaciones SQLite, eliminar únicamente el contenedor creado para esta suite:

```bash
docker rm "$CONTAINER"
```

Si el cierre mediante SIGINT falla, registrar el fallo antes de realizar cualquier limpieza adicional.

No eliminar los archivos de SMOKE_DIR hasta completar el informe de ejecución.

## 4. Plantilla de registro de resultados

### Datos generales

- Ejecutor:
- Fecha:
- Sistema operativo:
- Kernel:
- Versión de Git:
- Versión de CMake:
- Versión del compilador:
- Versión de Docker:
- Versión de curl:
- Versión de SQLite:
- Versión de Python:
- Commit SHA probado:
- Duración de compilación:
- Duración de ejecución funcional:
- Observaciones:

### Instrucciones de registro

- Pasa: el resultado real coincide con el resultado esperado.
- Falla: existe una diferencia confirmada respecto al resultado esperado.
- Bloqueado: una precondición impide completar el caso.
- Registrar únicamente resultados reales.
- Para los casos 03 a 11, registrar los resultados de Linux nativo y Docker.
- Un caso ejecutado en ambos entornos solo pasa cuando ambos cumplen el resultado esperado.
- Adjuntar evidencia verificable mediante salidas de consola, respuestas HTTP o capturas.
- Abrir un issue de tipo bug por cada fallo confirmado.
- Enlazar cada bug en la columna correspondiente sin utilizar palabras clave de cierre.

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
| --- | --- | --- | --- | --- |
| PULSE-SMK-01 | | | | |
| PULSE-SMK-02 | | | | |
| PULSE-SMK-03 | | | | |
| PULSE-SMK-04 | | | | |
| PULSE-SMK-05 | | | | |
| PULSE-SMK-06 | | | | |
| PULSE-SMK-07 | | | | |
| PULSE-SMK-08 | | | | |
| PULSE-SMK-09 | | | | |
| PULSE-SMK-10 | | | | |
| PULSE-SMK-11 | | | | |

### Resumen de ejecución

- Total de casos planificados: 11.
- Casos ejecutados:
- Casos que pasan:
- Casos que fallan:
- Casos bloqueados:
- Bugs registrados:
- Conclusión:

La presente suite contiene únicamente la planificación. Su ejecución debe realizarse por una persona distinta al autor, después de que el archivo sea integrado en dev.
