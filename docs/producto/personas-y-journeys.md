# User Personas y User Journeys de ChuspaPulse

## Propósito y alcance

Este documento define para quién se construye ChuspaPulse y cómo lo adopta cada perfil. Sirve para decidir qué capacidades de monitoreo priorizar y contiene:

1. El estado real de los colectores y endpoints.
2. Tres User Personas.
3. Tres User Journeys con sus fricciones.
4. Un resumen de fricciones y oportunidades de mejora.

> **Aviso:** las personas son **perfiles ficticios** (proto-personas) basados en los casos de uso del proyecto. No provienen de entrevistas, por lo que sus objetivos y frustraciones son hipótesis que conviene validar con usuarios reales.

**Método.** Los recorridos se ejecutaron en Linux con la versión 0.1.0 de la rama `dev` (commit `35b82c0`): se compiló el agente, se probaron `--once`, las alertas y todos los endpoints, y se conectó Prometheus 2.54.1. Las consultas del dashboard de Grafana se ejecutaron directamente en Prometheus, sin abrir Grafana. Lo relativo a Windows procede de la revisión del código, no de una prueba.

## 1. Qué ofrece ChuspaPulse hoy

### 1.1 Colectores

El modo continuo guarda las lecturas en SQLite y publica por HTTP solo las columnas que existen en esa base. Por eso ofrece menos métricas que `--once`.

| Colector | Métricas en `--once` | En modo continuo | Fuente en Windows |
| :--- | :--- | :--- | :--- |
| CPU | `cpu.usage`, `cpu.cores` | Sí | API de Windows |
| Memoria | `memory.used` | Sí. El total y la memoria disponible se publican como `0` | Pendiente: lee `/proc` |
| Disco | `disk.total`, `disk.used`, `disk.free` | Sí | API de Windows |
| Red | `net.rx`, `net.tx` | Se publica siempre como `0` | Pendiente: lee `/proc` |
| Procesos | `procesos.running`, `procesos.blocked`, `procesos.total` | No | Pendiente: lee `/proc` |
| Carga | `loadavg.1`, `loadavg.5`, `loadavg.15` | No | Pendiente: lee `/proc` |
| Uptime | `uptime.seconds` | No | Pendiente: el registro usa el que lee `/proc` |
| Temperatura | `temperatura.cpu`, si hay sensor | No | Pendiente: lee `/sys` |
| Batería | `bateria.porcentaje`, `bateria.cargando`, si hay batería | No | Pendiente: lee `/sys` |

### 1.2 Endpoints HTTP

Solo están disponibles en modo continuo, por defecto en el puerto `8080`.

| Endpoint | Para qué sirve |
| :--- | :--- |
| `GET /health` | Estado, tiempo en marcha, versión y nombre del equipo |
| `GET /ready` | Indica si el almacenamiento y el muestreo están listos |
| `GET /version` | Versión del agente |
| `GET /config` | Intervalo, puerto, nivel de log y formato |
| `GET /metrics` y `GET /metrics/prometheus` | Última lectura en formato Prometheus |
| `GET /metrics/history` | Historial de lecturas (`desde`, `hasta`, `limite`) |
| `GET /alerts` | Alertas activas |
| `GET /alerts/history` | Alertas registradas (`limite`, `offset`) |
| `GET /processes/top` | Procesos con mayor uso de CPU y memoria (`limit`) |

## 2. User Personas

### 2.1 Marcos, SysAdmin de un laboratorio Linux

> «Quiero saber qué equipo está fallando antes de que empiece la clase».

| Aspecto | Descripción |
| :--- | :--- |
| **Contexto** | Mantiene unos 30 equipos Linux de un laboratorio universitario, sin un equipo de apoyo |
| **Nivel técnico** | Alto en Linux, Bash y SSH; básico en C++ y CMake |
| **Objetivos** | Detectar discos llenos y equipos saturados; automatizar revisiones con scripts |
| **Frustraciones** | Herramientas pesadas para equipos antiguos; instalar lo mismo muchas veces |
| **Qué usaría** | `--once` con JSON o CSV, alertas por umbral y `/alerts/history` |
| **Qué lo haría abandonar** | Tener que compilar en cada equipo o recibir datos engañosos |
| **Señal de éxito** | Revisa todo el laboratorio con un script y sin instalar un servidor central |

### 2.2 Lucía, SRE/DevOps de infraestructura ligera

> «Si un agente nuevo no se integra con lo que ya tengo, no lo instalo».

| Aspecto | Descripción |
| :--- | :--- |
| **Contexto** | Opera servidores pequeños y contenedores que ya se supervisan con Prometheus y Grafana |
| **Nivel técnico** | Alto en redes, contenedores y observabilidad |
| **Objetivos** | Añadir métricas del sistema con poco consumo; mantener despliegues repetibles y seguros |
| **Frustraciones** | Servicios expuestos sin autenticación; paneles con datos incompletos |
| **Qué usaría** | `/metrics/prometheus`, `/health`, `/ready` y los archivos de `deploy/` |
| **Qué la haría abandonar** | No poder proteger la API o que falten métricas básicas en Grafana |
| **Señal de éxito** | El target aparece `UP` y el dashboard se llena sin modificar consultas |

### 2.3 Elena, docente de Sistemas Operativos y Redes

> «Necesito que el estudiante vea de dónde sale cada número».

| Aspecto | Descripción |
| :--- | :--- |
| **Contexto** | Imparte prácticas en laboratorio y sus estudiantes usan portátiles con Linux o Windows |
| **Nivel técnico** | Alto en teoría de sistemas; medio en administración de servicios |
| **Objetivos** | Relacionar `/proc` y `/sys` con métricas reales; mostrar una API HTTP sencilla |
| **Frustraciones** | Perder tiempo de clase instalando; resultados distintos en cada equipo |
| **Qué usaría** | `--once --format text` o `json`, `/processes/top` y el código de los colectores |
| **Qué la haría abandonar** | Que la mitad de la clase no pueda seguir la práctica en Windows |
| **Señal de éxito** | Cada estudiante obtiene su primera lectura y la explica en la misma sesión |

### 2.4 Comparación de necesidades

| Necesidad | Marcos | Lucía | Elena |
| :--- | :-: | :-: | :-: |
| Instalación rápida | Alta | Media | Alta |
| Salida para scripts | Alta | Media | Media |
| Alertas | Alta | Media | Baja |
| Prometheus y Grafana | Baja | Alta | Media |
| Seguridad HTTP | Media | Alta | Media |
| Soporte de Windows | Baja | Baja | Alta |

## 3. User Journeys

### 3.1 Journey 1: instalación y primera lectura con `--once`

**Persona principal:** Elena. **También aplica a:** Marcos.
**Objetivo:** pasar de no tener nada instalado a explicar una lectura del equipo.

| Etapa | Qué hace | Qué espera | Fricción encontrada |
| :--- | :--- | :--- | :--- |
| 1. Descubrir | Lee el [README](../../README.md) y comprueba los requisitos | Saber si funciona en su equipo | El README indica que Windows está en desarrollo, pero [requerimientos](../requerimientos.md) lo presenta como compatible |
| 2. Compilar | Ejecuta `cmake -S . -B build && cmake --build build` | Terminar en pocos minutos | La primera compilación descarga las dependencias: en la prueba tardó más de 10 minutos, casi todo en descargas, y la carpeta de dependencias ocupó 448 MB |
| 3. Ejecutar | Ejecuta `./build/bin/chuspapulse --once --format json` | Ver las métricas del equipo | La lectura es inmediata, pero `cpu.usage` siempre vale `0`: el porcentaje se calcula entre dos muestras y `--once` solo toma una |
| 4. Acotar | Añade `--metrics cpu` | Ver solo la CPU | Se siguen recogiendo red, procesos, carga y uptime. Con `--format text`, RAM y disco aparecen como `0.0 B/0.0 B` |
| 5. Aprovechar | Guarda la salida o la procesa con un script | Obtener un JSON limpio | Sin fricción: los mensajes de registro van a `stderr` y los datos a `stdout` |

**Momento de valor:** la primera lectura del propio equipo (etapa 3).
**Mayor riesgo de abandono:** la compilación en clase, con muchos estudiantes descargando a la vez, y la falta de paridad en Windows.

**Mejoras propuestas:**

- Ofrecer un binario listo para usar como primera opción de instalación.
- Tomar dos muestras breves en `--once`, o indicar que el uso de CPU no está disponible.
- Unificar en la documentación el estado del soporte de Windows.

### 3.2 Journey 2: configuración de alertas

**Persona principal:** Marcos.
**Objetivo:** enterarse de que un equipo se queda sin disco o sin memoria.

| Etapa | Qué hace | Qué espera | Fricción encontrada |
| :--- | :--- | :--- | :--- |
| 1. Configurar | Edita la sección `[alertas]` de `pulso.toml`: `cpu_max`, `ram_max` y `disco_max` | Definir sus propios límites | Solo hay tres reglas fijas, del tipo «mayor que». No se puede exigir una duración ni vigilar otras métricas |
| 2. Iniciar | Ejecuta `./build/bin/chuspapulse --config pulso.toml` | Que el agente use su archivo | `--config` funciona, pero no aparece en `--help` |
| 3. Probar | Baja `ram_max` a `10.0` para provocar una alerta | Ver el aviso | Sin fricción: en la prueba se registró en la primera lectura |
| 4. Consultar | Abre `/alerts` y `/alerts/history` | Saber qué ocurre y qué ocurrió | `/alerts` muestra el umbral, pero no el valor medido; ese dato solo está en el historial |
| 5. Ajustar | Cambia el umbral y envía `SIGHUP` | Aplicarlo sin detener el agente | El archivo se valida, pero el umbral nuevo no se aplica hasta reiniciar. El registro lo avisa |
| 6. Operar | Deja el agente en marcha | Recibir un aviso | No hay notificaciones externas: debe revisar el registro o consultar la API de cada equipo |

Respuesta real de `GET /alerts/history` durante la prueba:

```json
[{"id":1,"mensaje":"Alerta: ram > 10.000000","metrica":"ram","timestamp":1796923715,"umbral":10.0,"valor":30.34072378171024}]
```

**Momento de valor:** ver en el historial una alerta que ocurrió sin que nadie mirara.
**Mayor riesgo de abandono:** descubrir que la alerta existe, pero que nadie recibe el aviso.

**Mejoras propuestas:**

- Añadir notificaciones mediante webhooks.
- Incluir el valor medido en `/alerts`.
- Aplicar los umbrales al recibir `SIGHUP`.
- Mostrar `--config` en la ayuda.

### 3.3 Journey 3: integración con Prometheus y Grafana

**Persona principal:** Lucía.
**Objetivo:** ver las métricas de un servidor en su plataforma de monitoreo.

| Etapa | Qué hace | Qué espera | Fricción encontrada |
| :--- | :--- | :--- | :--- |
| 1. Evaluar | Revisa la exposición de red antes de instalar | Autenticación y cifrado | La API escucha en `0.0.0.0` por defecto, sin autenticación ni TLS. Cualquier equipo de la red puede leer el nombre del host y los procesos activos |
| 2. Desplegar | Inicia el agente y comprueba `/health` y `/ready` | Un servicio listo para supervisar | Sin fricción: ambos responden `200` con el estado en JSON |
| 3. Conectar | Usa `deploy/prometheus/prometheus.yml` | Que el target aparezca `UP` | Aparece `UP`, pero el archivo menciona `alert-rules.yml`, que no existe en el repositorio: `promtool check config` falla y no se carga ninguna regla |
| 4. Visualizar | Importa `deploy/grafana/dashboard-chuspapulse.json` | Todos los paneles con datos | Solo CPU y disco muestran datos completos (ver la tabla siguiente) |
| 5. Mantener | Deja el agente funcionando de forma continua | Elegir cuánto historial conservar | La base SQLite guarda como máximo 3600 lecturas, unas 10 horas con el intervalo por defecto de 10 segundos. Ese límite no se puede configurar |

Resultado de ejecutar las consultas del dashboard en Prometheus:

| Panel | Resultado | Causa |
| :--- | :--- | :--- |
| Uso de CPU, Uso de disco, Uso de disco (%) | Con datos | – |
| Uso de memoria RAM | Parcial | La memoria usada es correcta; la total y la disponible valen `0` |
| Uso de RAM (%) | Sin datos | Necesita la memoria total |
| Tráfico de red RX/TX | Siempre `0` | El colector entrega `net.rx` y `net.tx`, pero el almacenamiento busca `network.rx_bytes` y `network.tx_bytes` |
| Load average, Uptime, Procesos | Sin datos | El modo continuo no guarda esas métricas |

**Momento de valor:** ver el target en `UP` y la primera gráfica de CPU.
**Mayor riesgo de abandono:** la etapa 1. Sin autenticación ni cifrado, el agente puede quedar descartado antes de probarlo.

**Mientras no exista protección nativa:** usa `host = "127.0.0.1"` en `[http]` si solo se consulta desde el mismo equipo. Si Prometheus está en otro, limita el acceso con un firewall y usa un proxy inverso con TLS y autenticación (ver [seguridad TLS](../seguridad-tls.md)).

**Mejoras propuestas:**

- Añadir API key y TLS, y escuchar en `127.0.0.1` por defecto.
- Guardar y publicar en modo continuo las mismas métricas que entrega `--once`.
- Incluir el archivo de reglas o quitar su referencia de la configuración.

## 4. Resumen de fricciones

La prioridad es una propuesta de producto: considera cuántas personas se ven afectadas y si la fricción impide continuar.

| # | Fricción | Área | Personas | Prioridad propuesta | Relación con el [backlog](./backlog-priorizacion-y-kpis.md) |
| :-: | :--- | :--- | :--- | :-: | :--- |
| 1 | API sin autenticación ni TLS, abierta a toda la red | Seguridad HTTP | Marcos, Lucía, Elena | Alta | Iniciativas 1 y 3 |
| 2 | Métricas ausentes o en `0` en modo continuo | Datos | Lucía, Marcos | Alta | No incluida |
| 3 | Colectores incompletos en Windows | Soporte Windows | Elena | Alta | Iniciativa 7 |
| 4 | Primera compilación larga y dependiente de internet | Compilación | Elena, Marcos | Alta | No incluida |
| 5 | `cpu.usage` siempre en `0` con `--once` | Datos | Elena, Marcos | Media | No incluida |
| 6 | Alertas sin notificación externa | Alertas | Marcos | Media | Iniciativa 10 |
| 7 | Historial local limitado a 3600 lecturas, sin opción para cambiarlo | Operación | Lucía, Marcos | Media | Iniciativa 2 |
| 8 | Umbrales que exigen reiniciar el agente | Alertas | Marcos | Baja | No incluida |

## 5. Cómo validar estas hipótesis

1. Entrevistar al menos a dos personas de cada perfil.
2. Observar a un usuario nuevo en el Journey 1 y medir el tiempo hasta su primera lectura.
3. Repetir el Journey 1 en Windows, que no se probó para este documento.
4. Revisar las personas y prioridades con los resultados.

| Journey | Indicador propuesto |
| :--- | :--- |
| Instalación y `--once` | Tiempo desde clonar el repositorio hasta la primera lectura |
| Alertas | Tiempo desde que se supera el umbral hasta que una persona se entera |
| Prometheus y Grafana | Porcentaje de paneles del dashboard con datos correctos |

## Referencias

- [Backlog de producto y KPIs](./backlog-priorizacion-y-kpis.md)
- [Benchmarking competitivo](./benchmarking-competitivo.md)
- [Guía de alertas](../alertas.md)
- [Integración con Prometheus y Grafana](../usuario/10-integracion-con-prometheus-y-grafana/README.md)
- [Auditoría de seguridad de los endpoints HTTP](../../security/revisiones/http-y-endpoints.md)
