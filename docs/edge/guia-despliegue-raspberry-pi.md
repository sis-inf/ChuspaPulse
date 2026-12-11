# Guía de compilación y despliegue en Raspberry Pi

## 1. Introducción

ChuspaPulse puede ejecutarse en una Raspberry Pi con Raspberry Pi OS de 64 bits para recopilar métricas del sistema, consultar su estado mediante HTTP y almacenar los datos localmente.

Esta guía describe cómo instalar las dependencias, compilar el proyecto, ejecutarlo mediante Docker y configurar el almacenamiento para reducir las escrituras innecesarias en la tarjeta microSD.

También se explica cómo consultar la temperatura del SoC y supervisar la Raspberry Pi desde otro equipo de la red.

## 2. Requisitos

Se recomienda disponer de:

- Raspberry Pi con arquitectura ARM64.
- Raspberry Pi OS de 64 bits.
- Tarjeta microSD de buena calidad y con capacidad suficiente.
- Conexión a Internet.
- Usuario con permisos `sudo`.
- Espacio disponible para el sistema, el ejecutable y la base de datos.

Actualizar el sistema:

```bash
sudo apt update
sudo apt upgrade -y
```

Comprobar la arquitectura:

```bash
uname -m
```

En Raspberry Pi OS de 64 bits, el resultado esperado es `aarch64`.

## 3. Compilación nativa en Raspberry Pi

La compilación nativa permite construir ChuspaPulse directamente en la Raspberry Pi, sin necesitar una máquina adicional.

### 3.1. Instalar dependencias

Instalar las herramientas de compilación:

```bash
sudo apt install -y build-essential cmake git libsqlite3-dev
```

### 3.2. Obtener el código fuente

Clonar el repositorio:

```bash
git clone https://github.com/sis-inf/ChuspaPulse.git
cd ChuspaPulse
```

### 3.3. Compilar

Crear el directorio de compilación y generar los archivos de construcción:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
```

Compilar el proyecto:

```bash
cmake --build build --parallel 2
```

Se recomienda utilizar una cantidad moderada de procesos para evitar consumir demasiada memoria durante la compilación.

El ejecutable se genera en:

```text
build/bin/chuspapulse
```

### 3.4. Ejecutar

Desde el directorio raíz del proyecto:

```bash
./build/bin/chuspapulse
```

La configuración predeterminada utiliza el puerto HTTP `8080` y un intervalo de muestreo de 10 segundos.

## 4. Compilación cruzada para ARM64

La compilación cruzada permite generar un ejecutable ARM64 desde una máquina Linux x86_64, sin compilar directamente en la Raspberry Pi.

El proyecto incluye el archivo:

```text
cmake/toolchain-aarch64-linux.cmake
```

Este archivo configura el sistema de destino como Linux ARM64 y utiliza los compiladores `aarch64-linux-gnu-gcc` y `aarch64-linux-gnu-g++`.

### 4.1. Instalar herramientas en la máquina de compilación

En Ubuntu o Debian x86_64:

```bash
sudo apt update
sudo apt install -y cmake git gcc-aarch64-linux-gnu g++-aarch64-linux-gnu
```

### 4.2. Generar la compilación ARM64

Desde la raíz del repositorio:

```bash
cmake -S . -B build-aarch64 -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-aarch64-linux.cmake -DCMAKE_BUILD_TYPE=Release -DSQLITECPP_INTERNAL_SQLITE=ON
```

Compilar:

```bash
cmake --build build-aarch64 --parallel 2
```

### 4.3. Verificar el ejecutable

Comprobar la arquitectura del binario:

```bash
file build-aarch64/bin/chuspapulse
```

El resultado debe identificar un ejecutable ELF para ARM aarch64.

**Importante:** `-DSQLITECPP_INTERNAL_SQLITE=ON` hace que SQLiteCpp compile SQLite desde su propio código fuente. Por tanto, para esta configuración no es necesario preparar un sysroot ARM64 con `libsqlite3-dev`. Las demás dependencias deben estar disponibles para la arquitectura de destino.

Después de compilar, copiar el ejecutable y los archivos de configuración necesarios a la Raspberry Pi.

## 5. Ejecución mediante Docker ARM64

Docker permite ejecutar ChuspaPulse en un contenedor aislado y facilita la administración del servicio.

El repositorio dispone de un `Dockerfile` en su directorio raíz. Este archivo utiliza una construcción por etapas, genera el ejecutable y crea un usuario sin privilegios para ejecutar el servicio.

**Nota sobre el Dockerfile ARM64:** el issue menciona `deploy/docker/Dockerfile.arm64`, pero ese archivo no está presente en la versión de `dev` consultada durante la elaboración de esta guía. El archivo disponible es `Dockerfile`, en la raíz del repositorio. Por tanto, los siguientes comandos utilizan ese archivo.

### 5.1. Instalar Docker

En Raspberry Pi OS, actualizar los paquetes e instalar Docker:

```bash
sudo apt update
sudo apt install -y docker.io docker-compose-v2
```

Habilitar e iniciar el servicio:

```bash
sudo systemctl enable --now docker
```

Para ejecutar Docker sin `sudo`, agregar el usuario al grupo correspondiente:

```bash
sudo usermod -aG docker "$USER"
```

Cerrar la sesión y volver a iniciarla para aplicar el cambio. Después comprobar la instalación:

```bash
docker --version
docker compose version
```

### 5.2. Construir la imagen ARM64

Desde la raíz del repositorio:

```bash
docker build -t chuspapulse:arm64 .
```

Al ejecutar la construcción directamente en una Raspberry Pi ARM64, Docker utiliza la arquitectura del equipo anfitrión.

Si la imagen se construye desde una máquina x86_64 con Docker Buildx configurado y soporte para ARM64:

```bash
docker buildx build --platform linux/arm64 -t chuspapulse:arm64 --load .
```

### 5.3. Ejecutar el contenedor

Crear un volumen persistente para la base de datos:

```bash
docker volume create chuspapulse-data
```

Para utilizar la configuración personalizada del repositorio, montar `pulso.toml` en el contenedor:

```bash
docker run -d \
  --name chuspapulse \
  --restart unless-stopped \
  -p 8080:8080 \
  -v chuspapulse-data:/data \
  -v "$PWD/pulso.toml:/data/pulso.toml:ro" \
  chuspapulse:arm64 \
  --config /data/pulso.toml
```

Este comando debe ejecutarse desde la raíz del repositorio, donde se encuentra `pulso.toml`.

El volumen permite conservar los datos de SQLite aunque el contenedor se detenga o se vuelva a crear. El archivo de configuración se monta en modo de solo lectura para evitar modificaciones desde el contenedor.

Si se desea utilizar la configuración predeterminada, se puede omitir el montaje del archivo y el argumento `--config`.

Comprobar el estado:

```bash
docker ps
```

Consultar los registros:

```bash
docker logs chuspapulse
```

### 5.4. Uso de Docker Compose

El repositorio también dispone de:

```text
deploy/docker-compose.yml
```

Desde el directorio `deploy`, se puede iniciar el conjunto de servicios:

```bash
docker compose up -d --build
```

Este archivo define ChuspaPulse, Prometheus y Grafana, además de sus volúmenes persistentes.

**Importante:** la configuración actual de Docker Compose no monta `pulso.toml`. Por tanto, ChuspaPulse utiliza sus valores predeterminados cuando se inicia mediante este archivo.

Para utilizar una configuración personalizada, se debe emplear el procedimiento de ejecución directa del apartado anterior o adaptar el archivo Compose.

Para consultar el estado:

```bash
docker compose ps
```

Para detener los servicios:

```bash
docker compose down
```

No utilizar `docker compose down -v` si se desea conservar los volúmenes de datos.

## 6. Temperatura del SoC

ChuspaPulse dispone de un colector de temperatura que intenta leer el valor del sistema Linux desde:

```text
/sys/class/thermal/thermal_zone0/temp
```

El kernel suele expresar esta lectura en milésimas de grado Celsius. Por ejemplo, un valor de `45000` representa aproximadamente 45 °C.

### 6.1. Consultar la temperatura manualmente

En la Raspberry Pi:

```bash
cat /sys/class/thermal/thermal_zone0/temp
```

Para mostrar el resultado en grados Celsius:

```bash
awk '{printf "%.1f °C\n", $1 / 1000}' /sys/class/thermal/thermal_zone0/temp
```

### 6.2. Consultar la temperatura periódicamente

Para actualizar la lectura cada cinco segundos:

```bash
watch -n 5 "awk '{printf \"Temperatura: %.1f °C\\n\", \$1 / 1000}' /sys/class/thermal/thermal_zone0/temp"
```

La disponibilidad del archivo depende del hardware y del kernel. Si no existe o no puede leerse, la consulta no estará disponible.

El colector de ChuspaPulse utiliza el nombre de métrica `temperatura.cpu` y la unidad `celsius`. Si no puede obtener una lectura válida, registra una advertencia y marca el dato como no disponible.

## 7. Configuración para reducir escrituras en microSD

Las tarjetas microSD tienen una cantidad limitada de ciclos de escritura. Por ello, es recomendable evitar muestreos excesivamente frecuentes y conservar los datos en un almacenamiento persistente.

### 7.1. Aumentar el intervalo de muestreo

El archivo `pulso.toml` permite configurar el intervalo en segundos.

Configuración predeterminada:

```toml
[sampler]
intervalo_segundos = 10
```

Para una Raspberry Pi que realiza monitoreo general, se puede utilizar un intervalo mayor:

```toml
[sampler]
intervalo_segundos = 60
```

Un intervalo de 30 a 60 segundos puede ser suficiente para supervisión general. Para escenarios que necesitan detectar cambios rápidamente, se puede utilizar un intervalo menor.

El valor debe ser un entero mayor que cero.

### 7.2. Mantener SQLite en almacenamiento persistente

ChuspaPulse activa automáticamente el modo WAL de SQLite mediante:

```sql
PRAGMA journal_mode=WAL;
```

WAL permite mejorar el comportamiento de las escrituras concurrentes, pero no elimina las escrituras físicas ni sustituye un almacenamiento persistente.

La base de datos se configura mediante:

```toml
[storage]
ruta_db = "chuspapulse.db"
```

Se recomienda:

- Mantener la base de datos en un volumen persistente.
- Evitar almacenar la base de datos principal en un directorio temporal.
- Realizar copias de seguridad periódicas.
- Evitar reinicios o cortes de energía mientras se realizan escrituras.

### 7.3. Uso de tmpfs

`tmpfs` permite almacenar archivos temporales en memoria RAM y puede evitar escrituras innecesarias en la microSD.

Sin embargo, su contenido desaparece al apagar o reiniciar el equipo.

Por este motivo, no se debe utilizar `tmpfs` como ubicación de la única base de datos de ChuspaPulse ni trasladar allí los archivos WAL y SHM sin una configuración de SQLite diseñada específicamente para ello.

Se recomienda reservar `tmpfs` para archivos temporales que puedan perderse sin afectar la persistencia de las métricas.

## 8. Monitoreo remoto

ChuspaPulse dispone de endpoints HTTP que permiten consultar el estado del servicio y obtener las métricas almacenadas.

Con el servidor configurado en `0.0.0.0` y el puerto `8080`, los equipos de la misma red pueden acceder a la Raspberry Pi utilizando su dirección IP.

### 8.1. Consultar la dirección IP

En la Raspberry Pi:

```bash
hostname -I
```

Por ejemplo, si la dirección obtenida es `192.168.1.50`, los endpoints serán:

| Endpoint | Descripción |
|---|---|
| `http://192.168.1.50:8080/health` | Consulta el estado general del servicio |
| `http://192.168.1.50:8080/ready` | Comprueba la disponibilidad del almacenamiento y del sampler |
| `http://192.168.1.50:8080/metrics` | Obtiene las métricas en formato Prometheus |

### 8.2. Comprobar los endpoints

Desde otro equipo de la misma red:

```bash
curl http://192.168.1.50:8080/health
```

Consultar la disponibilidad:

```bash
curl http://192.168.1.50:8080/ready
```

Obtener las métricas:

```bash
curl http://192.168.1.50:8080/metrics
```

El endpoint `/metrics` puede devolver:

- `200`: métricas disponibles.
- `503`: todavía no hay datos disponibles.
- `500`: error interno al generar la respuesta.

### 8.3. Integración con Prometheus

Prometheus puede consultar periódicamente el endpoint `/metrics` para recopilar las métricas de ChuspaPulse.

En la configuración de Prometheus, se puede definir un trabajo como el siguiente:

```yaml
scrape_configs:
  - job_name: "chuspapulse"
    scrape_interval: 60s
    static_configs:
      - targets: ["192.168.1.50:8080"]
```

Sustituir `192.168.1.50` por la dirección IP real de la Raspberry Pi.

El intervalo de consulta de Prometheus es independiente del intervalo de muestreo configurado en ChuspaPulse.

### 8.4. Acceso desde Grafana

Grafana permite crear paneles para visualizar las métricas recopiladas por Prometheus.

Cuando ambos servicios estén disponibles, se debe configurar Prometheus como fuente de datos de Grafana y utilizar las métricas expuestas por ChuspaPulse.

Los puertos predeterminados utilizados por el despliegue de Docker Compose son:

- ChuspaPulse: `8080`.
- Prometheus: `9090`.
- Grafana: `3000`.

### 8.5. Recomendaciones de seguridad

- Mantener ChuspaPulse dentro de una red local de confianza.
- No exponer directamente el puerto `8080` a Internet.
- Restringir el acceso a los puertos de Prometheus y Grafana.
- Utilizar contraseñas seguras para Grafana.
- Preferir una VPN para acceder al monitoreo desde redes externas.

## 9. Recomendaciones finales

Para un despliegue estable en Raspberry Pi:

1. Utilizar Raspberry Pi OS de 64 bits.
2. Preferir compilación Release.
3. Utilizar intervalos de muestreo de 30 a 60 segundos cuando el monitoreo no requiera alta frecuencia.
4. Mantener la base de datos SQLite en almacenamiento persistente.
5. Aprovechar el modo WAL que ya activa ChuspaPulse.
6. Reservar `tmpfs` para archivos temporales prescindibles.
7. Supervisar periódicamente la temperatura del SoC.
8. Realizar copias de seguridad de la base de datos.
9. Restringir el acceso remoto a una red confiable.

Con estas recomendaciones, ChuspaPulse puede funcionar en una Raspberry Pi con un consumo moderado de recursos y una configuración orientada a prolongar la vida útil de la tarjeta microSD.
