# Capítulo 6. Uso del servidor HTTP y endpoints

## Propósito y qué aprenderás en este capítulo

Cuando ChuspaPulse corre en modo continuo (sin `--once`), además de guardar las métricas en una base SQLite, abre un **servidor HTTP**. Con él puedes preguntarle al agente si está vivo, qué versión usa, con qué configuración corre y cuáles son sus métricas más recientes, todo con un simple comando `curl` o desde el navegador.

En este capítulo aprenderás a:

- Comprobar que el agente está vivo (`/health`) y listo para trabajar (`/ready`).
- Consultar la versión (`/version`) y la configuración activa (`/config`).
- Leer las métricas más recientes en formato Prometheus (`/metrics` y `/metrics/prometheus`).
- Interpretar los códigos HTTP `200`, `400` y `503`.
- Resolver los problemas más comunes.

**Requisitos previos**

- ChuspaPulse instalado y corriendo en modo continuo (ver el [índice del manual](../README.md)). Por defecto escucha en el puerto `8080`.
- La herramienta `curl` (o un navegador web).
- Haber esperado unos segundos desde el arranque: el agente toma una muestra cada 10 segundos por defecto (`intervalo_segundos` en `pulso.toml`).

> **Nota:** en los ejemplos de este capítulo se usa `localhost:8080`. Si cambiaste `host` o `puerto` en la sección `[http]` de `pulso.toml`, usa tus propios valores.

## Explicación detallada paso a paso

### Paso 1. Arrancar el agente en modo continuo

Con el programa instalado, ejecútalo indicando su archivo de configuración:

```bash
chuspapulse --config pulso.toml
```

Si usas Docker, desde la carpeta `deploy` del repositorio:

```bash
docker compose up -d --build
```

El servidor HTTP queda escuchando en el puerto `8080` (valor por defecto de `pulso.toml`). Si el agente sigue vivo, el mensaje de arranque indica el host y el puerto en que escucha.

### Paso 2. Conocer los endpoints disponibles

| Endpoint | Para qué sirve | Respuesta correcta | Formato |
| :--- | :--- | :---: | :--- |
| `/health` | Saber si el agente está vivo | `200` | JSON |
| `/ready` | Saber si el agente está listo (base de datos y muestreo funcionando) | `200` (listo) o `503` (no listo) | JSON |
| `/version` | Ver la versión instalada | `200` | JSON |
| `/config` | Ver la configuración activa (solo campos no sensibles) | `200` | JSON |
| `/metrics` | Últimas métricas en formato Prometheus | `200`, o `503` si aún no hay datos | Texto Prometheus |
| `/metrics/prometheus` | Últimas métricas en formato Prometheus (para que Prometheus las recolecte) | `200` | Texto Prometheus |

> **Nota:** el agente también ofrece endpoints de alertas, historial y procesos. No se tratan aquí: consúltalos en los capítulos siguientes del manual.

### Paso 3. Probar con `curl -i`

La opción `-i` muestra también la primera línea de la respuesta (el código HTTP) y las cabeceras. Es la mejor forma de ver si todo salió bien.

#### `/health`: ¿el agente está vivo?

```bash
curl -i http://localhost:8080/health
```

```text
HTTP/1.1 200 OK
Content-Length: 81
Content-Type: application/json
Keep-Alive: timeout=5, max=5

{"status":"ok","uptime_seconds":3634,"version":"0.1.0","hostname":"953f15d8baac"}
```

| Campo | Qué significa |
| :--- | :--- |
| `status` | `ok` indica que el agente responde |
| `uptime_seconds` | Segundos que lleva funcionando el agente |
| `version` | Versión del agente |
| `hostname` | Nombre del equipo donde corre (dentro de Docker es el identificador del contenedor) |

#### `/ready`: ¿el agente está listo?

```bash
curl -i http://localhost:8080/ready
```

```text
HTTP/1.1 200 OK
Content-Length: 64
Content-Type: application/json
Keep-Alive: timeout=5, max=5

{"status":"ready","componentes":{"storage":true,"sampler":true}}
```

- `storage: true` significa que la base de datos SQLite responde.
- `sampler: true` significa que el muestreo periódico está en marcha.
- Si alguno de los dos es `false`, el estado pasa a `not_ready` y el código HTTP es `503`.

![Respuestas reales de /health y /ready en la terminal, ambas con código HTTP 200](./captura-01-health-ready.png)

**Qué ves en la captura 1:** dos comandos `curl -i`. En ambos aparece `HTTP/1.1 200 OK` en la primera línea. En `/health` se ve el JSON con `status`, `uptime_seconds`, `version` y `hostname`. En `/ready` se ve `"status":"ready"` y los dos componentes (`storage` y `sampler`) en `true`.

#### `/version` y `/config`

```bash
curl -i http://localhost:8080/version
```

```text
HTTP/1.1 200 OK
Content-Length: 20
Content-Type: application/json
Keep-Alive: timeout=5, max=5

{"version": "0.1.0"}
```

```bash
curl -i http://localhost:8080/config
```

```text
HTTP/1.1 200 OK
Content-Length: 98
Content-Type: application/json
Keep-Alive: timeout=5, max=5

{"interval_ms":10000,"http_port":8080,"log_level":"info","output_format":"json","version":"0.1.0"}
```

| Campo de `/config` | Qué significa |
| :--- | :--- |
| `interval_ms` | Tiempo entre muestras, en milisegundos (`10000` = 10 segundos) |
| `http_port` | Puerto del servidor HTTP |
| `log_level` | Nivel de detalle de los mensajes del agente |
| `output_format` | Formato de salida configurado |
| `version` | Versión del agente |

![Respuestas reales de /version y /config en la terminal, con la versión 0.1.0 y la configuración activa](./captura-02-version-config.png)

**Qué ves en la captura 2:** primero `/version` con `{"version": "0.1.0"}` y luego `/config` con los cinco campos de la tabla anterior. Ambas respuestas llevan `200 OK` y `Content-Type: application/json`.

#### `/metrics/prometheus` y `/metrics`

```bash
curl -i http://localhost:8080/metrics/prometheus
```

```text
HTTP/1.1 200 OK
Content-Length: 1407
Content-Type: text/plain; version=0.0.4
Keep-Alive: timeout=5, max=5

# HELP chuspapulse_cpu_usage Porcentaje de uso de CPU.
# TYPE chuspapulse_cpu_usage gauge
chuspapulse_cpu_usage 0.48804905518709

# HELP chuspapulse_cpu_cores Cantidad de nucleos de CPU.
# TYPE chuspapulse_cpu_cores gauge
chuspapulse_cpu_cores 8
...
```

Cada métrica aparece en tres líneas: una descripción (`# HELP`), el tipo (`# TYPE`, que es `gauge` si el valor sube y baja, o `counter` si solo crece) y el valor actual. Estas son las métricas que muestra la respuesta:

| Métrica | Qué mide |
| :--- | :--- |
| `chuspapulse_cpu_usage` | Porcentaje de uso de CPU |
| `chuspapulse_cpu_cores` | Cantidad de núcleos de CPU |
| `chuspapulse_memory_total` / `_used` / `_available` | Memoria RAM total, usada y disponible, en bytes |
| `chuspapulse_disk_total` / `_used` / `_free` | Espacio de disco total, usado y libre, en bytes |
| `chuspapulse_network_rx_bytes` / `_tx_bytes` | Bytes recibidos y transmitidos por la red (contadores acumulados) |

`/metrics` devuelve el mismo contenido que `/metrics/prometheus`. Prometheus se configura normalmente con `/metrics/prometheus` (ver capítulo de integración con Prometheus).

> **Nota:** en algunos entornos (por ejemplo, dentro de contenedores) ciertas métricas pueden mostrarse en `0`, como la memoria total o el tráfico de red. Es el valor que el agente pudo leer en ese equipo.

![Salida real de /metrics/prometheus en la terminal con las métricas de CPU, memoria, disco y red](./captura-03-metrics-prometheus.png)

**Qué ves en la captura 3:** el código `200 OK`, la cabecera `Content-Type: text/plain; version=0.0.4` y, debajo, las métricas del agente con sus líneas `# HELP` y `# TYPE`.

### Paso 4. Leer los códigos HTTP

| Código | Significado | Cuándo lo verás |
| :---: | :--- | :--- |
| `200` | Todo correcto | La petición se resolvió bien |
| `400` | Petición no válida | Agregaste parámetros (por ejemplo `?x=1`) a un endpoint que no los acepta |
| `503` | Servicio no disponible por ahora | `/ready` con algún componente caído, o `/metrics` si el agente aún no tiene datos |

Ejemplo de error `400`:

```bash
curl -i "http://localhost:8080/version?x=1"
```

```text
HTTP/1.1 400 Bad Request
Content-Length: 36
Content-Type: application/json
Keep-Alive: timeout=5, max=5

{"error":"parametros no soportados"}
```

![Respuesta real de /version?x=1 con código HTTP 400 y el mensaje parametros no soportados](./captura-04-version-400.png)

**Qué ves en la captura 4:** la primera línea `HTTP/1.1 400 Bad Request` y el cuerpo `{"error":"parametros no soportados"}`. El agente rechaza cualquier parámetro en `/version`, `/metrics` y `/metrics/prometheus`.

### Paso 5. Ver las respuestas desde el navegador

Abre en tu navegador la dirección `http://localhost:8080/health` (o cualquier endpoint de la tabla). Verás el mismo contenido que con `curl`, pero sin las cabeceras ni el código HTTP. Para saber el código exacto, usa `curl -i`.

## Ejemplos completos de principio a fin

### Ejemplo 1. Comprobar que el agente funciona después de arrancarlo

**Datos de entrada:** el agente corre en el equipo local con la configuración por defecto (puerto `8080`).

1. Abre una terminal y ejecuta `curl -i http://localhost:8080/health`.
2. Comprueba que la primera línea sea `HTTP/1.1 200 OK` y que el JSON incluya `"status":"ok"`.
3. Ejecuta `curl -i http://localhost:8080/ready`.
4. Comprueba que el cuerpo sea `{"status":"ready","componentes":{"storage":true,"sampler":true}}`.

**Resultado obtenido:**

```text
{"status":"ok","uptime_seconds":3634,"version":"0.1.0","hostname":"953f15d8baac"}
{"status":"ready","componentes":{"storage":true,"sampler":true}}
```

El agente está vivo (`/health`) y listo (`/ready`).

### Ejemplo 2. Leer las métricas y comprobar la configuración

**Datos de entrada:** el agente lleva más de 10 segundos corriendo, así que ya tomó al menos una muestra.

1. Ejecuta `curl -i http://localhost:8080/config` y comprueba que `interval_ms` sea `10000` y `http_port` sea `8080`.
2. Ejecuta `curl -i http://localhost:8080/metrics/prometheus`.
3. Busca la línea `chuspapulse_cpu_cores` y la línea `chuspapulse_disk_free`.

**Resultado obtenido:**

```text
{"interval_ms":10000,"http_port":8080,"log_level":"info","output_format":"json","version":"0.1.0"}
chuspapulse_cpu_cores 8
chuspapulse_disk_free 1022124175360
```

El equipo tiene 8 núcleos y alrededor de 1,02 billones de bytes de disco libre (unos 952 GiB). Si repites el comando unos segundos después, valores como `chuspapulse_cpu_usage` cambian, porque son lecturas nuevas.

### Ejemplo 3. Provocar y entender un error 400

**Datos de entrada:** la dirección `http://localhost:8080/version?x=1`.

1. Ejecuta `curl -i "http://localhost:8080/version?x=1"` (las comillas evitan que la terminal interprete el `?`).
2. Observa la primera línea: `HTTP/1.1 400 Bad Request`.
3. Lee el cuerpo: `{"error":"parametros no soportados"}`.
4. Repite sin parámetros: `curl -i http://localhost:8080/version`. Ahora responde `200 OK`.

## Errores frecuentes y consejos prácticos

| Problema | Causa probable | Cómo resolverlo |
| :--- | :--- | :--- |
| `curl: (7) Failed to connect to localhost port 8080` | El agente no está corriendo, o escucha en otro puerto | Verifica que el agente esté arrancado (`docker ps` si usas Docker) y revisa `puerto` en `pulso.toml` |
| `400 Bad Request` con `parametros no soportados` | Agregaste `?algo=valor` a `/version`, `/metrics` o `/metrics/prometheus` | Quita el parámetro de la dirección |
| `503` en `/ready` con `"status":"not_ready"` | La base de datos o el muestreo no están disponibles | Revisa en el cuerpo qué componente aparece en `false` y consulta el capítulo de solución de problemas |
| `503` en `/metrics` con `no data available` | El agente acaba de arrancar y todavía no tomó ninguna muestra | Espera unos segundos (por defecto, 10) y repite el comando |
| El navegador no muestra el código HTTP | Los navegadores solo muestran el contenido | Usa `curl -i` para ver el código |
| Algunas métricas aparecen en `0` | El entorno (por ejemplo, un contenedor) no entrega ese dato | Compara con una ejecución `--once` en el mismo equipo (capítulo 2) |

**Consejos prácticos**

- Escribe siempre las direcciones con comillas cuando contengan `?` o `&`.
- Usa `/ready` (y no solo `/health`) para saber si el agente ya puede entregar datos útiles.
- Si guardas la salida de `/metrics/prometheus` en un archivo, recuerda que solo contiene la última muestra.

## Navegación del manual

- Índice del manual: [Manual de Usuario](../README.md)
- Capítulo anterior: [Capítulo 5. Guía de métricas y colectores](../05-guia-de-metricas-y-colectores/README.md)
- Capítulo siguiente: [Capítulo 7. Consulta de historial y SQLite](../07-consulta-de-historial-y-sqlite/README.md)
