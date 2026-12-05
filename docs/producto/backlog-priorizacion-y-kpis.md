# Backlog de producto de ChuspaPulse: priorización y KPIs para v0.2.0

## Propósito y alcance

Este documento prioriza las capacidades candidatas para la versión **v0.2.0** de ChuspaPulse y fija los objetivos de nivel de servicio (SLO) del agente. Contiene:

1. El estado real de cada capacidad en el código actual (`src/`, versión 0.1.0).
2. Una matriz de 10 iniciativas priorizadas con RICE y MoSCoW.
3. Seis historias de usuario en formato Gherkin.
4. Tres SLO cuantitativos, con su línea base medida y el método para verificarlos.

> **Aviso:** los valores de Reach, Impact, Confidence y Effort son **estimaciones iniciales** para abrir la discusión de producto, no datos medidos. Se espera que el equipo los revise antes de comprometer el alcance de v0.2.0. Los datos de la sección de SLO sí son mediciones reales.

## 1. Estado actual frente a las iniciativas

Antes de priorizar conviene saber qué existe hoy en `src/`. Fuentes: `docs/roadmap.md` (sección «Funciones previstas») y revisión del código en `dev`.

| Capacidad | Estado en el código (v0.1.0) | Documento de diseño |
| :--- | :--- | :--- |
| API key | **No implementada.** No hay lectura de `api_key` ni validación de cabeceras. | [seguridad-api-key.md](../seguridad-api-key.md) |
| TLS nativo | **No implementado.** El servidor atiende solo HTTP plano. | [seguridad-tls.md](../seguridad-tls.md) |
| Retención por días | **No implementada.** Solo existe `Storage::setMaxEntries()`, que limita el número de snapshots, y `main.cpp` no la invoca. | [retencion-de-datos.md](../retencion-de-datos.md) |
| Colectores Windows | **Parcial.** Existen `collector_cpu` y `uptime_collector` en `src/platform/windows/`; el registro usa el de CPU de Windows al compilar con `_WIN32`, pero RAM, disco, red y demás colectores están pensados para Linux. CI compila en `windows-latest`. | [comparativa-plataformas.md](../comparativa-plataformas.md) |
| Dashboard ligero (`GET /`) | **No implementado.** Existe un dashboard de Grafana importable en `deploy/grafana/dashboard-chuspapulse.json`. | [dashboard-web.md](../dashboard-web.md) |
| ARM64 | **Parcial.** Hay un archivo de toolchain para compilar en aarch64 (`cmake/toolchain-aarch64-linux.cmake`), pero no hay paquete ni CI para esa arquitectura. | [compilacion-linux.md](../compilacion-linux.md) |
| CORS | **No implementado.** | [cors.md](../cors.md) |
| Webhooks de alertas | **No implementados.** Existen alertas por umbral e historial (`/alerts`, `/alerts/history`). | [casos-de-uso-avanzados.md](../casos-de-uso-avanzados.md) |
| Auto-monitoreo del agente | **No implementado.** | [auto-monitoreo-agente.md](../auto-monitoreo-agente.md) |
| Logging JSON estructurado | **No implementado.** | [guia-logging-estructurado.md](../guia-logging-estructurado.md) |

## 2. Método de priorización

### RICE

Puntaje RICE = (Reach × Impact × Confidence) / Effort.

| Factor | Significado | Escala usada |
| :--- | :--- | :--- |
| **Reach** | Usuarios u operadores alcanzados por trimestre | Número estimado |
| **Impact** | Efecto sobre cada usuario alcanzado | 0,5 bajo, 1 medio, 2 alto |
| **Confidence** | Seguridad en las estimaciones anteriores | Porcentaje |
| **Effort** | Esfuerzo total del equipo | Personas-semana |

### MoSCoW

| Categoría | Criterio |
| :--- | :--- |
| **Must** | Sin esto v0.2.0 no se puede publicar: cierra riesgos de seguridad o de operación ya conocidos |
| **Should** | Importante, pero la versión sigue siendo útil sin ello |
| **Could** | Deseable si sobra capacidad |
| **Won't** | Fuera de v0.2.0 (ver sección 3.1) |

MoSCoW no sigue el puntaje RICE de forma mecánica: también pesa el objetivo de la versión. Por ejemplo, los colectores de Windows tienen un RICE menor que CORS, pero son un **Should** porque amplían las plataformas soportadas, mientras que CORS solo facilita un caso de uso concreto.

## 3. Matriz de iniciativas

Ordenada por puntaje RICE, de mayor a menor.

| # | Iniciativa | Reach | Impact | Confidence | Effort (p-sem) | RICE | MoSCoW |
| :-: | :--- | :-: | :-: | :-: | :-: | :-: | :-: |
| 1 | API key para proteger la API HTTP | 800 | 2 | 80 % | 2 | 640 | **Must** |
| 2 | Retención automática de datos en SQLite (por días) | 900 | 1 | 90 % | 2 | 405 | **Must** |
| 3 | TLS nativo (HTTPS) | 600 | 2 | 70 % | 3 | 280 | **Must** |
| 4 | Auto-monitoreo del agente | 300 | 1 | 80 % | 2 | 120 | **Should** |
| 5 | Soporte ARM64 (paquete y CI) | 400 | 1 | 80 % | 3 | 107 | **Should** |
| 6 | CORS configurable | 250 | 0,5 | 80 % | 1 | 100 | **Could** |
| 7 | Colectores nativos completos para Windows | 500 | 2 | 50 % | 6 | 83 | **Should** |
| 8 | Logging JSON estructurado | 200 | 0,5 | 80 % | 1 | 80 | **Could** |
| 9 | Dashboard web ligero (`GET /`) | 700 | 1 | 50 % | 5 | 70 | **Should** |
| 10 | Webhooks de alertas | 500 | 1 | 50 % | 4 | 63 | **Could** |

### Justificación breve

- **API key y TLS (Must):** hoy la API HTTP no tiene autenticación ni cifrado. Cualquier despliegue fuera de una red de confianza queda expuesto. Es el mayor riesgo conocido.
- **Retención por días (Must):** sin ella, la base SQLite crece sin límite en servidores de larga duración. Existe la pieza de bajo nivel (`setMaxEntries`), pero no está conectada.
- **Auto-monitoreo (Should):** permite comprobar los SLO de la sección 5 con datos del propio agente.
- **ARM64 (Should):** la toolchain ya existe; falta empaquetar y probar en CI.
- **Colectores Windows (Should):** el esfuerzo es alto y la confianza baja, porque la mayoría de los colectores hoy dependen de `/proc` y `/sys`.
- **Dashboard ligero (Should):** reduce la dependencia de Grafana para usos simples, pero hoy ya existe un dashboard de Grafana.
- **CORS, logging JSON y webhooks (Could):** mejoran casos concretos, pero no bloquean la versión.

### 3.1 Fuera de alcance de v0.2.0 (Won't)

- Soporte para macOS: no existen colectores nativos y el esfuerzo es alto (ver `docs/roadmap.md`).
- Exportación en formato Influx.

## 4. Historias de usuario (BDD / Gherkin)

Las historias describen el comportamiento **esperado**: ninguna se cumple todavía con el código actual, salvo donde se indica.

### Historia 1: API key (iniciativa 1)

```gherkin
# language: es
Característica: Protección de la API con API key
  Como operador de un servidor
  Quiero exigir una API key en las peticiones HTTP
  Para que solo clientes autorizados lean las métricas

  Escenario: Petición sin API key
    Dado que ChuspaPulse se inició con una api_key configurada
    Cuando un cliente solicita GET /metrics sin cabecera de autenticación
    Entonces la respuesta tiene estado 401
    Y el cuerpo es un JSON con un mensaje de error descriptivo

  Escenario: Petición con API key correcta
    Dado que ChuspaPulse se inició con una api_key configurada
    Cuando un cliente solicita GET /metrics con esa api_key
    Entonces la respuesta tiene estado 200
```

### Historia 2: TLS (iniciativa 3)

```gherkin
# language: es
Característica: Servidor HTTPS nativo
  Como operador de un servidor
  Quiero que ChuspaPulse sirva su API por HTTPS
  Para que las métricas no viajen en texto plano

  Escenario: Arranque con certificado válido
    Dado un certificado y una clave privada válidos en la configuración
    Cuando se inicia ChuspaPulse
    Entonces las peticiones a https://localhost:8080/health responden 200

  Escenario: Arranque con certificado inexistente
    Dado una ruta de certificado que no existe
    Cuando se inicia ChuspaPulse
    Entonces el programa termina con un error que indica la ruta faltante
```

### Historia 3: retención por días (iniciativa 2)

```gherkin
# language: es
Característica: Retención automática de snapshots
  Como administrador de bases de datos
  Quiero que los snapshots antiguos se eliminen solos
  Para que la base SQLite no crezca sin límite

  Escenario: Se eliminan los snapshots más antiguos que el período configurado
    Dado una retención de 30 días
    Y una base con snapshots de hace 45 y de hace 5 días
    Cuando se ejecuta la purga automática
    Entonces solo quedan los snapshots de hace 5 días

  Escenario: Retención infinita
    Dado una retención de 0 días
    Cuando se ejecuta la purga automática
    Entonces no se elimina ningún snapshot
```

### Historia 4: colectores Windows (iniciativa 7)

```gherkin
# language: es
Característica: Métricas completas en Windows
  Como usuario de Windows
  Quiero que ChuspaPulse recolecte CPU, memoria, disco y red de forma nativa
  Para monitorear mi equipo sin usar Linux ni contenedores

  Escenario: Lectura única en Windows
    Dado que ChuspaPulse se compiló en Windows
    Cuando se ejecuta chuspapulse con la opción --once
    Entonces la salida incluye las métricas cpu.usage, memory.used, disk.total y net.rx
    Y el programa termina con código 0
```

### Historia 5: dashboard ligero (iniciativa 9)

```gherkin
# language: es
Característica: Dashboard web ligero
  Como usuario sin Grafana
  Quiero abrir una página del propio agente
  Para ver el estado actual de mi equipo en el navegador

  Escenario: Abrir el dashboard
    Dado que ChuspaPulse está corriendo en el puerto 8080
    Cuando abro http://localhost:8080/ en el navegador
    Entonces veo el uso actual de CPU, memoria y disco
    Y la página se actualiza sin recargarla manualmente
```

### Historia 6: ARM64 (iniciativa 5)

```gherkin
# language: es
Característica: Soporte para ARM64
  Como usuario de una Raspberry Pi o un servidor ARM
  Quiero instalar ChuspaPulse en Linux ARM64
  Para monitorear dispositivos de bajo consumo

  Escenario: Paquete para ARM64
    Dado una versión publicada de ChuspaPulse
    Cuando descargo el paquete para arquitectura aarch64
    Entonces el ejecutable arranca en un equipo ARM64
    Y responde 200 en /health
```

## 5. Objetivos de nivel de servicio (SLO)

Los SLO se miden con el agente en **modo continuo** (sin `--once`), con el intervalo de muestreo por defecto (10 segundos).

| # | SLO | Objetivo | Cómo se verifica |
| :-: | :--- | :--- | :--- |
| 1 | Uso de CPU del agente en reposo | **menor que 1 %** de un núcleo | Promedio de 10 s con `top` (ver más abajo) |
| 2 | Memoria residente (RSS) | **menor que 30 MB** | Lectura de `VmRSS` del proceso |
| 3 | Latencia del endpoint `/metrics` | **p95 menor que 50 ms** | 100 peticiones con `curl`, percentil 95 |

### 5.1 Línea base medida (v0.1.0)

Medición real sobre `dev` en un entorno de pruebas de 2 CPU virtuales, con el agente compilado en modo Release. Se midió con el intervalo por defecto (10 s) y con uno de 1 s para ver el peor caso. Son valores **orientativos**: en tu hardware serán distintos.

| SLO | Intervalo de 1 s | Intervalo de 10 s | ¿Cumple? |
| :--- | :-: | :-: | :-: |
| CPU en reposo (promedio de 20 s) | 0,10 % | 0,05 % | Sí |
| RSS tras 500 peticiones a `/metrics` | 9,8 MB | 10,0 MB | Sí |
| `/metrics`, p95 con `curl` (100 peticiones) | 0,5 ms | 0,5 ms | Sí |

Las tres líneas base cumplen con holgura. El SLO sirve, por tanto, como **barrera contra regresiones**: si una iniciativa nueva (por ejemplo TLS o el dashboard ligero) acerca el agente a esos límites, hay que revisarla antes de publicarla.

> **Nota sobre la medición de latencia:** al medir con un cliente que mantiene la conexión abierta (por ejemplo, la biblioteca `http.client` de Python) aparecieron latencias de unos 43 ms por petición. No es el tiempo de respuesta del servidor, sino un efecto de la interacción entre el cliente y el protocolo TCP. Para una medición fiable, usa `curl` como en el método de abajo.

### 5.2 Método de verificación

Con el agente corriendo (por ejemplo, con `./build/bin/chuspapulse` en el puerto 8080), en otra terminal:

**CPU.** Toma una muestra de 10 segundos y lee la última línea:

```bash
PID=$(pgrep -n chuspapulse)
top -b -n 2 -d 10 -p $PID | tail -1
```

La columna `%CPU` debe ser menor que 1,0.

**Memoria.** Lee el RSS actual:

```bash
grep VmRSS /proc/$PID/status
```

El valor (en kB) debe ser menor que 30720.

**Latencia de `/metrics`.** Mide 100 peticiones y calcula el percentil 95:

```bash
for i in $(seq 1 100); do curl -s -o /dev/null -w "%{time_total}\n" http://localhost:8080/metrics; done | sort -n | awk '{a[NR]=$1} END{printf "p95 = %.1f ms\n", a[int(NR*.95)]*1000}'
```

El resultado debe ser menor que 50 ms.

## 6. Dependencias y riesgos

| Riesgo | Efecto | Mitigación |
| :--- | :--- | :--- |
| TLS y API key se implementan por separado | Una protección sin la otra deja huecos | Priorizarlas juntas dentro de v0.2.0 |
| Retención por días sobre una base ya grande | Una purga puede bloquear escrituras | Purgar por lotes y medir con el SLO de CPU |
| Colectores de Windows con confianza del 50 % | Retrasos en la versión | Mantenerlos como Should; decidir tras un prototipo |
| TLS y dashboard consumen recursos extra | Pueden romper los SLO de CPU y RAM | Repetir las mediciones de la sección 5.2 en cada iniciativa |

## 7. Referencias

- [Roadmap](../roadmap.md)
- [Rendimiento y requisitos de hardware](../rendimiento.md)
- [Comparativa de plataformas](../comparativa-plataformas.md)
- [Límites conocidos](../limites-conocidos.md)
- [Proceso de release](../proceso-release.md)
- [Versionado](../versionado.md)
