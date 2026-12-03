# FinOps: estimación de costos y dimensionamiento para monitoreo de flotas

## 1. Objetivo

Este documento presenta una estimación de los recursos y costos asociados al despliegue de ChuspaPulse en flotas de 10, 50 y 500 nodos.

Se analizan:

- Consumo de CPU y memoria RAM por agente.
- Crecimiento del almacenamiento SQLite local.
- Almacenamiento centralizado mediante Prometheus TSDB.
- Impacto de los intervalos de muestreo de 15 y 60 segundos.
- Comparación económica con Datadog y New Relic.
- Recomendaciones para optimizar costos mediante prácticas FinOps.

**Nota:** Las cifras de este documento son estimaciones de planificación, no resultados de un benchmark realizado sobre una flota real. Los valores pueden variar según el hardware, los collectors habilitados, la cardinalidad de las métricas y la carga de trabajo.

## 2. Supuestos de dimensionamiento

Para realizar los cálculos se utilizan los siguientes supuestos:

| Parámetro | Valor utilizado |
|---|---:|
| Días por mes | 30 |
| Nodos monitoreados | 10, 50 y 500 |
| Intervalos de muestreo | 15 y 60 segundos |
| Series Prometheus por nodo | 12 |
| Tamaño promedio Prometheus | 1-2 bytes por muestra |
| Crecimiento SQLite base | 1,7-2,6 MB/día a 10 segundos |

La referencia de 12 series por nodo es un supuesto simplificado basado en las métricas descritas en la documentación de ChuspaPulse. El número real depende de los collectors y de las etiquetas utilizadas.

## 3. Consumo de CPU y RAM por nodo

ChuspaPulse está diseñado como un agente ligero. La documentación de rendimiento del proyecto establece los siguientes valores de referencia:

| Recurso | Consumo estimado |
|---|---:|
| RAM en reposo | 15-25 MB |
| RAM durante muestreo | 20-30 MB |
| RAM máxima | 40-50 MB |
| CPU en reposo | Menor a 0,1 % de un núcleo |
| CPU durante muestreo | 1-3 % durante 50-100 ms |
| CPU promedio de referencia | Menor a 0,5 % de un núcleo |

El consumo depende del número de collectors activos, de la frecuencia de muestreo y de las operaciones de entrada/salida.

### 3.1 Estimación de RAM por flota

Para dimensionar la memoria se considera un consumo operativo de 20-30 MB por agente.

| Nodos | RAM estimada |
|---:|---:|
| 10 | 200-300 MB |
| 50 | 1.000-1.500 MB |
| 500 | 10.000-15.000 MB |

Estos valores representan la suma de la memoria utilizada por los agentes distribuidos en los nodos. No corresponden a la RAM de un servidor centralizado.

### 3.2 Estimación de CPU

Tomando como referencia un promedio máximo de 0,5 % de un núcleo por agente:

| Nodos | CPU agregada estimada |
|---:|---:|
| 10 | 0,05 núcleos |
| 50 | 0,25 núcleos |
| 500 | 2,5 núcleos |

La CPU agregada representa una suma teórica del consumo distribuido entre los servidores, no la cantidad de núcleos que necesita un único servidor.

## 4. Crecimiento del almacenamiento SQLite

Cada agente conserva sus snapshots localmente mediante SQLite. El crecimiento de la base de datos depende principalmente del número de registros generados y del intervalo de muestreo.

La documentación de rendimiento establece un crecimiento aproximado de 1,7-2,6 MB diarios con un intervalo de 10 segundos.

Para estimar el crecimiento con otros intervalos se utiliza una aproximación lineal:

**Fórmula:**

`C = C10 × (10 / I) × D`

Donde:

- `C`: crecimiento estimado en MB.
- `C10`: crecimiento diario de referencia a 10 segundos.
- `I`: intervalo de muestreo en segundos.
- `D`: cantidad de días.

### 4.1 Crecimiento mensual por nodo

| Intervalo | Crecimiento diario | Crecimiento mensual |
|---|---:|---:|
| 15 segundos | 1,13-1,73 MB | 34-52 MB |
| 60 segundos | 0,28-0,43 MB | 8,5-13 MB |

### 4.2 Crecimiento mensual por flota

| Nodos | 15 segundos | 60 segundos |
|---:|---:|---:|
| 10 | 340-520 MB | 85-130 MB |
| 50 | 1,7-2,6 GB | 425-650 MB |
| 500 | 17-26 GB | 4,25-6,5 GB |

Los valores representan el almacenamiento agregado de las bases SQLite locales de todos los agentes.

No incluyen logs, binarios, copias de seguridad ni espacio temporal utilizado durante operaciones de mantenimiento.

## 5. Dimensionamiento de Prometheus TSDB

Prometheus almacena las muestras de las métricas recibidas mediante scraping. Su documentación oficial indica un consumo aproximado de 1-2 bytes por muestra, aunque el uso real depende de la compresión, las etiquetas y la estructura de las series.

Para este análisis se consideran 12 series por nodo.

### 5.1 Fórmula de cálculo

`M = N × S × (86400 / I) × D`

Donde:

- `M`: cantidad de muestras.
- `N`: cantidad de nodos.
- `S`: series por nodo.
- `I`: intervalo de scraping en segundos.
- `D`: días de retención.

El espacio estimado es:

`E = M × B`

Donde `B` representa entre 1 y 2 bytes por muestra.

### 5.2 Muestras generadas por nodo

| Intervalo | Muestras diarias | Muestras mensuales |
|---|---:|---:|
| 15 segundos | 69.120 | 2.073.600 |
| 60 segundos | 17.280 | 518.400 |

### 5.3 Almacenamiento mensual estimado

| Nodos | 15 segundos | 60 segundos |
|---:|---:|---:|
| 10 | 20,7-41,5 MB | 5,2-10,4 MB |
| 50 | 103,7-207,4 MB | 25,9-51,8 MB |
| 500 | 1,04-2,07 GB | 259-518 MB |

Las estimaciones consideran únicamente las muestras y no representan el tamaño total garantizado de un servidor Prometheus.

Para dimensionar el disco de producción también se debe contemplar el WAL, los bloques, los índices, los chunks en memoria y el espacio temporal de compactación. Se recomienda realizar pruebas de carga y reservar capacidad adicional.

## 6. Impacto del intervalo de muestreo

El intervalo de muestreo tiene un efecto directo sobre la cantidad de datos generados.

| Característica | 15 segundos | 60 segundos |
|---|---|---|
| Resolución temporal | Alta | Moderada |
| Muestras generadas | 4 veces más | Referencia |
| Almacenamiento | Mayor | Menor |
| Tráfico de scraping | Mayor | Menor |
| Detección de eventos breves | Más adecuada | Menos adecuada |
| Uso recomendado | Monitoreo detallado | Monitoreo general |

Un intervalo de 15 segundos permite observar cambios con mayor frecuencia, pero genera aproximadamente cuatro veces más muestras que uno de 60 segundos.

Para una flota de 500 nodos, utilizar 60 segundos puede reducir considerablemente el almacenamiento y el tráfico de red cuando no se necesita una resolución temporal elevada.

## 7. Comparación de costos con soluciones SaaS

Se comparan los costos de referencia de Datadog Infrastructure Pro y New Relic.

Los precios están expresados en dólares estadounidenses y deben verificarse antes de contratar, ya que pueden cambiar según región, modalidad de facturación, descuentos y servicios adicionales.

### 7.1 Datadog Infrastructure Pro

Datadog publica un precio de referencia de:

- USD 15 por host al mes con facturación anual.
- USD 18 por host al mes con facturación mensual o bajo demanda.

Estimación utilizando la tarifa anual:

| Nodos | Costo mensual |
|---:|---:|
| 10 | USD 150 |
| 50 | USD 750 |
| 500 | USD 7.500 |

Esta estimación considera únicamente Infrastructure Pro. No incluye productos adicionales, métricas personalizadas u otros servicios facturables.

### 7.2 New Relic

New Relic utiliza un modelo basado en ingestión de datos y usuarios, en lugar de cobrar directamente por cada host.

Su modalidad gratuita incluye:

- 100 GB de ingestión mensual.
- Un usuario Full Platform.
- Usuarios Basic ilimitados.

Después de superar los 100 GB mensuales, los precios publicados para Standard y Pro son:

| Modalidad | Precio adicional |
|---|---:|
| Original Data | USD 0,40/GB |
| Data Plus | USD 0,60/GB |

La fórmula de estimación es:

`Costo = max(0, GB_ingestados - 100) × precio_por_GB`

El costo final también puede incluir usuarios y servicios adicionales.

No es correcto convertir directamente el tamaño de Prometheus TSDB en GB facturables de New Relic, porque el volumen facturado depende de los datos enviados y procesados por su plataforma.

### 7.3 Comparación general

| Criterio | ChuspaPulse + Prometheus | Datadog | New Relic |
|---|---|---|---|
| Modelo de costos | Infraestructura propia | Por host y productos | Por ingestión y usuarios |
| Costo por host | Sin licencia por host | USD 15/mes anual | No cobra por host |
| Almacenamiento | Administrado por el operador | Según producto contratado | Según ingestión y retención |
| Control de infraestructura | Alto | Administrado por proveedor | Administrado por proveedor |
| Escalabilidad | Depende de recursos propios | Servicio administrado | Servicio administrado |

ChuspaPulse con Prometheus evita una tarifa SaaS por host, pero requiere considerar el costo de servidores, discos, administración, mantenimiento, respaldos y personal técnico.

Por ello, no debe interpretarse como una solución sin costo, sino como una alternativa cuyo gasto depende de la infraestructura operada.

## 8. Recomendaciones FinOps

### 8.1 Política de retención

Se recomienda establecer períodos de retención según las necesidades operativas:

| Tipo de entorno | Retención sugerida |
|---|---:|
| Desarrollo | 7 días |
| Producción general | 30 días |
| Análisis histórico | 90 días |

La retención de SQLite debe configurarse mediante las opciones disponibles en ChuspaPulse. En Prometheus se puede establecer mediante sus opciones de almacenamiento.

### 8.2 Downsampling

El downsampling permite reducir la resolución de los datos históricos sin eliminar completamente las tendencias.

Se recomienda:

- Mantener datos detallados durante los últimos 30-90 días.
- Compactar datos históricos cuando sea necesario conservar tendencias.
- Evitar conservar indefinidamente muestras de alta resolución.
- Realizar copias de seguridad antes de activar o modificar procesos destructivos.

En ChuspaPulse, el downsampling puede conservar promedios horarios de los snapshots antiguos.

### 8.3 Control de cardinalidad de etiquetas

La cardinalidad representa la cantidad de series temporales diferentes generadas por las combinaciones de métricas y etiquetas.

Para reducir el consumo:

- Utilizar etiquetas estables como `hostname`, `environment` y `region`.
- Evitar etiquetas con valores que cambian constantemente.
- No utilizar identificadores de solicitudes, timestamps o UUID como etiquetas.
- Limitar las combinaciones de etiquetas innecesarias.
- Revisar periódicamente las series activas en Prometheus.

Una cardinalidad elevada incrementa el uso de memoria, almacenamiento y recursos de procesamiento.

### 8.4 Dimensionamiento progresivo

Se recomienda desplegar la solución de manera gradual:

1. Comenzar con una flota de 10 nodos.
2. Medir CPU, RAM, almacenamiento y tráfico.
3. Validar las estimaciones con intervalos de 15 y 60 segundos.
4. Escalar a 50 nodos y revisar el comportamiento.
5. Realizar una prueba de carga antes de desplegar en 500 nodos.

Este procedimiento permite ajustar los recursos antes de asumir costos de infraestructura mayores.

## 9. Conclusiones

El dimensionamiento de ChuspaPulse depende principalmente de la frecuencia de muestreo, el número de métricas recolectadas y la política de retención.

Los resultados estimados muestran que:

- El consumo de RAM del agente es reducido y se distribuye entre los nodos monitoreados.
- SQLite presenta un crecimiento aproximadamente lineal según la frecuencia de muestreo.
- Prometheus permite centralizar las métricas, pero requiere controlar la retención y la cardinalidad.
- Un intervalo de 60 segundos reduce aproximadamente un 75 % de las muestras respecto a uno de 15 segundos.
- Datadog presenta un costo predecible por host, mientras que New Relic depende de la ingestión y los usuarios.
- La combinación de retención, downsampling y control de cardinalidad permite reducir el costo operativo.

Las cifras deben validarse mediante pruebas reales antes de utilizarse como presupuesto definitivo.

## 10. Referencias

- ChuspaPulse. (s. f.). *Rendimiento y requisitos de hardware*. `docs/rendimiento.md`.
- ChuspaPulse. (s. f.). *Política de retención y purga automática de datos*. `docs/retencion-de-datos.md`.
- ChuspaPulse. (s. f.). *Downsampling: compactación de datos antiguos*. `docs/downsampling.md`.
- Prometheus. (s. f.). *Storage*. https://prometheus.io/docs/prometheus/latest/storage/
- Datadog. (s. f.). *Pricing*. https://www.datadoghq.com/pricing/list/
- New Relic. (s. f.). *Pricing*. https://newrelic.com/info/pricing