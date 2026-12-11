# 05. Guía de métricas y colectores

## Propósito y qué aprenderás en este capítulo

Aprenderás qué significa cada dato que muestra `chuspapulse`, en qué unidad está y cómo compararlo con Linux.

**Requisitos previos:**

- Tener el proyecto compilado (ver el capítulo de instalación).
- Usar una terminal Linux. Las pruebas se hicieron en Ubuntu 22.04 sobre WSL2.
- Ejecutar los comandos desde la carpeta del proyecto.

## Explicación detallada paso a paso

### 1. Hacer una lectura

```bash
./build/bin/chuspapulse --once --format json
```

![Lectura en JSON con las métricas de ChuspaPulse](./captura-01-colectores.png)

En pantalla se ven los mensajes de inicio, dos avisos (batería y temperatura no disponibles) y una línea con las métricas. Cada métrica tiene `nombre`, `valor`, `unidad` y `timestamp` (la hora de la lectura, en segundos desde 1970).

### 2. Los 9 colectores

Un colector es la parte del programa que obtiene un tipo de dato.

| Colector | Qué informa |
|---|---|
| CPU | Cuánto se usa el procesador y cuántos núcleos tiene |
| Memoria | RAM total, usada y disponible |
| Disco | Espacio total, usado y libre |
| Red | Datos recibidos y enviados |
| Uptime | Tiempo que lleva encendido el sistema |
| Load average | Carga del sistema en 1, 5 y 15 minutos |
| Procesos / top | Cantidad de procesos y lista de procesos |
| Temperatura | Temperatura de la CPU, si hay sensor |
| Batería | Carga de la batería, si el equipo tiene |

### 3. Tabla de métricas

| Nombre | Unidad | Rango esperado |
|---|---|---|
| `cpu.usage` | porcentaje | 0 a 100 |
| `cpu.cores` | cantidad | 1 o más |
| `memory.total` | bytes | Mayor que 0 |
| `memory.used` | bytes | 0 a `memory.total` |
| `memory.available` | bytes | 0 a `memory.total` |
| `disk.total` | bytes | Mayor que 0 |
| `disk.used` | bytes | 0 a `disk.total` |
| `disk.free` | bytes | 0 a `disk.total` |
| `network.rx_bytes` | bytes | 0 o más, acumulado desde el arranque |
| `network.tx_bytes` | bytes | 0 o más, acumulado desde el arranque |
| `uptime.seconds` | segundos | 0 o más |
| `loadavg.1`, `loadavg.5`, `loadavg.15` | carga | 0 o más |
| `procesos.running`, `procesos.blocked`, `procesos.total` | cantidad | 0 o más |
| `temperatura.cpu` | celsius | Solo con sensor (no probado) |
| `bateria.porcentaje` | porcentaje | 0 a 100 (no probado) |
| `bateria.cargando` | booleano | 0 o 1 (no probado) |

### 4. Contraste con Linux

```bash
./build/bin/chuspapulse --once --format text 2>/dev/null
free -b
df -B1 /
uptime
```

![Comparación de ChuspaPulse con free, df y uptime](./captura-02-contraste-linux.png)

Primero se ve el resumen de ChuspaPulse (CPU, RAM, disco y red recibida/enviada). Debajo, lo que informa Linux:

- **Memoria:** la RAM usada de ChuspaPulse (563.1 MB) corresponde a `total` menos `available` de `free`. No es la columna `used`.
- **Disco:** el usado de ChuspaPulse (54.3 GB) corresponde al total menos `Available` de `df`. No es la columna `Used`.
- **Tiempo encendido:** `uptime` muestra horas y minutos; ChuspaPulse usa segundos (`uptime.seconds`).

En el formato `text`, 1 MB equivale a 1024 × 1024 bytes y 1 GB a 1024 MB.

### 5. Temperatura y batería

Estos datos solo aparecen si el sistema ofrece la información del sensor o de la batería. Los servidores virtuales y contenedores muchas veces no la ofrecen. En WSL2 no aparecieron y el programa siguió funcionando. En Docker no se probó.

## Ejemplos completos

### Ejemplo 1: revisar memoria y disco

**Datos de entrada:** una lectura en formato JSON.

1. Abre la terminal en la carpeta del proyecto.
2. Ejecuta:

```bash
./build/bin/chuspapulse --once --format json 2>/dev/null
```

3. De la lectura de la captura 1 se obtuvieron estos valores:

| Métrica | Valor exacto (bytes) |
|---|---|
| `memory.total` | 8266842112 |
| `memory.used` | 583692288 |
| `memory.available` | 7683149824 |
| `disk.total` | 1081101176832 |
| `disk.used` | 58251112448 |
| `disk.free` | 1022850064384 |

En ambos casos, usado más disponible (o libre) da el total.

### Ejemplo 2: ver los procesos

**Datos de entrada:** los 3 primeros procesos (`limit=3`), puerto 8080.

1. Abre la terminal en la carpeta del proyecto.
2. Ejecuta:

```bash
timeout 8 ./build/bin/chuspapulse > /tmp/srv1977.log 2>&1 &
sleep 3
curl -s "http://localhost:8080/processes/top?limit=3"; echo
wait
```

3. Resultado obtenido:

```text
{"processes":[{"cpu":0.0,"memoria":22425600,"nombre":"unattended-upgr","pid":239},{"cpu":0.0,"memoria":20197376,"nombre":"networkd-dispat","pid":198},{"cpu":0.0,"memoria":15179776,"nombre":"systemd-journal","pid":61}]}
```

![Lista de tres procesos obtenida con curl](./captura-03-procesos.png)

En pantalla se ve cada proceso con su uso de CPU (`cpu`), memoria en bytes (`memoria`), nombre (`nombre`, puede salir recortado) e identificador (`pid`). El mensaje `Exit 124` indica que `timeout` detuvo el programa a los 8 segundos.

## Errores frecuentes y consejos prácticos

| Problema | Explicación y solución |
|---|---|
| No aparece temperatura ni batería | El sistema no ofrece ese dato. Es un aviso, no detiene el programa |
| La RAM usada no coincide con `free` | Compara con `total` menos `available` |
| El disco usado no coincide con `df` | Compara con el total menos `Available` |
| Los mensajes se mezclan con los datos | Agrega `2>/dev/null` al final del comando |
| No encuentro `net.rx` en la salida | El programa lo muestra como `network.rx_bytes` |
| `cpu.usage` muestra 0.0 | Así salió en nuestras lecturas con `--once` en un equipo sin carga |

## Navegación del manual

- [Índice del manual](../README.md)
- [Capítulo anterior: configuración con pulso.toml y variables de entorno](../04-configuracion-con-pulso-toml-y-env/README.md)
- [Capítulo siguiente: uso del servidor HTTP y endpoints](../06-uso-del-servidor-http-y-endpoints/README.md)