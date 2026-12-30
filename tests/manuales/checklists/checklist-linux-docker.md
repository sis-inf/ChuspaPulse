# Checklist ejecutable de verificación en Linux y Docker

## 1. Objetivo y alcance

Validar el funcionamiento de ChuspaPulse en una instalación nativa Linux y en un contenedor construido con el Dockerfile oficial del repositorio.

La planificación se basa en Dockerfile, README.md, src/main.cpp, los handlers HTTP, la configuración y el esquema SQLite de dev, revisados en el commit c085314b2b9b646b266bdcecbf88ba8685d6a3de.

### Funcionalidades cubiertas

- Configuración y compilación nativa mediante CMake.
- Construcción de la imagen Docker oficial.
- Ejecución en modo once y modo daemon.
- Ejecución del contenedor con usuario no-root chuspapulse.
- Directorio de trabajo /data.
- Publicación del puerto mediante -p 8080:8080.
- Persistencia de snapshots y esquema SQLite en un volumen montado.
- Conservación de datos después de recrear el contenedor.
- Respuestas HTTP y validación de parámetros.
- Legibilidad de los logs de ejecución.

### Rutas HTTP cubiertas

Todas las rutas utilizan el método GET:

- /health
- /ready
- /version
- /config
- /alerts
- /metrics
- /metrics/history
- /metrics/prometheus
- /alerts/history
- /processes/top

### Fuera del alcance

- Compilación nativa en Windows y macOS.
- Pruebas de rendimiento, estrés y concurrencia.
- Despliegues en Kubernetes.
- Validación exhaustiva de sensores físicos.
- Pruebas unitarias y cobertura de código.
- Validación exhaustiva de los formatos CSV y texto.
- Interfaces gráficas, ya que esta suite utiliza CLI y HTTP.

## 2. Entorno y precondiciones

### Entorno requerido

- Ubuntu, Debian o WSL con distribución Linux compatible.
- Kernel Linux 5.4 o superior.
- Compilador compatible con C++17.
- CMake 3.16 o superior.
- Git y conexión a internet para descargar dependencias.
- Docker operativo para construir y ejecutar el contenedor.
- curl y sqlite3 instalados en el sistema anfitrión.
- Python 3 para validar respuestas JSON.
- Puerto 8080 disponible.
- Permisos para ejecutar Docker.
- Espacio disponible para compilación, imagen y almacenamiento.
- Archivo de planificación fusionado previamente en dev.

Instalar las herramientas necesarias en Ubuntu o Debian:

```bash
sudo apt update
sudo apt install -y git cmake g++ libsqlite3-dev ca-certificates curl sqlite3 python3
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
docker info
curl --version
sqlite3 --version
python3 --version
```

Obtener una copia actualizada del repositorio:

```bash
git clone --branch dev https://github.com/sis-inf/ChuspaPulse.git ChuspaPulse-checklist
cd ChuspaPulse-checklist
git rev-parse HEAD
git status --short
```

Registrar el SHA completo probado.

### Preparación de variables

Ejecutar los casos desde Bash y desde la raíz del repositorio. Mantener las variables en la misma sesión.

```bash
export REPO="$(pwd)"
export QA_DIR="$(mktemp -d /tmp/chuspapulse-qa.XXXXXX)"
export BIN="$REPO/build/bin/chuspapulse"
export BASE_URL="http://127.0.0.1:8080"
export IMAGE="chuspapulse:checklist-linux-docker"
export CONTAINER="chuspapulse-checklist"
export VOLUME="chuspapulse-checklist-data"

mkdir -p "$QA_DIR/native"
mkdir -p "$QA_DIR/docker"
```

Los nombres del contenedor y volumen deben estar disponibles. Si existen recursos con esos nombres, no eliminarlos sin comprobar su procedencia.

Verificar que el puerto 8080 no esté ocupado:

```bash
ss -ltn | grep ':8080 '
```

No debe existir un servicio escuchando en dicho puerto.

Realizar las pruebas en un entorno aislado, sin exponer el servicio a redes públicas.

### Funciones auxiliares

Utilizar esta función para esperar a que el servicio esté disponible y tenga métricas:

```bash
esperar_servicio() {
    for intento in $(seq 1 60); do
        if curl -fsS --max-time 2 "$BASE_URL/ready" >/dev/null 2>&1 &&
           curl -fsS --max-time 2 "$BASE_URL/metrics" >/dev/null 2>&1; then
            return 0
        fi
        sleep 1
    done
    echo "El servicio no estuvo listo dentro del plazo"
    return 1
}
```

Utilizar esta función para registrar cabeceras, cuerpo y código HTTP:

```bash
consultar() {
    local id="$1"
    local ruta="$2"
    local esperado="$3"
    local carpeta="$QA_DIR/$MODO"
    local codigo

    codigo=$(curl -sS --max-time 10 \
        -D "$carpeta/$id.headers" \
        -o "$carpeta/$id.body" \
        -w '%{http_code}' \
        "$BASE_URL$ruta") || return 1

    cat "$carpeta/$id.headers"
    cat "$carpeta/$id.body"
    printf '\nHTTP obtenido: %s; esperado: %s\n' "$codigo" "$esperado"
    test "$codigo" = "$esperado"
}
```

Los casos HTTP 08 a 17 y 21 a 24 deben ejecutarse tanto en Linux nativo como en Docker.

Ejecutar primero los casos 01 a 03, luego los casos HTTP con MODO=native. Detener el daemon nativo antes de iniciar el contenedor.

Después ejecutar los casos 04 a 07, repetir los casos HTTP con MODO=docker y finalizar con los casos 18 a 20.

No continuar con casos dependientes si una precondición falla. Registrarlos como Bloqueado cuando corresponda.

## 3. Casos de prueba

### PULSE-CHK-LNX-01 - Compilación nativa

**Tipo:** Válido.

**Escenario:** Configurar y compilar ChuspaPulse en Linux.

**Datos de entrada:** CMake, directorio build y código fuente del commit registrado.

**Pasos de ejecución:**

1. Ejecutar `cmake -S . -B build`.
2. Ejecutar `cmake --build build --parallel`.
3. Ejecutar `test -x "$BIN"`.
4. Registrar las salidas y códigos de retorno.

**Resultado esperado:** La configuración y compilación terminan con código 0. Existe el binario ejecutable build/bin/chuspapulse.

### PULSE-CHK-LNX-02 - Ejecución nativa en modo once

**Tipo:** Válido.

**Escenario:** Obtener una única lectura de métricas en JSON.

**Datos de entrada:** Argumentos --once --format json.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   "$BIN" --once --format json \
       > "$QA_DIR/native/once.json" \
       2> "$QA_DIR/native/once.log"
   echo $?
   ```

2. Validar el JSON:

   ```bash
   python3 -m json.tool "$QA_DIR/native/once.json"
   ```

3. Comprobar que existe timestamp y que metricas contiene elementos con nombre, valor, unidad y timestamp.

**Resultado esperado:** Código de salida 0, JSON válido y al menos una métrica. El proceso termina sin permanecer como daemon.

### PULSE-CHK-LNX-03 - Ejecución nativa en modo daemon

**Tipo:** Válido.

**Escenario:** Iniciar el agente con almacenamiento aislado y API HTTP.

**Datos de entrada:** Host 0.0.0.0, puerto 8080, intervalo de 2 segundos y base de datos temporal.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   CHUSPAPULSE_SERVIDOR_HOST=0.0.0.0 \
   CHUSPAPULSE_SERVIDOR_PUERTO=8080 \
   CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS=2 \
   CHUSPAPULSE_STORAGE_RUTA_DB="$QA_DIR/native/chuspapulse.db" \
   CHUSPAPULSE_NIVEL_LOG=info \
   "$BIN" > "$QA_DIR/native/daemon.log" 2>&1 &

   NATIVE_PID=$!
   export MODO=native
   ```

2. Ejecutar `esperar_servicio`.
3. Ejecutar `kill -0 "$NATIVE_PID"`.
4. Consultar la base de datos:

   ```bash
   sqlite3 "$QA_DIR/native/chuspapulse.db" \
       'SELECT COUNT(*) FROM snapshots;'
   ```

5. Ejecutar los casos HTTP 08 a 17 y 21 a 24.
6. Detener el proceso antes de continuar con Docker:

   ```bash
   kill -TERM "$NATIVE_PID"
   wait "$NATIVE_PID"
   echo $?
   ```

**Resultado esperado:** El proceso permanece activo durante las consultas, la API responde y SQLite contiene al menos un snapshot. El cierre mediante SIGTERM termina correctamente con código 0.

### PULSE-CHK-LNX-04 - Construcción de imagen Docker

**Tipo:** Válido.

**Escenario:** Construir la imagen utilizando el Dockerfile oficial.

**Datos de entrada:** Dockerfile del repositorio e imagen chuspapulse:checklist-linux-docker.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   docker build -t "$IMAGE" -f Dockerfile .
   ```

2. Ejecutar `docker image inspect "$IMAGE"`.
3. Comprobar el ejecutable:

   ```bash
   docker run --rm --entrypoint /bin/sh "$IMAGE" \
       -c 'test -x /usr/local/bin/chuspapulse'
   ```

**Resultado esperado:** La construcción finaliza con código 0, la imagen existe y contiene el binario ejecutable en /usr/local/bin/chuspapulse.

### PULSE-CHK-LNX-05 - Ejecución del contenedor

**Tipo:** Válido.

**Escenario:** Iniciar el contenedor oficial en modo daemon con volumen persistente.

**Datos de entrada:** Puerto 8080, intervalo de 2 segundos, volumen chuspapulse-checklist-data y ruta /data/chuspapulse.db.

**Pasos de ejecución:**

1. Confirmar que el daemon nativo está detenido.
2. Crear el volumen:

   ```bash
   docker volume create "$VOLUME"
   ```

3. Ejecutar:

   ```bash
   docker run -d --name "$CONTAINER" \
       -p 8080:8080 \
       -v "$VOLUME:/data" \
       -e CHUSPAPULSE_SERVIDOR_HOST=0.0.0.0 \
       -e CHUSPAPULSE_SERVIDOR_PUERTO=8080 \
       -e CHUSPAPULSE_SAMPLER_INTERVALO_SEGUNDOS=2 \
       -e CHUSPAPULSE_STORAGE_RUTA_DB=/data/chuspapulse.db \
       -e CHUSPAPULSE_NIVEL_LOG=info \
       "$IMAGE"
   ```

4. Ejecutar:

   ```bash
   export MODO=docker
   docker inspect -f '{{.State.Running}}' "$CONTAINER"
   esperar_servicio
   ```

**Resultado esperado:** El contenedor permanece activo, inspect devuelve true y el servicio responde correctamente.

### PULSE-CHK-LNX-06 - Usuario no-root y directorio de trabajo

**Tipo:** Válido.

**Escenario:** Verificar las restricciones de ejecución del Dockerfile.

**Datos de entrada:** Usuario chuspapulse y directorio /data.

**Pasos de ejecución:**

1. Ejecutar `docker exec "$CONTAINER" id -un`.
2. Ejecutar `docker exec "$CONTAINER" id -u`.
3. Ejecutar `docker exec "$CONTAINER" pwd`.
4. Ejecutar:

   ```bash
   docker exec "$CONTAINER" sh -c \
       'test -w /data && test -f /data/chuspapulse.db'
   ```

5. Verificar el usuario configurado:

   ```bash
   docker inspect -f '{{.Config.User}}' "$CONTAINER"
   ```

**Resultado esperado:** El usuario es chuspapulse, su UID es distinto de 0, el directorio de trabajo es /data y existe una base de datos en un directorio escribible.

### PULSE-CHK-LNX-07 - Publicación del puerto HTTP

**Tipo:** Válido.

**Escenario:** Acceder al servicio desde el anfitrión mediante el puerto publicado.

**Datos de entrada:** Mapeo -p 8080:8080.

**Pasos de ejecución:**

1. Ejecutar `docker port "$CONTAINER" 8080/tcp`.
2. Ejecutar `consultar PULSE-CHK-LNX-07 /health 200`.
3. Registrar el mapeo y la respuesta HTTP.

**Resultado esperado:** Docker publica el puerto 8080 del contenedor en el puerto 8080 del anfitrión y la consulta devuelve HTTP 200.

### PULSE-CHK-LNX-08 - Endpoint health

**Tipo:** Válido.

**Escenario:** Consultar el estado general del agente.

**Datos de entrada:** GET /health.

**Pasos de ejecución:**

1. Ejecutar `consultar PULSE-CHK-LNX-08 /health 200`.
2. Validar el cuerpo:

   ```bash
   python3 -m json.tool "$QA_DIR/$MODO/PULSE-CHK-LNX-08.body"
   ```

3. Registrar cabeceras y contenido.

**Resultado esperado:** HTTP 200, Content-Type application/json y cuerpo JSON válido.

### PULSE-CHK-LNX-09 - Endpoint ready

**Tipo:** Válido.

**Escenario:** Consultar la disponibilidad del almacenamiento y sampler.

**Datos de entrada:** GET /ready con el daemon activo.

**Pasos de ejecución:**

1. Ejecutar `esperar_servicio`.
2. Ejecutar `consultar PULSE-CHK-LNX-09 /ready 200`.
3. Validar el cuerpo con:

   ```bash
   python3 -m json.tool "$QA_DIR/$MODO/PULSE-CHK-LNX-09.body"
   ```

**Resultado esperado:** HTTP 200 y respuesta JSON válida. El almacenamiento y sampler están disponibles.

### PULSE-CHK-LNX-10 - Endpoint version

**Tipo:** Válido.

**Escenario:** Consultar la versión del agente.

**Datos de entrada:** GET /version sin parámetros.

**Pasos de ejecución:**

1. Ejecutar `consultar PULSE-CHK-LNX-10 /version 200`.
2. Ejecutar:

   ```bash
   python3 -m json.tool "$QA_DIR/$MODO/PULSE-CHK-LNX-10.body"
   ```

3. Comparar la versión informada con la versión del código probado.

**Resultado esperado:** HTTP 200, JSON válido e información de versión correspondiente al agente compilado.

### PULSE-CHK-LNX-11 - Endpoint config

**Tipo:** Válido.

**Escenario:** Consultar la configuración activa.

**Datos de entrada:** GET /config, puerto 8080 e intervalo de 2 segundos.

**Pasos de ejecución:**

1. Ejecutar `consultar PULSE-CHK-LNX-11 /config 200`.
2. Ejecutar:

   ```bash
   python3 -m json.tool "$QA_DIR/$MODO/PULSE-CHK-LNX-11.body"
   ```

3. Comparar los valores informados con los utilizados al iniciar el daemon.

**Resultado esperado:** HTTP 200 y JSON válido. Los valores de configuración expuestos coinciden con el entorno de prueba.

### PULSE-CHK-LNX-12 - Endpoint alerts

**Tipo:** Válido.

**Escenario:** Consultar el estado de las alertas.

**Datos de entrada:** GET /alerts sin parámetros.

**Pasos de ejecución:**

1. Ejecutar `consultar PULSE-CHK-LNX-12 /alerts 200`.
2. Ejecutar:

   ```bash
   python3 -m json.tool "$QA_DIR/$MODO/PULSE-CHK-LNX-12.body"
   ```

3. Registrar la respuesta.

**Resultado esperado:** HTTP 200 y JSON válido con información de alertas. No se exige que existan alertas disparadas.

### PULSE-CHK-LNX-13 - Endpoint metrics

**Tipo:** Válido.

**Escenario:** Consultar el último snapshot en formato Prometheus.

**Datos de entrada:** GET /metrics sin parámetros.

**Pasos de ejecución:**

1. Ejecutar `esperar_servicio`.
2. Ejecutar `consultar PULSE-CHK-LNX-13 /metrics 200`.
3. Ejecutar:

   ```bash
   test -s "$QA_DIR/$MODO/PULSE-CHK-LNX-13.body"
   ```

4. Revisar las líneas de métricas y sus valores numéricos.

**Resultado esperado:** HTTP 200, cuerpo no vacío y métricas en formato Prometheus. Un HTTP 503 antes del primer snapshot no constituye por sí solo un fallo.

### PULSE-CHK-LNX-14 - Endpoint metrics/history

**Tipo:** Válido.

**Escenario:** Consultar el historial de snapshots.

**Datos de entrada:** GET /metrics/history?desde=0&hasta=0&limite=10.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   consultar PULSE-CHK-LNX-14 \
       '/metrics/history?desde=0&hasta=0&limite=10' 200
   ```

2. Validar el cuerpo:

   ```bash
   python3 -m json.tool "$QA_DIR/$MODO/PULSE-CHK-LNX-14.body"
   ```

3. Comprobar que se devuelven como máximo 10 snapshots.

**Resultado esperado:** HTTP 200, historial JSON válido y cantidad de snapshots dentro del límite solicitado.

### PULSE-CHK-LNX-15 - Endpoint metrics/prometheus

**Tipo:** Válido.

**Escenario:** Exportar el último snapshot en formato Prometheus.

**Datos de entrada:** GET /metrics/prometheus.

**Pasos de ejecución:**

1. Ejecutar `esperar_servicio`.
2. Ejecutar:

   ```bash
   consultar PULSE-CHK-LNX-15 /metrics/prometheus 200
   ```

3. Ejecutar:

   ```bash
   test -s "$QA_DIR/$MODO/PULSE-CHK-LNX-15.body"
   ```

4. Revisar el contenido y las cabeceras.

**Resultado esperado:** HTTP 200 y métricas legibles en formato Prometheus después de obtener snapshots. Sin snapshots, el endpoint puede responder 200 con cuerpo vacío.

### PULSE-CHK-LNX-16 - Endpoint alerts/history

**Tipo:** Válido.

**Escenario:** Consultar el historial persistido de alertas.

**Datos de entrada:** GET /alerts/history?limite=10&offset=0.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   consultar PULSE-CHK-LNX-16 \
       '/alerts/history?limite=10&offset=0' 200
   ```

2. Validar el arreglo:

   ```bash
   python3 -c 'import json,sys; d=json.load(open(sys.argv[1])); assert isinstance(d,list) and len(d)<=10; print(d)' \
       "$QA_DIR/$MODO/PULSE-CHK-LNX-16.body"
   ```

3. Si existen alertas, comprobar su orden descendente por timestamp.

**Resultado esperado:** HTTP 200 y arreglo JSON con un máximo de 10 alertas. Un arreglo vacío es válido.

### PULSE-CHK-LNX-17 - Endpoint processes/top

**Tipo:** Válido.

**Escenario:** Consultar los procesos con el límite predeterminado.

**Datos de entrada:** GET /processes/top sin parámetros.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   consultar PULSE-CHK-LNX-17 /processes/top 200
   ```

2. Validar el contenido:

   ```bash
   python3 -c 'import json,sys; p=json.load(open(sys.argv[1]))["processes"]; assert isinstance(p,list) and len(p)<=10; assert all({"pid","nombre","cpu","memoria"}<=set(x) for x in p); print(p)' \
       "$QA_DIR/$MODO/PULSE-CHK-LNX-17.body"
   ```

**Resultado esperado:** HTTP 200, objeto JSON con processes y como máximo 10 elementos. Cada proceso contiene pid, nombre, cpu y memoria.

### PULSE-CHK-LNX-18 - Persistencia en volumen SQLite

**Tipo:** Válido.

**Escenario:** Verificar el almacenamiento de snapshots en el volumen montado.

**Datos de entrada:** Volumen chuspapulse-checklist-data y base /data/chuspapulse.db.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   docker inspect -f '{{range .Mounts}}{{.Name}} -> {{.Destination}}{{end}}' \
       "$CONTAINER"
   ```

2. Esperar al menos dos intervalos de muestreo:

   ```bash
   sleep 5
   docker stop "$CONTAINER"
   ```

3. Copiar la base detenida al anfitrión:

   ```bash
   docker cp "$CONTAINER:/data/chuspapulse.db" \
       "$QA_DIR/docker/antes.db"
   ```

4. Consultar SQLite:

   ```bash
   sqlite3 "$QA_DIR/docker/antes.db" \
       'PRAGMA integrity_check;'

   sqlite3 "$QA_DIR/docker/antes.db" \
       "SELECT name FROM sqlite_master WHERE type='table' ORDER BY name;"

   sqlite3 "$QA_DIR/docker/antes.db" \
       'SELECT COUNT(*) FROM snapshots;'
   ```

5. Registrar el número de snapshots y conservar antes.db.

**Resultado esperado:** El volumen está montado en /data, SQLite devuelve ok, existen las tablas snapshots y alerts y se encuentra al menos un snapshot.

### PULSE-CHK-LNX-19 - Persistencia después de recrear el contenedor

**Tipo:** Borde.

**Escenario:** Eliminar y recrear el contenedor conservando el volumen.

**Datos de entrada:** Mismo volumen y misma configuración del caso 05.

**Pasos de ejecución:**

1. Conservar la evidencia del caso 18.
2. Ejecutar `docker rm "$CONTAINER"` sin eliminar el volumen.
3. Repetir el comando docker run del caso 05 utilizando el mismo volumen.
4. Ejecutar `esperar_servicio` y `sleep 5`.
5. Detener el contenedor y copiar nuevamente la base:

   ```bash
   docker stop "$CONTAINER"

   docker cp "$CONTAINER:/data/chuspapulse.db" \
       "$QA_DIR/docker/despues.db"
   ```

6. Comparar los registros anteriores y posteriores:

   ```bash
   sqlite3 "$QA_DIR/docker/despues.db" \
       "ATTACH DATABASE '$QA_DIR/docker/antes.db' AS anterior;
        SELECT COUNT(*) FROM anterior.snapshots;
        SELECT COUNT(*) FROM main.snapshots;
        SELECT COUNT(*) FROM (
            SELECT * FROM anterior.snapshots
            EXCEPT
            SELECT * FROM main.snapshots
        );
        PRAGMA integrity_check;"
   ```

7. Ejecutar `docker start "$CONTAINER"` y `esperar_servicio`.

**Resultado esperado:** La cantidad posterior de snapshots es mayor que la anterior. La consulta EXCEPT devuelve 0, indicando que los registros anteriores siguen presentes. La integridad devuelve ok y el servicio vuelve a estar disponible.

### PULSE-CHK-LNX-20 - Legibilidad de logs

**Tipo:** Válido.

**Escenario:** Verificar mensajes de inicio, configuración, solicitudes y cierre.

**Datos de entrada:** Nivel de log info y consulta GET /metrics.

**Pasos de ejecución:**

1. Consultar el endpoint:

   ```bash
   consultar PULSE-CHK-LNX-20 /metrics 200
   ```

2. Obtener los logs del contenedor:

   ```bash
   docker logs --timestamps "$CONTAINER" \
       > "$QA_DIR/docker/daemon.log" 2>&1
   ```

3. Revisar los logs de ambos entornos:

   ```bash
   cat "$QA_DIR/native/daemon.log"
   cat "$QA_DIR/docker/daemon.log"
   ```

4. Buscar mensajes relevantes:

   ```bash
   grep -E 'iniciando|Puerto:|Base de datos:|Intervalo de muestreo:|Servidor HTTP|GET /metrics' \
       "$QA_DIR/native/daemon.log" \
       "$QA_DIR/docker/daemon.log"
   ```

5. Detener el contenedor y recuperar los logs finales:

   ```bash
   docker stop "$CONTAINER"

   docker logs --timestamps "$CONTAINER" \
       > "$QA_DIR/docker/daemon-final.log" 2>&1
   ```

**Resultado esperado:** Los logs contienen texto legible, mensajes de inicio, puerto, almacenamiento, intervalo y solicitudes a /metrics. Se registra el cierre correcto sin errores fatales ni caracteres ilegibles.

### PULSE-CHK-LNX-21 - Límite inferior de procesos

**Tipo:** Borde.

**Escenario:** Consultar la cantidad mínima permitida de procesos.

**Datos de entrada:** GET /processes/top?limit=1.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   consultar PULSE-CHK-LNX-21 '/processes/top?limit=1' 200
   ```

2. Validar:

   ```bash
   python3 -c 'import json,sys; p=json.load(open(sys.argv[1]))["processes"]; assert isinstance(p,list) and len(p)<=1; print(p)' \
       "$QA_DIR/$MODO/PULSE-CHK-LNX-21.body"
   ```

**Resultado esperado:** HTTP 200 y como máximo un proceso.

### PULSE-CHK-LNX-22 - Límite superior de procesos

**Tipo:** Borde.

**Escenario:** Consultar la cantidad máxima permitida de procesos.

**Datos de entrada:** GET /processes/top?limit=100.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   consultar PULSE-CHK-LNX-22 '/processes/top?limit=100' 200
   ```

2. Validar:

   ```bash
   python3 -c 'import json,sys; p=json.load(open(sys.argv[1]))["processes"]; assert isinstance(p,list) and len(p)<=100; print(len(p))' \
       "$QA_DIR/$MODO/PULSE-CHK-LNX-22.body"
   ```

**Resultado esperado:** HTTP 200 y como máximo 100 procesos. Se admite una cantidad inferior si el sistema tiene menos procesos disponibles.

### PULSE-CHK-LNX-23 - Límites inválidos de procesos

**Tipo:** Inválido.

**Escenario:** Enviar valores fuera del rango permitido.

**Datos de entrada:** limit=0 y limit=101.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   consultar PULSE-CHK-LNX-23-A '/processes/top?limit=0' 400
   ```

2. Ejecutar:

   ```bash
   consultar PULSE-CHK-LNX-23-B '/processes/top?limit=101' 400
   ```

3. Validar ambos mensajes:

   ```bash
   for sufijo in A B; do
       python3 -c 'import json,sys; d=json.load(open(sys.argv[1])); assert "error" in d; print(d)' \
           "$QA_DIR/$MODO/PULSE-CHK-LNX-23-$sufijo.body"
   done
   ```

4. Comprobar que el servicio continúa disponible mediante GET /health.

**Resultado esperado:** Ambas solicitudes devuelven HTTP 400 y JSON con un mensaje que indica que limit debe ser un entero entre 1 y 100. El servicio continúa funcionando.

### PULSE-CHK-LNX-24 - Parámetro no admitido en version

**Tipo:** Inválido.

**Escenario:** Enviar un parámetro no soportado por el endpoint de versión.

**Datos de entrada:** GET /version?extra=1.

**Pasos de ejecución:**

1. Ejecutar:

   ```bash
   consultar PULSE-CHK-LNX-24 '/version?extra=1' 400
   ```

2. Validar:

   ```bash
   python3 -c 'import json,sys; d=json.load(open(sys.argv[1])); assert d["error"]=="parametros no soportados"; print(d)' \
       "$QA_DIR/$MODO/PULSE-CHK-LNX-24.body"
   ```

3. Consultar nuevamente el endpoint sin parámetros:

   ```bash
   consultar PULSE-CHK-LNX-24-RECUPERACION /version 200
   ```

**Resultado esperado:** La solicitud inválida devuelve HTTP 400 con el mensaje parametros no soportados. La solicitud válida posterior devuelve HTTP 200.

### Finalización de la ejecución

Conservar las evidencias antes de limpiar el entorno.

Registrar los archivos generados en QA_DIR y trasladar las evidencias seleccionadas al directorio establecido por el issue de ejecución.

Eliminar únicamente el contenedor creado para esta suite:

```bash
docker rm "$CONTAINER"
```

Conservar el volumen hasta terminar el informe. Su eliminación posterior es opcional y requiere confirmar que no contiene información necesaria.

## 4. Plantilla de registro de resultados

### Datos generales de ejecución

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
- Observaciones del entorno:

### Instrucciones de registro

- Pasa: el resultado real coincide con el esperado.
- Falla: existe una diferencia confirmada respecto al resultado esperado.
- Bloqueado: una precondición impide completar el caso.
- Registrar las salidas reales, no resultados simulados.
- Para los casos HTTP ejecutados en ambos entornos, registrar Linux y Docker en Resultado real y Evidencia.
- Un caso HTTP solo pasa cuando ambos entornos cumplen el resultado esperado.
- Abrir un issue de tipo bug por cada fallo confirmado y enlazarlo en la columna Bug (#), sin utilizar palabras clave de cierre.
- Adjuntar evidencia verificable de cada caso.

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
| --- | --- | --- | --- | --- |
| PULSE-CHK-LNX-01 | | | | |
| PULSE-CHK-LNX-02 | | | | |
| PULSE-CHK-LNX-03 | | | | |
| PULSE-CHK-LNX-04 | | | | |
| PULSE-CHK-LNX-05 | | | | |
| PULSE-CHK-LNX-06 | | | | |
| PULSE-CHK-LNX-07 | | | | |
| PULSE-CHK-LNX-08 | | | | |
| PULSE-CHK-LNX-09 | | | | |
| PULSE-CHK-LNX-10 | | | | |
| PULSE-CHK-LNX-11 | | | | |
| PULSE-CHK-LNX-12 | | | | |
| PULSE-CHK-LNX-13 | | | | |
| PULSE-CHK-LNX-14 | | | | |
| PULSE-CHK-LNX-15 | | | | |
| PULSE-CHK-LNX-16 | | | | |
| PULSE-CHK-LNX-17 | | | | |
| PULSE-CHK-LNX-18 | | | | |
| PULSE-CHK-LNX-19 | | | | |
| PULSE-CHK-LNX-20 | | | | |
| PULSE-CHK-LNX-21 | | | | |
| PULSE-CHK-LNX-22 | | | | |
| PULSE-CHK-LNX-23 | | | | |
| PULSE-CHK-LNX-24 | | | | |

### Resumen de ejecución

- Total de casos planificados: 24.
- Casos ejecutados:
- Casos que pasan:
- Casos que fallan:
- Casos bloqueados:
- Issues de bugs registrados:
- Conclusión:

Esta planificación no contiene resultados de ejecución. Debe ser ejecutada por una persona distinta al autor después de su integración en dev.
