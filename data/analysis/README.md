# Análisis de datos

## 1. Estructura de la base de datos

ChuspaPulse utiliza SQLite para almacenar información relacionada con las métricas del sistema y las alertas generadas.

La base de datos contiene las siguientes tablas:

### Tabla `snapshots`

Almacena los registros periódicos de métricas del sistema.

| Campo | Tipo | Descripción |
|---|---|---|
| `timestamp` | INTEGER | Marca de tiempo del registro |
| `cpu_usage` | REAL | Porcentaje de uso de CPU |
| `cpu_cores` | INTEGER | Cantidad de núcleos del procesador |
| `memory_total` | INTEGER | Memoria total |
| `memory_used` | INTEGER | Memoria utilizada |
| `memory_available` | INTEGER | Memoria disponible |
| `disk_total` | INTEGER | Espacio total del disco |
| `disk_used` | INTEGER | Espacio utilizado del disco |
| `disk_free` | INTEGER | Espacio libre del disco |
| `network_rx_bytes` | INTEGER | Bytes recibidos por la red |
| `network_tx_bytes` | INTEGER | Bytes enviados por la red |

La tabla cuenta con un índice sobre el campo `timestamp`, denominado `idx_snapshots_timestamp`, para facilitar las consultas temporales.

### Tabla `alerts`

Almacena las alertas generadas por el sistema.

| Campo | Tipo | Descripción |
|---|---|---|
| `id` | INTEGER | Identificador autoincremental |
| `timestamp` | INTEGER | Marca de tiempo de la alerta |
| `metrica` | TEXT | Métrica asociada |
| `umbral` | REAL | Valor del umbral configurado |
| `valor` | REAL | Valor detectado |
| `mensaje` | TEXT | Descripción de la alerta |

La tabla cuenta con un índice sobre el campo `timestamp`, denominado `idx_alerts_timestamp`.

## 2. Frecuencia de captura

La frecuencia de captura depende del parámetro `sampler.intervalo_segundos`, definido en la configuración del sistema.

El valor predeterminado es de 10 segundos.

### Intervalo de 1 segundo

Se genera aproximadamente un snapshot por segundo. Este intervalo permite observar cambios frecuentes en las métricas, pero aumenta la cantidad de registros almacenados.

### Intervalo de 5 segundos

Se genera aproximadamente un snapshot cada 5 segundos. Representa un equilibrio entre la frecuencia de actualización y el volumen de datos.

### Intervalo de 60 segundos

Se genera aproximadamente un snapshot por minuto. Reduce la cantidad de registros y permite conservar un período más amplio de información con el mismo límite de almacenamiento.

## 3. Estimación de almacenamiento

El sistema conserva un máximo de 3600 snapshots por defecto. Este límite puede modificarse mediante `Storage::setMaxEntries()`.

La estimación del período de retención se calcula mediante la siguiente fórmula:

**Retención en segundos = cantidad máxima de snapshots × intervalo de captura**

| Intervalo | Snapshots máximos | Retención aproximada |
|---|---:|---:|
| 1 segundo | 3600 | 1 hora |
| 5 segundos | 3600 | 5 horas |
| 10 segundos | 3600 | 10 horas |
| 60 segundos | 3600 | 60 horas |

Estas estimaciones suponen que se almacena un snapshot por ciclo de captura y que el intervalo permanece constante.

### Estimación del tamaño en disco

El tamaño de la base de datos depende de la cantidad de registros almacenados, el tamaño de cada registro y los índices utilizados por SQLite.

Como el sistema conserva un máximo de 3600 snapshots, el almacenamiento aproximado puede calcularse mediante:

**Tamaño estimado = tamaño promedio por snapshot × cantidad máxima de snapshots**

Para obtener una estimación basada en una base de datos existente, se puede consultar la cantidad de páginas y el tamaño de cada página:

```sql
PRAGMA page_count;
PRAGMA page_size;
```

El tamaño ocupado por la base de datos se obtiene multiplicando ambos valores:

**Tamaño en bytes = page_count × page_size**

También se puede calcular el tamaño promedio por registro utilizando el tamaño actual de la base de datos y la cantidad de snapshots almacenados.

| Intervalo | Snapshots máximos | Tamaño estimado |
|---|---:|---|
| 1 segundo | 3600 | Aproximadamente 3600 × tamaño promedio por snapshot |
| 5 segundos | 3600 | Aproximadamente 3600 × tamaño promedio por snapshot |
| 60 segundos | 3600 | Aproximadamente 3600 × tamaño promedio por snapshot |

Como los tres intervalos conservan el mismo número máximo de snapshots, el tamaño de almacenamiento será aproximadamente similar si los registros tienen una estructura equivalente.

La estimación puede variar debido a los índices, el espacio libre de las páginas y los archivos auxiliares de SQLite.

### Ejemplos de consulta y exportación

#### Consultar la base de datos con SQLite

Desde una terminal, abrir la base de datos:

```bash
sqlite3 chuspapulse.db
```

Una vez dentro de SQLite, activar la presentación de columnas y consultar los últimos registros:

```sql
.headers on
.mode column

SELECT timestamp, cpu_usage, memory_used
FROM snapshots
ORDER BY timestamp DESC
LIMIT 10;
```

Para consultar el tamaño actual de la base de datos:

```sql
PRAGMA page_count;
PRAGMA page_size;
```

El tamaño aproximado en bytes se obtiene multiplicando `page_count` por `page_size`.

Para exportar los snapshots a CSV desde la terminal:

```bash
sqlite3 -header -csv chuspapulse.db \
"SELECT * FROM snapshots ORDER BY timestamp;" \
> snapshots.csv
```

#### Consultar y exportar datos con Python

El siguiente ejemplo utiliza el módulo `sqlite3` de Python para consultar snapshots y exportar algunas métricas a un archivo CSV.

```python
import sqlite3
import csv

conexion = sqlite3.connect("chuspapulse.db")

consulta = """
SELECT timestamp, cpu_usage, memory_used
FROM snapshots
ORDER BY timestamp
"""

cursor = conexion.execute(consulta)

with open("metricas.csv", "w", newline="", encoding="utf-8") as archivo:
    escritor = csv.writer(archivo)

    escritor.writerow(["timestamp", "cpu_usage", "memory_used"])
    escritor.writerows(cursor)

conexion.close()

print("Datos exportados a metricas.csv")
```

Estos ejemplos deben ejecutarse desde la ubicación donde se encuentre `chuspapulse.db`, o reemplazando la ruta por la ubicación correspondiente.

## 4. Retención de datos

La clase `Storage` aplica una política de retención basada en la cantidad máxima de snapshots.

Cuando se supera el límite configurado, se eliminan los registros más antiguos según su marca de tiempo, conservando los más recientes.

El valor predeterminado es de 3600 registros. También es posible modificarlo mediante `setMaxEntries()`.

La retención se basa en la cantidad de registros y no en una cantidad fija de días. Por este motivo, el período histórico disponible depende del intervalo de captura configurado.

## 5. Consultas SQL

Las siguientes consultas permiten realizar análisis básicos sobre los snapshots almacenados.

### Consultar las métricas más recientes

```sql
SELECT *
FROM snapshots
ORDER BY timestamp DESC
LIMIT 10;
```

### Calcular el promedio de uso de CPU

```sql
SELECT AVG(cpu_usage) AS promedio_cpu
FROM snapshots;
```

### Obtener el uso máximo de CPU

```sql
SELECT MAX(cpu_usage) AS uso_maximo_cpu
FROM snapshots;
```

### Consultar el uso de memoria

```sql
SELECT
    timestamp,
    memory_total,
    memory_used,
    memory_available
FROM snapshots
ORDER BY timestamp DESC
LIMIT 10;
```

### Consultar alertas recientes

```sql
SELECT *
FROM alerts
ORDER BY timestamp DESC
LIMIT 10;
```

### Ejecución de consultas con sqlite3

Las consultas SQL pueden ejecutarse directamente desde la terminal utilizando la herramienta `sqlite3`.

Para abrir la base de datos:

```bash
sqlite3 ruta/a/la/base_de_datos.db
```

Una vez dentro de la consola de SQLite, configurar la visualización:

```sql
.headers on
.mode column
```

Ejecutar una consulta para obtener los últimos snapshots:

```sql
SELECT timestamp, cpu_usage, memory_used
FROM snapshots
ORDER BY timestamp DESC
LIMIT 10;
```

Consultar la cantidad de snapshots almacenados:

```sql
SELECT COUNT(*) AS total_snapshots
FROM snapshots;
```

Consultar el tamaño de las páginas de SQLite:

```sql
PRAGMA page_count;
PRAGMA page_size;
```

Para exportar los snapshots a CSV desde la terminal:

```bash
sqlite3 -header -csv ruta/a/la/base_de_datos.db \
"SELECT * FROM snapshots ORDER BY timestamp;" \
> snapshots.csv
```

Para salir de la consola de SQLite:

```sql
.quit
```

**Nota:** reemplazar `ruta/a/la/base_de_datos.db` por la ubicación real del archivo SQLite utilizado por ChuspaPulse.

## 6. Análisis con Python

Los datos almacenados pueden exportarse a CSV y analizarse posteriormente mediante Python.

Para el análisis se pueden utilizar bibliotecas como:

- `pandas`: procesamiento y análisis de datos.
- `matplotlib`: generación de gráficos.
- `numpy`: operaciones numéricas.

Entre los análisis posibles se encuentran:

- Evolución temporal del uso de CPU.
- Variación del consumo de memoria.
- Uso del espacio en disco.
- Tráfico de red recibido y enviado.
- Identificación de valores máximos, mínimos y promedios.
- Visualización de tendencias mediante gráficos.

### Ejemplo de consulta y exportación con Python

Python permite consultar la base de datos SQLite y exportar los resultados a un archivo CSV para su análisis posterior.

El siguiente ejemplo utiliza los módulos `sqlite3` y `csv`, incluidos en la biblioteca estándar de Python.

```python
import sqlite3
import csv

conexion = sqlite3.connect("ruta/a/la/base_de_datos.db")

consulta = """
SELECT timestamp, cpu_usage, memory_used
FROM snapshots
ORDER BY timestamp
"""

cursor = conexion.execute(consulta)

with open("metricas.csv", "w", newline="", encoding="utf-8") as archivo:
    escritor = csv.writer(archivo)

    escritor.writerow(["timestamp", "cpu_usage", "memory_used"])
    escritor.writerows(cursor)

conexion.close()

print("Datos exportados a metricas.csv")
```

El programa abre la base de datos, ejecuta una consulta sobre la tabla `snapshots` y exporta las métricas seleccionadas a un archivo CSV.

El archivo generado puede utilizarse posteriormente para realizar análisis estadísticos o generar gráficos.

**Nota:** reemplazar `ruta/a/la/base_de_datos.db` por la ubicación real de la base de datos.
