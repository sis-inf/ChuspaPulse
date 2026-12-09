# Capítulo 7. Consulta de historial e inspección de SQLite

## Propósito y qué aprenderás en este capítulo

En modo continuo, ChuspaPulse guarda cada muestra que toma en una base de datos SQLite llamada `chuspapulse.db`. Eso te permite ver cómo estaba tu equipo hace unos minutos u horas, aunque reinicies el agente. Hay dos formas de consultar ese historial: por HTTP y directamente en la base con la herramienta `sqlite3`.

En este capítulo aprenderás a:

- Consultar el historial por HTTP, con y sin filtros (`desde`, `hasta` y `limite`).
- Saber dónde se guarda `chuspapulse.db`.
- Inspeccionar las tablas y los últimos registros con `sqlite3`.
- Comprobar que los datos siguen ahí después de reiniciar el agente.
- Hacer una copia de respaldo de la base de datos.

**Requisitos previos**

- ChuspaPulse corriendo en modo continuo, con el servidor HTTP activo (ver el [capítulo 6](../06-uso-del-servidor-http-y-endpoints/README.md)). Por defecto escucha en el puerto `8080`.
- Haber esperado unos minutos para que existan varias muestras (el agente toma una cada 10 segundos por defecto).
- `curl` instalado.
- Para la parte de la base de datos: la herramienta `sqlite3`.

> **Nota:** en los ejemplos se usa `localhost:8080`. Si cambiaste el `host` o el `puerto` en la sección `[http]` de `pulso.toml`, usa tus propios valores.

## Explicación detallada paso a paso

### Paso 1. Consultar el historial por HTTP

La ruta del historial es **`/metrics/history`**. Sin parámetros devuelve las muestras de la **última hora**, con un máximo de 1000 registros.

```bash
curl -si "http://localhost:8080/metrics/history?limite=1"
```

```text
HTTP/1.1 200 OK
Content-Length: 899
Content-Type: application/json
Keep-Alive: timeout=5, max=5

{"snapshots":[{"metricas":[{"nombre":"cpu.usage","timestamp":1796780992,"unidad":"percent","valor":1.1880940470235135},{"nombre":"cpu.cores","timestamp":1796780992,"unidad":"cores","valor":8.0},{"nombre":"memory.total","timestamp":1796780992,"unidad":"bytes","valor":0.0},{"nombre":"memory.used","timestamp":1796780992,"unidad":"bytes","valor":722710528.0},...],"timestamp":1796780992}],"total":1}
```

> **Nota:** `curl -s` oculta la barra de progreso y `-i` muestra el código HTTP y las cabeceras. En el ejemplo se abrevió el cuerpo con `...`; tu respuesta traerá las 10 métricas completas.

Cómo leer la respuesta:

| Campo | Qué significa |
| :--- | :--- |
| `total` | Cantidad de muestras devueltas |
| `snapshots` | Lista de muestras, de la más antigua a la más reciente |
| `timestamp` (de la muestra) | Momento de la muestra, como número Unix (segundos desde el 1 de enero de 1970) |
| `metricas` | Lista de métricas de esa muestra: `nombre`, `valor`, `unidad` y su propio `timestamp` |

Las métricas de cada muestra son: `cpu.usage`, `cpu.cores`, `memory.total`, `memory.used`, `memory.available`, `disk.total`, `disk.used`, `disk.free`, `network.rx_bytes` y `network.tx_bytes`.

![Respuesta real de GET /metrics/history?limite=1 en la terminal, con código 200 y un JSON de una muestra](./captura-01-historial-json.png)

**Qué ves en la captura 1:** el comando `curl -si` con `limite=1`, la línea `HTTP/1.1 200 OK`, la cabecera `Content-Type: application/json` y el JSON de la respuesta. Al final del JSON aparece `"total":1`, que confirma que se devolvió una sola muestra.

> **Importante:** las muestras se devuelven ordenadas de la más antigua a la más reciente, y `limite` corta la lista por el final. Por eso `limite=1` te da la **primera** muestra de la ventana (la más antigua), no la última.

### Paso 2. Filtrar con `desde`, `hasta` y `limite`

| Parámetro | Qué hace | Valores admitidos | Valor por defecto |
| :--- | :--- | :--- | :--- |
| `desde` | Primera marca de tiempo a incluir | Número Unix (segundos), `0` o mayor | Hace 1 hora |
| `hasta` | Última marca de tiempo a incluir | `0` (sin tope) o un número mayor o igual que `desde` | `0` (hasta ahora) |
| `limite` | Máximo de muestras a devolver | Entero entre `1` y `10000` | `1000` |

Para obtener la hora actual en formato Unix, usa `date +%s`. Por ejemplo, para pedir las muestras de los últimos 5 minutos, con un máximo de 3:

```bash
AHORA=$(date +%s)
curl -si "http://localhost:8080/metrics/history?desde=$((AHORA-300))&hasta=$AHORA&limite=3"
```

Las comillas son importantes: sin ellas, la terminal puede interpretar el `&`.

> **Consejo:** para convertir un número Unix en una fecha legible, usa `date -d @1796784616` (en Linux).

### Paso 3. Saber dónde se guarda `chuspapulse.db`

La ruta se define en el archivo `pulso.toml`, sección `[storage]`:

```toml
[storage]
ruta_db = "chuspapulse.db"
```

| Cómo ejecutas ChuspaPulse | Dónde queda la base |
| :--- | :--- |
| Directamente en tu equipo | En la ruta indicada por `ruta_db`. Si es relativa (como `chuspapulse.db`), se crea en la carpeta desde la que arrancas el agente |
| Con Docker (`deploy/docker-compose.yml`) | Dentro del contenedor, en `/data/chuspapulse.db`, sobre el volumen `chuspapulse-data`, que conserva los datos al reiniciar |

Junto a `chuspapulse.db` verás dos archivos más: `chuspapulse.db-wal` y `chuspapulse.db-shm`. Son parte normal de la base y contienen los datos más recientes. No los borres mientras el agente esté corriendo.

> **Límite de datos guardados:** por defecto el agente conserva hasta 3600 muestras. Cuando se supera ese número, se eliminan las más antiguas. Con una muestra cada 10 segundos, eso equivale a unas 10 horas de historial.

### Paso 4. Inspeccionar la base con `sqlite3`

Si usas Docker, la imagen del agente **no incluye** `sqlite3`. Lo más sencillo es copiar la base a tu equipo. Copia los tres archivos para no perder los datos más recientes:

```bash
mkdir respaldo-pulse && cd respaldo-pulse
docker cp deploy-chuspapulse-1:/data/chuspapulse.db .
docker cp deploy-chuspapulse-1:/data/chuspapulse.db-wal .
docker cp deploy-chuspapulse-1:/data/chuspapulse.db-shm .
```

> **Nota:** `deploy-chuspapulse-1` es el nombre del contenedor en el ejemplo. Compruébalo con `docker ps`. Si usas Git Bash en Windows, escribe `MSYS_NO_PATHCONV=1` antes de cada `docker cp`.

Con la copia lista, consulta las tablas y los últimos registros:

```bash
sqlite3 chuspapulse.db ".tables"
sqlite3 chuspapulse.db "SELECT COUNT(*) FROM snapshots;"
sqlite3 -header -column chuspapulse.db "SELECT timestamp, cpu_usage, memory_used, disk_free FROM snapshots ORDER BY timestamp DESC LIMIT 5;"
```

Resultado obtenido:

```text
alerts     snapshots

COUNT(*)
--------
520

timestamp   cpu_usage            memory_used  disk_free
----------  -------------------  -----------  -------------
1796783495  1.287178205448635    669085696    1022123028480
1796783485  0.18778167250875777  670396416    1022123028480
1796783475  1.624593851537115    670404608    1022123028480
1796783465  0.18780518342306207  680591360    1022123028480
1796783455  0.1375343835958942   681410560    1022123028480
```

![Consulta real con sqlite3 sobre chuspapulse.db: lista de tablas, conteo de muestras y las 5 más recientes](./captura-02-sqlite-consulta.png)

**Qué ves en la captura 2:**

- `.tables` muestra las dos tablas: `alerts` (alertas) y `snapshots` (muestras).
- `SELECT COUNT(*)` devuelve `520`, el número de muestras guardadas en esa copia.
- La última consulta muestra las 5 muestras más recientes, de la más nueva a la más antigua, con las columnas `timestamp`, `cpu_usage`, `memory_used` y `disk_free`. Entre una fila y la siguiente hay 10 segundos de diferencia.

Para ver la estructura completa de la tabla de muestras:

```bash
sqlite3 chuspapulse.db ".schema snapshots"
```

| Columna | Qué guarda |
| :--- | :--- |
| `timestamp` | Momento de la muestra (número Unix) |
| `cpu_usage` / `cpu_cores` | Uso de CPU y cantidad de núcleos |
| `memory_total` / `memory_used` / `memory_available` | Memoria RAM en bytes |
| `disk_total` / `disk_used` / `disk_free` | Espacio de disco en bytes |
| `network_rx_bytes` / `network_tx_bytes` | Bytes recibidos y transmitidos por la red |

### Paso 5. Recomendaciones básicas de respaldo

- **Copia los tres archivos** (`chuspapulse.db`, `chuspapulse.db-wal` y `chuspapulse.db-shm`), todos al mismo tiempo, como en el paso 4.
- **Guarda las copias fuera de la carpeta del agente** y ponles la fecha en el nombre, por ejemplo `respaldo-2026-12-09`.
- **Trabaja siempre sobre la copia.** No abras ni modifiques el archivo original mientras el agente corre.
- Si prefieres un solo archivo, `sqlite3` puede generar una copia consistente con `sqlite3 chuspapulse.db ".backup respaldo.db"`.
- **Comprueba tu respaldo** abriéndolo con `.tables` y `SELECT COUNT(*) FROM snapshots;`.

## Ejemplos completos de principio a fin

### Ejemplo 1. Ver las muestras de los últimos 5 minutos

**Datos de entrada:** el agente lleva varios minutos corriendo. Quieres ver como máximo 3 muestras de los últimos 5 minutos.

1. Guarda la hora actual: `AHORA=$(date +%s)`.
2. Ejecuta la consulta con el rango: `curl -si "http://localhost:8080/metrics/history?desde=$((AHORA-300))&hasta=$AHORA&limite=3"`.
3. Comprueba que la primera línea sea `HTTP/1.1 200 OK`.
4. Mira el final del JSON y busca el campo `total`.

**Resultado obtenido:** la respuesta fue `200 OK` y devolvió tres muestras, separadas por 10 segundos entre sí:

```text
"timestamp":1796784616
"timestamp":1796784626
"timestamp":1796784636
...
"total":3
```

Cada muestra trae las 10 métricas (por ejemplo, `"nombre":"cpu.cores","valor":8.0` y `"nombre":"disk.free","valor":1022098980864.0`).

### Ejemplo 2. Revisar la base de datos con `sqlite3`

**Datos de entrada:** una copia de `chuspapulse.db` en la carpeta `respaldo-pulse`.

1. Entra en la carpeta: `cd respaldo-pulse`.
2. Ejecuta `sqlite3 chuspapulse.db ".tables"`.
3. Ejecuta `sqlite3 chuspapulse.db "SELECT COUNT(*) FROM snapshots;"`.
4. Ejecuta la consulta de las 5 muestras más recientes (ver paso 4).

**Resultado obtenido:** las tablas `alerts` y `snapshots`, un total de `520` muestras y 5 filas con valores de CPU, memoria y disco (ver la captura 2).

### Ejemplo 3. Comprobar que los datos sobreviven a un reinicio

**Datos de entrada:** una copia de la base hecha **antes** de reiniciar, con 520 muestras.

1. Reinicia el contenedor: `docker restart deploy-chuspapulse-1`.
2. Espera unos 15 segundos y comprueba con `docker ps` que aparezca como `Up ... (healthy)`.
3. Haz una segunda copia de la base, en otra carpeta (por ejemplo `respaldo-despues`), con los tres `docker cp` del paso 4.
4. Cuenta las muestras de ambas copias con `SELECT COUNT(*) FROM snapshots;`.
5. Consulta el historial por HTTP: `curl -s "http://localhost:8080/metrics/history?limite=1"`.

**Resultado obtenido:**

| Momento | Muestras en la base |
| :--- | :---: |
| Antes del reinicio | 520 |
| Después del reinicio | 612 |

El agente volvió a estar `healthy`, el historial por HTTP siguió respondiendo y el número de muestras **aumentó**: los datos anteriores se conservaron y el agente siguió guardando muestras nuevas.

![Comparación real del número de muestras antes y después de reiniciar el agente: 520 antes y 612 después](./captura-03-verificacion-reinicio.png)

**Qué ves en la captura 3:**

- Bajo "ANTES del reinicio" aparece el conteo `520`.
- Bajo "DESPUES del reinicio" se ve `docker ps` con el contenedor `deploy-chuspapulse-1` en estado `Up 19 minutes (healthy)` y un conteo de `612`.
- Al final, el inicio de la respuesta JSON de `/metrics/history?limite=1`, que confirma que el servidor HTTP responde con datos.

## Errores frecuentes y consejos prácticos

| Problema | Causa probable | Cómo resolverlo |
| :--- | :--- | :--- |
| `400` con `parametro no soportado: solo se admiten desde, hasta y limite` | Usaste otro nombre de parámetro, por ejemplo `from=1` | Usa solo `desde`, `hasta` y `limite` |
| `400` con `limite debe ser un entero entre 1 y 10000` | Pusiste `limite=0`, un número negativo, demasiado grande o texto | Usa un entero entre 1 y 10000 |
| `400` con `desde debe ser un entero mayor o igual a 0` | Dejaste un texto como `<AHORA-300>` en lugar de calcular el número | Calcula el valor antes: `AHORA=$(date +%s)` y usa `$((AHORA-300))` |
| `400` con `hasta debe ser 0 o un entero mayor o igual a desde` | `hasta` es menor que `desde` | Usa `hasta=0` o un valor mayor o igual que `desde` |
| Respuesta con `"total":0` | No hay muestras en ese rango | Amplía el rango o espera a que el agente tome más muestras |
| `limite=1` devuelve una muestra antigua y no la última | La lista va de la más antigua a la más reciente y `limite` corta por el final | Acota el rango con `desde` cercano al momento actual |
| `sqlite3: command not found` (o no existe dentro del contenedor) | La imagen de Docker no incluye `sqlite3` | Copia la base con `docker cp` y ábrela con `sqlite3` en tu equipo |
| El conteo de la copia es menor del esperado | Copiaste solo `chuspapulse.db` y no el `-wal` ni el `-shm` | Copia los tres archivos al mismo tiempo |
| En Git Bash (Windows), `docker cp` falla con una ruta rara | Windows modifica las rutas que empiezan con `/` | Escribe `MSYS_NO_PATHCONV=1` antes del comando |

**Consejos prácticos**

- Escribe siempre entre comillas las direcciones con `?` o `&`.
- Haz tus consultas sobre una copia, no sobre el archivo original.
- Anota el número de muestras antes de reiniciar para poder compararlo después.

## Navegación del manual

- Índice del manual: [Manual de Usuario](../README.md)
- Capítulo anterior: [Capítulo 6. Uso del servidor HTTP y endpoints](../06-uso-del-servidor-http-y-endpoints/README.md)
- Capítulo siguiente: [Capítulo 8. Configuración y monitoreo de alertas](../08-configuracion-y-monitoreo-de-alertas/README.md)
