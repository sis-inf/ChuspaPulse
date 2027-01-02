# Changelog

Todos los cambios importantes de este proyecto serán documentados en este archivo.

El formato está basado en [Keep a Changelog](https://keepachangelog.com/es/1.1.0/)
y este proyecto sigue el versionado [SemVer](https://semver.org/lang/es/).

## [Unreleased]

### Corregido
- fix(http): detectar errores de apertura del socket HTTP y finalizar con código de salida distinto de cero (#2146).

### Añadido
- fix(build): compilar el colector de red de Windows y enlazar iphlpapi (#2157)
- fix(config): aplicar sampler.intervalo_segundos al recibir SIGHUP sin reiniciar el agente (#2154)
- feat(collectors): normalizar metricas de carga promedio de 1 5 y 15 minutos en loadavg_collector (#1435)
- fix(http): activar endpoint GET /config (#833)
- fix(collectors): instanciar collectors de procesos, loadavg, uptime y temperatura (#825)
- fix(http): activar endpoint GET /alerts (#837)
- Documentación inicial del proyecto
- Organización inicial de directorios
- Configuración base del sistema
- feat(collector): implementar recolector de métricas de uso de CPU del sistema.
- feat(collector): añadir recolector de estadísticas de consumo de memoria RAM.
- feat(collector): agregar recolector de espacio disponible y uso de almacenamiento en disco.
- feat(collector): implementar recolector de métricas de red para tráfico de interfaces.
- feat(formatter): añadir formateador de salida en formato estructurado JSON.
- feat(formatter): implementar formateador compatible con la exposición de métricas de Prometheus.
- feat(storage): agregar módulo de almacenamiento persistente local para las métricas recolectadas.
- feat(http): implementar handlers HTTP para la exposición de endpoints del servidor de monitoreo.
- Persistencia del historial de alertas en SQLite y endpoint GET /alerts/history (#839)

## [0.1.0] - 2026-04-22

### Añadido

- Inicio del proyecto Pulso
- Creación del repositorio

### Corregido
- fix(config): rechazar el host vacío del servidor durante la carga de configuración (#2147).
