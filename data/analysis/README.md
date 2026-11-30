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
