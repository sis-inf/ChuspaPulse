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
| **Usuario** que quiere probar el agente en su equipo | Instalarlo, hacer una lectura y entender el resultado | 01, 02, 05, 13 |
| **Operador** que monitorea uno o varios servidores | Configurarlo, consultar datos, gestionar alertas y visualizar métricas | 01, 03, 04, 06, 07, 08, 09, 10, 11 |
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

1. [Capítulo 01. Instalación en Linux, Docker y estado en Windows](01-instalacion-linux-windows-docker/README.md): preparar el entorno e instalar el programa.
2. [Capítulo 02. Primeros pasos y modo de captura única (`--once`)](02-primeros-pasos-y-modo-once/README.md): ejecutar `--once` y leer el resultado.
3. [Capítulo 05. Guía de métricas y colectores](05-guia-de-metricas-y-colectores/README.md): entender qué mide el agente.
4. Si algo falla: [Capítulo 12. Solución de problemas y preguntas frecuentes](12-solucion-de-problemas-y-faq/README.md).

### Ruta B: monitoreo en un servidor con Prometheus y Grafana

Para dejar ChuspaPulse corriendo de forma permanente y visualizar sus métricas:

1. [Capítulo 01. Instalación en Linux, Docker y estado en Windows](01-instalacion-linux-windows-docker/README.md): preparar el entorno, incluida la opción con Docker.
2. [Capítulo 03. Guía completa de opciones de la línea de comandos](03-guia-completa-de-opciones-cli/README.md): conocer las opciones disponibles.
3. [Capítulo 04. Configuración con pulso.toml y variables de entorno](04-configuracion-con-pulso-toml-y-env/README.md): ajustar la configuración.
4. [Capítulo 06. Uso del servidor HTTP y endpoints](06-uso-del-servidor-http-y-endpoints/README.md): consultar `/health` y `/ready`.
5. [Capítulo 07. Consulta de historial y SQLite](07-consulta-de-historial-y-sqlite/README.md): consultar los datos almacenados.
6. [Capítulo 08. Configuración y monitoreo de alertas](08-configuracion-y-monitoreo-de-alertas/README.md): configurar y supervisar alertas.
7. [Capítulo 09. Exportación y formatos de salida (JSON, CSV y Prometheus)](09-exportacion-y-formatos-de-salida/README.md): exportar métricas.
8. [Capítulo 10. Integración con Prometheus y Grafana](10-integracion-con-prometheus-y-grafana/README.md): visualizar las métricas.
9. [Capítulo 11. Ejecución como servicio en producción](11-ejecucion-como-servicio-en-produccion/README.md): configurar el inicio automático y los reinicios.

## Tabla de contenidos

| N.º | Capítulo | Para qué sirve |
| :---: | :--- | :--- |
| 01 | [Instalación en Linux, Docker y estado en Windows](01-instalacion-linux-windows-docker/README.md) | Requisitos, compilación y opciones de instalación |
| 02 | [Primeros pasos y modo de captura única (`--once`)](02-primeros-pasos-y-modo-once/README.md) | Ejecutar una lectura y entender la salida |
| 03 | [Guía completa de opciones de la línea de comandos](03-guia-completa-de-opciones-cli/README.md) | Consultar las opciones y parámetros de la CLI |
| 04 | [Configuración con pulso.toml y variables de entorno](04-configuracion-con-pulso-toml-y-env/README.md) | Configurar el comportamiento del agente |
| 05 | [Guía de métricas y colectores](05-guia-de-metricas-y-colectores/README.md) | Conocer las métricas disponibles y cómo se obtienen |
| 06 | [Uso del servidor HTTP y endpoints](06-uso-del-servidor-http-y-endpoints/README.md) | Consultar los endpoints HTTP |
| 07 | [Consulta de historial y SQLite](07-consulta-de-historial-y-sqlite/README.md) | Consultar el historial y los datos almacenados |
| 08 | [Configuración y monitoreo de alertas](08-configuracion-y-monitoreo-de-alertas/README.md) | Configurar y supervisar las alertas |
| 09 | [Exportación y formatos de salida (JSON, CSV y Prometheus)](09-exportacion-y-formatos-de-salida/README.md) | Exportar datos en distintos formatos |
| 10 | [Integración con Prometheus y Grafana](10-integracion-con-prometheus-y-grafana/README.md) | Recolectar y visualizar métricas |
| 11 | [Ejecución como servicio en producción](11-ejecucion-como-servicio-en-produccion/README.md) | Ejecutar el agente como servicio |
| 12 | [Solución de problemas y preguntas frecuentes](12-solucion-de-problemas-y-faq/README.md) | Identificar y resolver errores comunes |
| 13 | [Glosario de monitoreo para usuarios](13-glosario-para-usuarios/README.md) | Consultar términos de monitoreo en lenguaje sencillo |

## Cómo leer los capítulos

- Cada capítulo indica sus **requisitos previos** al comienzo y termina con enlaces al capítulo anterior, al siguiente y a este índice.
- Los comandos se muestran en bloques de código listos para copiar y pegar.
- Si encuentras un término que no conoces, consulta el [Glosario de monitoreo para usuarios](13-glosario-para-usuarios/README.md).

## Más información

- [README del proyecto](../../README.md)
- [Guía de instalación técnica](../instalacion.md)
- [Índice general de la documentación](../indice-general.md)
