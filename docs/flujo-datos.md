# Flujo de datos en el sistema ChuspaPulse

## Introducción

Este documento describe cómo fluye la información dentro de ChuspaPulse, desde la obtención de métricas del sistema operativo hasta su almacenamiento, evaluación de alertas y exposición mediante la API HTTP para clientes externos.

## 1. Fuentes de datos

Los collectors obtienen información directamente del sistema operativo mediante archivos virtuales de Linux y llamadas a funciones del sistema.

Las principales fuentes utilizadas son:

- `/proc/stat`: estadísticas de CPU y procesos.
- `/proc/loadavg`: promedio de carga.
- `/proc/uptime`: tiempo de actividad.
- `/proc/meminfo`: información de memoria RAM.
- `/sys/class/thermal/thermal_zone0/temp`: temperatura.
- `statvfs()`: uso de disco.
- Interfaces de red del sistema.

## 2. Recolección de datos

Cada collector es responsable de una categoría específica de métricas, como:

- CPU.
- Memoria RAM.
- Disco.
- Red.
- Procesos.
- Temperatura.
- Uptime.
- Carga promedio.

Los collectors leen las fuentes del sistema y transforman los datos obtenidos en métricas utilizables por la aplicación.

### Componentes involucrados

- Collectors.
- Interfaz `ICollector`.
- APIs del sistema operativo.
- Archivos virtuales de Linux.

## 3. Procesamiento de datos

El componente `SystemMonitor::collectAll()` coordina la recolección de los collectors registrados y combina las métricas obtenidas para construir un `Snapshot` que representa el estado del sistema en un momento determinado.

### Componentes involucrados

- `SystemMonitor`.
- `collectAll()`.
- `Snapshot`.
- Collectors registrados.

## 4. Muestreo de datos

El `Sampler` ejecuta la recolección de métricas de forma periódica utilizando un hilo dedicado.

La frecuencia de muestreo depende de la configuración del sistema.

### Componentes involucrados

- `Sampler`.
- Configuración del sistema.
- `SystemMonitor`.

## 5. Almacenamiento de datos

El componente `Storage` almacena los snapshots generados por el sistema en la base de datos para permitir consultas históricas y análisis posteriores.

Sus responsabilidades incluyen:

- Guardar métricas.
- Recuperar el último snapshot.
- Consultar históricos.
- Calcular promedios.
- Exportar información.

### Componentes involucrados

- `Storage`.
- Base de datos SQLite.
- Snapshots.

## 6. Evaluación de alertas

Después de la recolección de métricas mediante `collectAll()`, el sistema genera un snapshot con el estado actual de los recursos monitoreados.

Este snapshot es enviado al `GestorAlertas`, encargado de gestionar las alertas configuradas.

Cada instancia de `AlertaUmbral` compara los valores actuales con los límites definidos. Cuando una condición supera el umbral establecido, el gestor ejecuta el callback correspondiente y registra el evento para su posterior análisis.

### Componentes involucrados

- `collectAll()`.
- `SystemMonitor`.
- `Snapshot`.
- `GestorAlertas`.
- `AlertaUmbral`.
- Callback de alerta.
- Sistema de logs.

## 7. Exportación de datos

Las métricas almacenadas pueden exportarse para realizar análisis externos o conservar información.

El componente `Storage` recupera la información disponible y utiliza la función `exportToCSV()` para generar un archivo CSV que posteriormente se guarda en disco.

### Componentes involucrados

- `Storage`.
- `exportToCSV()`.
- Generador CSV.
- Sistema de archivos.

## 8. Servidor HTTP

El servidor HTTP permite exponer las métricas y configuraciones del sistema mediante endpoints accesibles para clientes externos.

### Endpoints disponibles

- **`/metrics`:** devuelve las métricas actuales del sistema.
- **`/history`:** devuelve métricas históricas almacenadas.
- **`/health`:** permite verificar el estado general del servicio.
- **`/config`:** expone información relacionada con la configuración activa.
- **`/alerts`:** permite consultar información relacionada con las alertas.
- **`/metrics/prometheus`:** expone métricas en formato compatible con Prometheus.

## 9. Clientes HTTP

Los datos expuestos por el servidor pueden ser consumidos por:

- Navegadores web.
- Dashboards.
- Scripts automatizados.
- Herramientas de monitoreo.
- Sistemas externos.

Estos clientes realizan solicitudes HTTP y reciben la información proporcionada por ChuspaPulse.

## 10. Diagrama general del flujo de datos

```mermaid
flowchart TD
    A["Fuentes del sistema: /proc, /sys y statvfs"] --> B["Collectors"]
    B --> C["SystemMonitor::collectAll()"]
    C --> D["Snapshot"]
    D --> E["Sampler"]
    E --> F["Storage"]
    F --> G["Base de datos SQLite"]
    F --> H["Exportación CSV"]
    D --> I["GestorAlertas"]
    I --> J["Evaluación de AlertaUmbral"]
    J --> K["Callbacks y logs"]
    G --> L["Servidor HTTP"]
    L --> M["Endpoints HTTP"]
    M --> N["Clientes externos"]
```

## 11. Resumen del flujo

El flujo de datos de ChuspaPulse comienza con la lectura de información del sistema operativo mediante los collectors. Posteriormente, `SystemMonitor` coordina la recolección y construye un snapshot.

El `Sampler` ejecuta este proceso periódicamente y los datos se almacenan mediante `Storage`. Los snapshots también pueden utilizarse para evaluar alertas y exportar información a CSV.

Finalmente, el servidor HTTP permite consultar las métricas, históricos, configuraciones y alertas mediante sus endpoints, facilitando el acceso a clientes externos.