# Capítulo 10. Integración con Prometheus y Grafana

## Propósito y qué aprenderás en este capítulo

ChuspaPulse mide tu equipo y publica esas mediciones por la red. **Prometheus** las recoge cada cierto tiempo y las guarda, y **Grafana** las dibuja en gráficas. Este capítulo te lleva, de principio a fin, por ese camino:

```text
ChuspaPulse  →  Prometheus  →  Grafana
(mide)          (recoge y guarda)   (dibuja)
```

Al terminar sabrás:

- Levantar los tres programas juntos con un solo comando.
- Comprobar que Prometheus está leyendo a ChuspaPulse (estado `UP`).
- Consultar las métricas en Prometheus con el lenguaje de consultas PromQL.
- Conectar Grafana con Prometheus e importar el panel ya preparado.

**Requisitos previos:**

- Tener **Docker** con el comando `docker compose`. En Windows, instala Docker Desktop con la opción WSL 2 activada y ábrelo antes de empezar: debe decir **Engine running**. En Linux, instala Docker Engine con el complemento Compose.
- Tener una copia del repositorio de ChuspaPulse. Todos los comandos de este capítulo se ejecutan desde su carpeta `deploy/`.
- Un navegador web.
- Conocer cómo se ve una lectura de ChuspaPulse. Si no, lee primero el [Capítulo 2](../02-primeros-pasos-y-modo-once/README.md) y el [Capítulo 9](../09-exportacion-y-formatos-de-salida/README.md).

> **Importante:** los valores que verás en tu equipo serán distintos a los de los ejemplos. Los números de este capítulo son lecturas reales de una prueba concreta.

## Explicación detallada paso a paso

### 1. Levantar ChuspaPulse, Prometheus y Grafana

El repositorio incluye un archivo `deploy/docker-compose.yml` que arranca los tres programas ya conectados entre sí. Desde la carpeta del repositorio ejecuta:

```bash
cd deploy
docker compose up -d --build
```

La primera vez tarda varios minutos, porque se construye la imagen de ChuspaPulse. Al terminar, comprueba que los tres servicios están en marcha:

```bash
docker compose ps
```

Debes ver tres servicios y, en la columna `STATUS`, `chuspapulse` con la indicación `(healthy)`:

| Servicio | Para qué sirve | Dirección en tu navegador |
| :--- | :--- | :--- |
| `chuspapulse` | Mide el equipo y publica las métricas | `http://localhost:8080` |
| `prometheus` | Recoge y guarda las métricas | `http://localhost:9090` |
| `grafana` | Dibuja las gráficas | `http://localhost:3000` |

Para detenerlo todo cuando termines, ejecuta `docker compose down` desde la misma carpeta. Tus datos se conservan; si quieres borrarlos también, agrega `-v` (`docker compose down -v`).

### 2. Comprobar que ChuspaPulse publica sus métricas

ChuspaPulse publica sus métricas en la dirección `/metrics/prometheus`. Compruébalo:

```bash
curl -s http://localhost:8080/health
curl -s http://localhost:8080/metrics/prometheus | head -8
```

El primer comando responde con un texto como `{"status":"ok","uptime_seconds":34,...}`. El segundo muestra líneas que empiezan con `# HELP chuspapulse_...`. Si ves eso, ChuspaPulse está listo.

Dos cosas que conviene saber:

- Los nombres de las métricas van **en minúsculas** y empiezan con `chuspapulse_` (por ejemplo, `chuspapulse_cpu_usage`).
- Esta dirección **no acepta parámetros**: si escribes `http://localhost:8080/metrics/prometheus?x=1`, responde con un error `400` y el mensaje `parametros no soportados`.

### 3. Verificar en Prometheus que el target está `UP`

Prometheus llama *target* a cada programa que va a leer. El archivo que trae el repositorio (`deploy/prometheus/prometheus.yml`) ya define uno llamado `chuspapulse`, que lee `chuspapulse:8080/metrics/prometheus` cada 15 segundos. No necesitas editarlo.

1. Abre `http://localhost:9090/targets`.
2. Busca el grupo **chuspapulse**. Debe decir `(1/1 up)`.
3. En la fila, la columna **State** debe mostrar **UP** en verde.

![Pantalla Targets de Prometheus con el grupo chuspapulse (1/1 up) y su único target en estado UP en verde](./captura-01-targets-up.png)

**Qué ves en la captura:** la página **Targets** de Prometheus. Arriba está el menú (**Alerts**, **Graph**, **Status**, **Help**). Debajo, el grupo **chuspapulse (1/1 up)**, que significa que el único target de ese grupo está funcionando. La tabla tiene estas columnas:

| Columna | Qué muestra en la captura |
| :--- | :--- |
| **Endpoint** | `http://chuspapulse:8080/metrics/prometheus`, la dirección que Prometheus lee |
| **State** | **UP**, en verde: la lectura funciona |
| **Labels** | `instance="chuspapulse:8080"` y `job="chuspapulse"`: son las etiquetas con las que luego buscarás tus datos |
| **Last Scrape** | Hace cuánto se leyó por última vez (en la captura, unos 279 milisegundos) |
| **Scrape Duration** | Cuánto tardó esa lectura (en la captura, 7,116 ms) |
| **Error** | Vacía: no hay ningún problema |

Si en lugar de **UP** ves **DOWN**, revisa la columna **Error** y la sección [Errores frecuentes y consejos prácticos](#errores-frecuentes-y-consejos-prácticos).

### 4. Consultar las métricas con PromQL

PromQL es el lenguaje con el que se pregunta a Prometheus. Lo más simple es escribir el nombre de una métrica.

1. Abre `http://localhost:9090/graph`.
2. En el cuadro de consulta escribe `chuspapulse_cpu_usage` y pulsa **Execute**.
3. La pestaña **Table** muestra el valor actual. La pestaña **Graph** lo dibuja a lo largo del tiempo.

Estas son las métricas que ChuspaPulse publica de forma continua y que puedes consultar:

| Métrica | Qué mide |
| :--- | :--- |
| `chuspapulse_cpu_usage` | Uso de CPU, en porcentaje |
| `chuspapulse_cpu_cores` | Cantidad de núcleos de CPU |
| `chuspapulse_memory_used` | Memoria usada, en bytes |
| `chuspapulse_disk_total` | Capacidad del disco, en bytes |
| `chuspapulse_disk_used` | Espacio de disco usado, en bytes |
| `chuspapulse_disk_free` | Espacio de disco libre, en bytes |
| `chuspapulse_network_rx_bytes` | Bytes recibidos por la red (contador acumulado) |
| `chuspapulse_network_tx_bytes` | Bytes enviados por la red (contador acumulado) |

También se publican `chuspapulse_memory_total` y `chuspapulse_memory_available`, pero en esta versión valen siempre `0` (más detalles en [Errores frecuentes](#errores-frecuentes-y-consejos-prácticos)).

También puedes hacer cálculos. Por ejemplo, el porcentaje de disco usado:

```text
chuspapulse_disk_used / chuspapulse_disk_total * 100
```

![Pantalla Graph de Prometheus con la consulta de porcentaje de disco usado escrita y una línea verde dibujada en la pestaña Graph](./captura-02-promql-grafica.png)

**Qué ves en la captura:** la página **Graph** de Prometheus. En el cuadro de arriba está escrita la consulta `chuspapulse_disk_used / chuspapulse_disk_total * 100`, con el botón azul **Execute** a la derecha. Debajo están las pestañas **Table** y **Graph**, con **Graph** seleccionada, y el rango de tiempo en `1h` (la última hora). Arriba a la derecha, Prometheus indica que la consulta tardó `50ms` en cargar (`Load time`), que tiene una resolución de `14s` (`Resolution`) y que devolvió **una sola serie** (`Result series: 1`). La línea verde sube en el borde derecho de la gráfica: el stack llevaba pocos minutos encendido, así que solo hay datos desde ese momento. El eje vertical muestra valores alrededor de `5,45`, que es el porcentaje de disco usado.

### 5. Conectar Grafana e importar el panel

Grafana viene instalado, pero sin conexión a Prometheus ni paneles. Hay que hacer dos cosas, una sola vez.

**5.1 Entrar a Grafana**

1. Abre `http://localhost:3000`.
2. Escribe el usuario `admin` y la contraseña `admin`. No uses tu correo ni tus cuentas personales: estas son las credenciales que trae el stack.
3. Grafana te pedirá cambiar la contraseña. Puedes pulsar **Skip** para omitirlo.

> **Para producción:** `admin` / `admin` es solo para pruebas y laboratorios. Antes de usar el stack en un servidor, define tus propias credenciales con las variables `GRAFANA_ADMIN_USER` y `GRAFANA_ADMIN_PASSWORD`, por ejemplo: `GRAFANA_ADMIN_PASSWORD='una-clave-segura' docker compose up -d`.

**5.2 Agregar Prometheus como fuente de datos**

1. En el menú ☰ de la izquierda ve a **Connections → Data sources**.
2. Pulsa **Add new data source** y elige **Prometheus**.
3. En el campo **Prometheus server URL** escribe exactamente:

   ```text
   http://prometheus:9090
   ```

   No uses `localhost:9090`: dentro de Docker, Grafana encuentra a Prometheus por el nombre `prometheus`.
4. Baja hasta el final y pulsa **Save & test**.
5. Debe aparecer un recuadro verde con el mensaje **Successfully queried the Prometheus API**.

**5.3 Importar el panel de ChuspaPulse**

1. En el menú ☰ ve a **Dashboards → New → Import**.
2. Pulsa **Upload dashboard JSON file** y elige el archivo `deploy/grafana/dashboard-chuspapulse.json` del repositorio.
3. Pulsa **Import**.
4. Se abre el panel **ChuspaPulse**. Arriba, el selector **Datasource** debe decir `prometheus` y el selector **Instancia** debe decir `chuspapulse:8080`.
5. Espera uno o dos minutos y, si hace falta, recarga la página, para que las gráficas se llenen.

![Panel ChuspaPulse en Grafana con los selectores Datasource e Instancia arriba y los paneles de uso de CPU, memoria RAM y disco](./captura-03-grafana-dashboard.png)

**Qué ves en la captura:** el panel **ChuspaPulse** de Grafana. Arriba están el botón **Share**, el rango de tiempo **Last 1 hour** y el refresco automático cada `30s`. Debajo están los dos selectores: **Datasource** con `prometheus` e **Instancia** con `chuspapulse:8080`. Luego se ven los paneles:

- **Uso de CPU:** una línea verde cerca del 0 %, con un pico cercano al 24 % poco después de las 21:00.
- **Uso de memoria RAM:** una zona verde (**Usada**) que ronda los 700 a 770 MiB. La línea azul (**Total**) queda pegada a `0 B`, porque en esta versión el total de memoria se publica como cero.
- **Uso de RAM (%)** y **Uso de disco (%)**: los medidores circulares, en la fila de abajo. El de disco muestra un arco verde con un tramo naranja.
- **Uso de disco:** una gráfica con las líneas de espacio usado, libre y total, que ronda 1 TiB.

Más abajo en el panel hay otros paneles (red, **Load average**, **Uptime** y **Procesos**). Algunos salen sin datos; mira el siguiente apartado para saber por qué.

## Ejemplos completos de principio a fin

### Ejemplo 1: leer una métrica directamente y encontrarla en Prometheus

**Datos de entrada:** el stack del paso 1 en marcha y el comando que pide cuatro métricas concretas.

**Pasos:**

1. Pide las métricas a ChuspaPulse:

   ```bash
   curl -s http://localhost:8080/metrics/prometheus | grep -E '^chuspapulse_(cpu_usage|disk_used|disk_total|memory_used) '
   ```

2. Abre `http://localhost:9090/graph`, escribe `chuspapulse_memory_used` y pulsa **Execute**.
3. Abre la pestaña **Table** para ver el valor.

**Resultado obtenido en la prueba** (el paso 1):

```text
chuspapulse_cpu_usage 0.663412191763679
chuspapulse_memory_used 746496000
chuspapulse_disk_total 1081101176832
chuspapulse_disk_used 58974625792
```

**Cómo leerlo:** la CPU estaba usándose al 0,66 %; la memoria usada eran `746496000` bytes (unos 712 MiB); el disco tenía `1081101176832` bytes de capacidad (alrededor de 1 TiB) y `58974625792` bytes usados. En el paso 3, la tabla de Prometheus muestra una fila con `chuspapulse_memory_used` y las etiquetas `instance="chuspapulse:8080"` y `job="chuspapulse"`; el valor de esa fila es de la misma época que el de `curl`, no necesariamente idéntico.

### Ejemplo 2: calcular el porcentaje de disco usado con PromQL

**Datos de entrada:** los valores de disco del ejemplo 1, `58974625792` bytes usados y `1081101176832` bytes en total.

**Pasos:**

1. Abre `http://localhost:9090/graph`.
2. Escribe esta consulta:

   ```text
   chuspapulse_disk_used / chuspapulse_disk_total * 100
   ```

3. Pulsa **Execute**.
4. Abre la pestaña **Graph** (es lo que muestra la captura 2).

**Resultado obtenido:** una sola serie (`Result series: 1`) con un valor de alrededor de `5,45`. Coincide con la cuenta a mano: 58 974 625 792 ÷ 1 081 101 176 832 × 100 ≈ 5,455 %. El valor exacto de tu equipo será otro.

### Ejemplo 3: ver el uso de CPU y de disco en el panel de Grafana

**Datos de entrada:** el stack en marcha, Grafana abierto con la sesión iniciada y el archivo `deploy/grafana/dashboard-chuspapulse.json`.

**Pasos:**

1. Agrega el data source con la URL `http://prometheus:9090` y verifica que **Save & test** salga en verde (paso 5.2).
2. Importa `dashboard-chuspapulse.json` (paso 5.3).
3. En el panel, confirma que **Datasource** diga `prometheus` e **Instancia** diga `chuspapulse:8080`.
4. Espera uno o dos minutos y recarga la página.

**Resultado obtenido:** el panel **ChuspaPulse** de la captura 3. **Uso de CPU** dibuja una línea cerca del 0 % con un pico de unos 24 %, y **Uso de memoria RAM** muestra la zona verde de memoria usada. Los medidores de disco se llenan con datos.

## Errores frecuentes y consejos prácticos

| Problema | Causa | Qué hacer |
| :--- | :--- | :--- |
| `docker: command not found` o `failed to connect to the docker API` | Docker no está instalado o su motor no está en marcha | Instala Docker Desktop (en Windows, con WSL 2), ábrelo y espera a que diga **Engine running**. Luego repite `docker compose up -d --build`. |
| `docker compose up` termina con `CMake was unable to find a build program` al construir la imagen | A la imagen de ChuspaPulse le falta el programa `make` | Se corrige en el archivo `Dockerfile` de tu copia, agregando `make \` justo debajo de `libsqlite3-dev \` en la primera lista de paquetes. Después repite el comando. |
| El target aparece **DOWN** con `connection refused` | ChuspaPulse no está corriendo, o Prometheus apunta a una dirección equivocada | Ejecuta `docker compose ps` y comprueba que `chuspapulse` esté `healthy`. Dentro de este stack el target es `chuspapulse:8080`, no `localhost:8080`. |
| La consulta devuelve **Empty query result** | El nombre de la métrica está mal escrito. Los nombres van en minúsculas | Escribe `chuspapulse_cpu_usage`, no `ChuspaPulse_cpu_usage`. Empieza a escribir y Prometheus te sugerirá los nombres que existen. |
| `curl` devuelve `{"error":"parametros no soportados"}` | Se agregó algo a la dirección, como `?x=1` | Usa la dirección sin parámetros: `http://localhost:8080/metrics/prometheus`. |
| Grafana rechaza el usuario o la contraseña | Se escribió el correo o una cuenta personal | Usa `admin` y `admin`, o los valores que definiste en `GRAFANA_ADMIN_USER` y `GRAFANA_ADMIN_PASSWORD`. |
| **Save & test** sale en rojo al agregar Prometheus | La URL tiene `localhost` en lugar del nombre del servicio | Usa `http://prometheus:9090`. |
| Los paneles **Uso de RAM (%)**, **Load average**, **Uptime** y **Procesos** salen con **No data** | En esta versión, el modo continuo no publica `loadavg`, `uptime` ni `procesos`, y `chuspapulse_memory_total` vale siempre `0`. El panel de RAM en porcentaje divide entre ese total | No es un error de tu instalación. Los demás paneles sí se llenan. Para ver la carga, el tiempo encendido y los procesos, usa `./build/bin/chuspapulse --once --format prometheus` (Capítulo 9). |
| El tráfico de red aparece en `0 B/s` | Dentro del contenedor, los contadores de red de ChuspaPulse se mantienen en `0` | Es normal en esta versión cuando se ejecuta en Docker. |

**Consejos prácticos:**

- Después de levantar el stack, espera uno o dos minutos antes de mirar las gráficas: Prometheus necesita acumular lecturas.
- Si cambias algo y quieres empezar de cero, usa `docker compose down -v`, que borra también los datos guardados.
- Si un panel de Grafana se ve vacío, prueba primero la misma consulta en `http://localhost:9090/graph`. Si allí no devuelve nada, el problema está antes de Grafana.

## Navegación del manual

- [Índice del manual de usuario](../README.md)
- [Capítulo anterior: 9. Exportación y formatos de salida](../09-exportacion-y-formatos-de-salida/README.md)
- [Capítulo siguiente: 11. Ejecución como servicio en producción](../11-ejecucion-como-servicio-en-produccion/README.md)
