# Capítulo 13. Glosario de monitoreo para usuarios

## Propósito y qué aprenderás en este capítulo

Este capítulo explica con palabras sencillas los términos que verás al usar ChuspaPulse (carga, uptime, scraping, WAL, readiness...) y te muestra dónde aparece cada uno en una salida real del programa.

**Requisitos previos:** haber compilado ChuspaPulse (el programa queda en `./build/bin/chuspapulse`). Los comandos se probaron en Linux (Ubuntu).

## Explicación paso a paso

### Qué mide y cómo lo hace

| Término | Qué significa | Dónde lo ves en ChuspaPulse |
| :--- | :--- | :--- |
| **Métrica** | Un dato medido del equipo, con nombre, valor y unidad. | `cpu.usage`, `memory.used`, `uptime.seconds`... |
| **Colector** | La parte del programa que lee un tipo de dato (CPU, memoria, disco, red...). | Cada línea `[WARN] temp_collector...` viene de un colector. |
| **Snapshot** | Una "foto" con todas las métricas tomadas en el mismo instante. | El JSON de `--once`: un `timestamp` y la lista `metricas`. |
| **Sampler** (muestreador) | El componente que, en modo continuo, toma un snapshot cada cierto tiempo. | Registro: `Intervalo de muestreo: 10000 ms`. |
| **Modo `--once`** | Una sola lectura: imprime el resultado y termina. | `./build/bin/chuspapulse --once --format json` |
| **Modo continuo (daemon)** | El programa queda en ejecución: muestrea, guarda y ofrece la API web. | `./build/bin/chuspapulse` (sin `--once`) |
| **Uso de CPU** | Porcentaje del tiempo que el procesador trabaja. Necesita dos lecturas para calcularse. | `cpu.usage`. Con `--once` sale `0.0`. |
| **Load average** (carga promedio) | Promedio de tareas que están ejecutándose o esperando CPU, en el último minuto, 5 y 15 minutos. Un valor bajo (por debajo del número de núcleos) indica poca carga. | `loadavg.1`, `loadavg.5`, `loadavg.15` |
| **Uptime** | Segundos que el equipo lleva encendido sin reiniciarse. | `uptime.seconds` |
| **RX / TX** | RX = bytes **recibidos** por red; TX = bytes **transmitidos**. Son totales acumulados desde el arranque, no una velocidad. | `net.rx`, `net.tx` |
| **Gauge y counter** | Un *gauge* sube y baja (CPU, memoria). Un *counter* solo crece (bytes de red). | Columna "Tipo" en `metricas-disponibles.md`. |

### Cómo se expone y se guarda

| Término | Qué significa | Dónde lo ves en ChuspaPulse |
| :--- | :--- | :--- |
| **Endpoint** | Dirección web (URL) que responde con datos. | `http://localhost:8080/health` |
| **Prometheus / OpenMetrics** | Formato de texto estándar para publicar métricas; cada métrica lleva líneas `# HELP`, `# TYPE` y su valor. ChuspaPulse usa el formato de texto de Prometheus (`text/plain; version=0.0.4`). | `curl http://localhost:8080/metrics/prometheus` |
| **Scraping** | Cuando un servidor (por ejemplo Prometheus) visita periódicamente un endpoint para recoger las métricas. | Prometheus consulta `/metrics` o `/metrics/prometheus`. |
| **Liveness** (`/health`) | Pregunta "¿el programa está vivo?". | `{"status":"ok",...}` |
| **Readiness** (`/ready`) | Pregunta "¿está listo para trabajar?": revisa el almacenamiento y el muestreador. Responde 200 (listo) o 503 (no listo). | `{"status":"ready","componentes":{"storage":true,"sampler":true}}` |
| **SQLite** | Base de datos en un solo archivo donde se guardan los snapshots. | `Base de datos: chuspapulse.db` |
| **SQLite WAL** | Modo de SQLite que anota primero los cambios en un archivo aparte (`-wal`) y los mezcla después; permite leer y escribir a la vez. | `PRAGMA journal_mode;` devuelve `wal` y aparecen `chuspapulse.db-wal` y `chuspapulse.db-shm`. |
| **Retención** | Cuánto historial se conserva. Por defecto el programa guarda hasta 3600 snapshots y descarta los más antiguos. | Consulta `/metrics/history`. |
| **Umbral** | Valor límite que, al superarse, dispara una alerta. | Registro: `Umbrales: CPU=80%, RAM=85%, Disco=90%` y la sección `[alertas]` de `pulso.toml`. |
| **SIGHUP** | Señal de Linux que pide al programa releer su configuración sin detenerlo. Algunos cambios (puerto, base de datos) solo se aplican al reiniciar. | `kill -HUP <PID>` |

## Ejemplos completos

### Ejemplo 1: leer carga, uptime y tráfico de red

**Datos de entrada:** un equipo Linux con ChuspaPulse compilado.

**Pasos:**

1. Mira la fuente de Linux: `cat /proc/loadavg`. Los tres primeros números son la carga de 1, 5 y 15 minutos (por ejemplo `0.08 0.04 0.00`).
2. Mira `cat /proc/uptime`. El primer número son los segundos encendido (por ejemplo `265.09`, unos 4 minutos).
3. Identifica las interfaces de red de tu equipo. Su nombre cambia según el equipo (`eth0`, `enp0s3`, `ens33`, `wlan0`...). Ejecuta:

   ```bash
   ls /sys/class/net
   ```

   o bien:

   ```bash
   ip -br link
   ```

   Ignora `lo`, que es la interfaz interna del equipo, y elige la que corresponde a tu conexión real (en este ejemplo, `eth0`).

4. Mira los datos de esa interfaz, reemplazando `eth0` por el nombre que encontraste:

   ```bash
   grep eth0 /proc/net/dev
   ```

   El primer número tras el nombre son los bytes recibidos y el noveno son los transmitidos.
5. Ejecuta `./build/bin/chuspapulse --once --format json` y busca `loadavg.1`, `uptime.seconds`, `net.rx` y `net.tx`.

**Resultado:** los valores de ChuspaPulse coinciden con los de `/proc` (con pequeñas diferencias, porque pasan unos instantes entre un comando y otro).

`net.rx` y `net.tx` del agente suman el tráfico de todas las interfaces de red del equipo, excepto `lo` (la interfaz interna). Si tu equipo tiene varias, el valor del agente puede ser mayor que el de una sola interfaz. En este ejemplo solo hay `eth0`, así que ambos valores coinciden.

![Terminal con loadavg, uptime y net/dev de /proc junto a las métricas loadavg, uptime y net que muestra ChuspaPulse](./captura-01-loadavg-uptime-rxtx.png)

*Captura 1.* Arriba están las lecturas de `/proc/loadavg`, `/proc/uptime` y `/proc/net/dev`. Debajo, las métricas de ChuspaPulse con su `unidad` (`carga`, `segundos`, `bytes`) y su `valor`. Compara cada número con su origen.

### Ejemplo 2: comprobar que el agente está vivo y guarda datos

**Datos de entrada:** ChuspaPulse en modo continuo y `curl` instalado.

**Pasos:**

1. Inicia `./build/bin/chuspapulse` en segundo plano y espera unos 3 segundos.
2. Consulta `curl -s http://localhost:8080/health`: debe responder `"status":"ok"` (liveness).
3. Consulta `curl -s http://localhost:8080/ready`: debe responder `"status":"ready"` con `storage` y `sampler` en `true` (readiness).
4. Ejecuta `sqlite3 chuspapulse.db "PRAGMA journal_mode;"` y `ls chuspapulse.db*`.

**Resultado:** `/health` y `/ready` responden bien, el modo es `wal` y existen los archivos `chuspapulse.db`, `chuspapulse.db-shm` y `chuspapulse.db-wal`.

![Terminal con las respuestas de health y ready, el modo wal de SQLite y los archivos de la base de datos](./captura-02-health-ready-wal.png)

*Captura 2.* Se ven las dos respuestas JSON (`"status":"ok"` y `"status":"ready"`), la palabra `wal` como modo de la base de datos y los tres archivos `chuspapulse.db*` en la carpeta.

## Errores frecuentes y consejos prácticos

| Problema | Causa | Cómo resolverlo |
| :--- | :--- | :--- |
| `cpu.usage` vale `0.0` con `--once` | El uso de CPU se calcula comparando dos lecturas y con `--once` solo hay una. | Es normal. Usa el modo continuo: desde la segunda muestra el valor es real. |
| `net.rx` y `net.tx` parecen "enormes" | Son totales acumulados desde el arranque, no velocidad. | Compara dos lecturas separadas en el tiempo y resta. |
| En `/metrics` salen `chuspapulse_memory_total` y `chuspapulse_memory_available` en `0` | Limitación conocida: el agente solo recolecta `memory.used`. | Usa `memory.used`; los otros dos valores no son fiables por ahora. |
| `/ready` devuelve 503 | `storage` o `sampler` figuran como `false`. | Revisa el registro para ver cuál falló (ver capítulo 12). |
| No aparecen `temperatura.cpu` ni `bateria.*` | El equipo no tiene esos sensores o usan otro nombre. | Es un aviso, no un fallo (ver capítulo 12). |

**Consejos:**

- Para ver las opciones del programa: `./build/bin/chuspapulse --help`.
- Para ver todos los nombres de métricas y sus unidades: archivo `metricas-disponibles.md` en la raíz del repositorio.

## Navegación del manual

- [Índice del manual](../README.md)
- Capítulo anterior: [12. Solución de problemas y preguntas frecuentes](../12-solucion-de-problemas-y-faq/README.md)
- Capítulo siguiente: [Índice del manual](../README.md)