# Manual de Usuario de ChuspaPulse

## Propósito de este manual

Este manual explica, paso a paso, cómo instalar, ejecutar y operar ChuspaPulse sin necesidad de leer el código fuente. Es la puerta de entrada a la documentación de usuario: aquí encontrarás qué hace el agente, por dónde empezar según lo que necesitas y el índice de los 13 capítulos.

> **Nota:** la carpeta `docs/` también contiene documentos técnicos (arquitectura, diseño de clases, decisiones, etc.). Este manual no los reemplaza: está escrito para quien usa y opera ChuspaPulse.

## ¿Qué hace ChuspaPulse?

ChuspaPulse es un agente de monitoreo escrito en C++17. Lee las métricas del sistema operativo (CPU, memoria, disco, red, procesos, carga y uptime; batería y temperatura solo si el equipo tiene esos sensores) y las entrega con bajo consumo de recursos. Tiene dos modos de uso:

- **`--once`:** hace una sola lectura, la imprime en la salida estándar y termina. Es útil para probar y para scripts. Formatos disponibles: JSON, CSV, Prometheus y texto.
- **Modo continuo (sin `--once`):** muestrea cada cierto intervalo, guarda los snapshots en una base SQLite y expone una API HTTP (por defecto en el puerto `8080`). La configuración está en `pulso.toml`.

## ¿A quién está dirigido?

| Audiencia | Qué necesita | Capítulos recomendados |
| :--- | :--- | :--- |
| **Usuario** que quiere probar el agente en su equipo | Instalarlo, hacer una lectura y entender el resultado | 01, 02, 04, 13 |
| **Operador** que monitorea uno o varios servidores | Configurarlo, dejarlo corriendo como servicio y conectarlo a Prometheus y Grafana | 01, 03, 06, 08, 09, 11 |
| **Cualquiera con un problema** | Diagnosticar errores comunes | 12 y 13 |

## Plataformas soportadas

| Plataforma | Estado | Qué significa para ti |
| :--- | :---: | :--- |
| **Linux (kernel 5.4 o superior)** | Soportado | Es la plataforma de referencia. Los colectores leen de `/proc`, `/sys` y `statvfs`. Los comandos y ejemplos de este manual se probaron en Linux (Ubuntu). |
| **Docker** | Disponible (contenedor Linux) | El repositorio incluye un `Dockerfile` y un `deploy/docker-compose.yml` con ChuspaPulse, Prometheus y Grafana, pensado para demos, laboratorios y pruebas. El agente corre dentro de un contenedor Linux. |
| **Windows 10/11** | En desarrollo, con límites | Existen colectores de CPU y uptime en `src/platform/windows/`, pero todavía no están integrados en la ejecución principal: el programa usa los colectores de Linux. No uses Windows para monitoreo real. Si necesitas probar en Windows, usa Docker o WSL, y ten en cuenta que en esos entornos puede faltar información de sensores. Además, el *load average* de Windows es una aproximación y **no es comparable** con el de Linux. |
| **macOS** | No soportado | No existen colectores nativos para macOS. |

Más detalle técnico: [Comparativa de plataformas](../comparativa-plataformas.md) y [Límites conocidos](../limites-conocidos.md).

## Rutas rápidas de lectura

### Ruta A: primer uso local (unos minutos, en tu equipo)

Para ver ChuspaPulse funcionando en tu propia máquina Linux:

1. [Capítulo 1. Instalación](01-instalacion-linux-windows-docker/README.md): compilar el programa.
2. [Capítulo 2. Primer uso](02-primer-uso-y-modo-once/README.md): ejecutar `--once` y leer el resultado.
3. [Capítulo 4. Métricas disponibles](04-metricas-disponibles/README.md): entender qué significa cada valor.
4. Si algo falla: [Capítulo 12. Solución de problemas y FAQ](12-solucion-de-problemas-y-faq/README.md).

### Ruta B: monitoreo en un servidor con Prometheus y Grafana

Para dejar ChuspaPulse corriendo de forma permanente y visualizar sus métricas:

1. [Capítulo 1. Instalación](01-instalacion-linux-windows-docker/README.md), incluida la opción con Docker.
2. [Capítulo 3. Configuración](03-configuracion-pulso-toml/README.md): ajustar `pulso.toml`.
3. [Capítulo 6. API HTTP](06-api-http/README.md): comprobar `/health` y `/ready`.
4. [Capítulo 8. Integración con Prometheus](08-integracion-con-prometheus/README.md): recolectar las métricas.
5. [Capítulo 9. Dashboards en Grafana](09-dashboards-en-grafana/README.md): visualizarlas.
6. [Capítulo 11. Ejecución como servicio en producción](11-ejecucion-como-servicio-en-produccion/README.md): que arranque solo y se reinicie si falla.

## Tabla de contenidos

| N.º | Capítulo | Para qué sirve |
| :---: | :--- | :--- |
| 01 | [Instalación en Linux, Windows y Docker](01-instalacion-linux-windows-docker/README.md) | Requisitos, compilación y opciones de instalación |
| 02 | [Primer uso y modo `--once`](02-primer-uso-y-modo-once/README.md) | Hacer una lectura y entender la salida |
| 03 | [Configuración con `pulso.toml`](03-configuracion-pulso-toml/README.md) | Puerto, base de datos e intervalo de muestreo |
| 04 | [Métricas disponibles](04-metricas-disponibles/README.md) | Qué mide el agente y en qué unidades |
| 05 | [Formatos de salida](05-formatos-de-salida/README.md) | JSON, CSV, Prometheus y texto |
| 06 | [API HTTP](06-api-http/README.md) | Endpoints de salud, métricas e historial |
| 07 | [Almacenamiento SQLite y retención](07-almacenamiento-sqlite-y-retencion/README.md) | Dónde se guardan los datos y cuánto tiempo |
| 08 | [Integración con Prometheus](08-integracion-con-prometheus/README.md) | Configurar el scraping |
| 09 | [Dashboards en Grafana](09-dashboards-en-grafana/README.md) | Importar y leer el dashboard |
| 10 | [Seguridad y acceso](10-seguridad-y-acceso/README.md) | Proteger la API |
| 11 | [Ejecución como servicio en producción](11-ejecucion-como-servicio-en-produccion/README.md) | Servicio, reinicios y rotación de logs |
| 12 | [Solución de problemas y preguntas frecuentes](12-solucion-de-problemas-y-faq/README.md) | Errores comunes y cómo resolverlos |
| 13 | [Glosario para usuarios](13-glosario-para-usuarios/README.md) | Términos explicados en lenguaje sencillo |

## Cómo leer los capítulos

- Cada capítulo indica sus **requisitos previos** al comienzo y termina con enlaces al capítulo anterior, al siguiente y a este índice.
- Los comandos se muestran en bloques de código listos para copiar y pegar.
- Si encuentras un término que no conoces, consulta el [Glosario](13-glosario-para-usuarios/README.md).

## Más información

- [README del proyecto](../../README.md)
- [Guía de instalación técnica](../instalacion.md)
- [Índice general de la documentación](../indice-general.md)
