# Plan de pruebas manuales HTTP: health, ready, version y config

## 1. Objetivo y alcance

Definir un procedimiento reproducible de pruebas manuales para verificar los
endpoints HTTP expuestos por ChuspaPulse.

La suite cubre:

- `GET /health`: estado del proceso, uptime, versión y hostname.
- `GET /ready`: disponibilidad de storage y sampler.
- `GET /version`: consulta de versión y rechazo de parámetros.
- `GET /config`: exposición de los campos públicos de configuración.
- Rutas inexistentes y métodos HTTP no soportados.

Fuera del alcance:

- Pruebas de rendimiento, concurrencia y carga.
- Pruebas de autenticación y autorización.
- Pruebas de persistencia histórica de métricas.
- Pruebas de alertas y formateadores.
- Pruebas automatizadas de integración.

## 2. Entorno y precondiciones

### Entorno requerido

- Linux Ubuntu/Debian, WSL o contenedor construido con el `Dockerfile` del repositorio.
- Código obtenido desde la rama `dev` o desde el commit que se desea verificar.
- Binario `chuspapulse` compilado mediante CMake.
- `curl` instalado.
- `sqlite3` instalado.
- Puerto HTTP 8080 disponible, salvo que se utilice otro puerto configurado.

### Verificación de herramientas

```bash
uname -a
cmake --version
g++ --version
curl --version
sqlite3 --version
```

### Preparación del servidor

Desde la raíz del repositorio:

```bash
cmake -S . -B build
cmake --build build -j
```

Iniciar el binario compilado utilizando `pulso.toml`:

```bash
./build/chuspapulse
```

Si el ejecutable se encuentra en otra ubicación, utilizar su ruta real.

Mantener el servidor en ejecución durante las pruebas.

En otra terminal definir la URL base:

```bash
export BASE_URL="http://127.0.0.1:8080"
```

Verificar que el puerto configurado coincida con el utilizado por el servidor.

### Configuración de referencia

El archivo `pulso.toml` incluido en el repositorio define:

| Parámetro | Valor |
|---|---|
| HTTP host | `0.0.0.0` |
| HTTP port | `8080` |
| Nivel de log | `info` |
| Intervalo del sampler | `10` segundos |
| Formato de salida | `json` |

Por tanto, `/config` debe reflejar:

```json
{
  "interval_ms": 10000,
  "http_port": 8080,
  "log_level": "info",
  "output_format": "json",
  "version": "0.1.0"
}
```

## 3. Casos de prueba

### PULSE-HTTP1-01 — GET /health exitoso

- **Tipo:** Válido
- **Escenario:** Consultar el estado de disponibilidad del proceso.
- **Datos de entrada:** `GET /health`.

**Pasos de ejecución:**

1. Iniciar ChuspaPulse.
2. Ejecutar:

```bash
curl -i "$BASE_URL/health"
```

3. Verificar el código HTTP, Content-Type y cuerpo JSON.

**Resultado esperado verificable:**

- Código HTTP `200`.
- Content-Type `application/json`.
- JSON válido con los campos `status`, `uptime_seconds`, `version` y `hostname`.
- `status` debe ser `"ok"`.
- `uptime_seconds` debe ser un entero mayor o igual a cero.
- `version` debe coincidir con `APP_VERSION`.
- `hostname` debe contener el nombre del equipo o `"unknown"` si no se pudo obtener.

Ejemplo de cuerpo:

```json
{
  "status": "ok",
  "uptime_seconds": 15,
  "version": "0.1.0",
  "hostname": "servidor-pruebas"
}
```

Los valores de uptime y hostname son dinámicos.

### PULSE-HTTP1-02 — GET /health con uptime creciente

- **Tipo:** Borde
- **Escenario:** Comprobar que el uptime aumenta con el tiempo.
- **Datos de entrada:** Dos solicitudes consecutivas a `/health`, separadas por al menos dos segundos.

**Pasos de ejecución:**

1. Ejecutar:

```bash
curl -s "$BASE_URL/health"
```

2. Esperar al menos dos segundos.
3. Repetir la solicitud.
4. Comparar los valores de `uptime_seconds`.

**Resultado esperado verificable:**

- Ambas respuestas contienen HTTP `200`.
- El uptime de la segunda respuesta es mayor que el de la primera.
- Los campos restantes mantienen el formato esperado.

### PULSE-HTTP1-03 — GET /ready con componentes disponibles

- **Tipo:** Válido
- **Escenario:** Verificar la disponibilidad de storage y sampler.
- **Datos de entrada:** `GET /ready` con el servidor y sus componentes activos.

**Pasos de ejecución:**

1. Iniciar ChuspaPulse.
2. Ejecutar:

```bash
curl -i "$BASE_URL/ready"
```

3. Inspeccionar el JSON devuelto.

**Resultado esperado verificable:**

- Código HTTP `200`.
- Content-Type `application/json`.
- Campo `status` con valor `"ready"`.
- Objeto `componentes` con `storage: true` y `sampler: true`.

Ejemplo:

```json
{
  "status": "ready",
  "componentes": {
    "storage": true,
    "sampler": true
  }
}
```

### PULSE-HTTP1-04 — GET /ready con un componente no disponible

- **Tipo:** Borde
- **Escenario:** Verificar la respuesta cuando una comprobación de disponibilidad falla.
- **Datos de entrada:** Estado controlado de prueba donde al menos una comprobación de readiness devuelve `false` o produce una excepción.

**Pasos de ejecución:**

1. Preparar un entorno de prueba capaz de provocar el fallo de una comprobación.
2. Ejecutar la solicitud de readiness.
3. Inspeccionar el código HTTP y el cuerpo JSON.

**Resultado esperado verificable:**

- Código HTTP `503`.
- Campo `status` con valor `"not_ready"`.
- El componente afectado aparece con valor `false`.
- Los componentes disponibles mantienen valor `true`.

Nota: este escenario requiere una condición de fallo reproducible. No se debe detener el sampler de producción ni modificar datos reales únicamente para forzar el resultado.

### PULSE-HTTP1-05 — GET /version exitoso

- **Tipo:** Válido
- **Escenario:** Consultar la versión de ChuspaPulse.
- **Datos de entrada:** `GET /version`.

**Pasos de ejecución:**

1. Iniciar el servidor HTTP.
2. Ejecutar:

```bash
curl -i "$BASE_URL/version"
```

3. Revisar la respuesta.

**Resultado esperado verificable:**

- Código HTTP `200`.
- Content-Type `application/json`.
- JSON válido con el campo `version`.
- Valor esperado: `0.1.0` para la versión actual del repositorio.

Ejemplo:

```json
{
  "version": "0.1.0"
}
```

### PULSE-HTTP1-06 — GET /version con parámetros de consulta

- **Tipo:** Inválido
- **Escenario:** Rechazar parámetros no soportados.
- **Datos de entrada:** `GET /version?foo=1`.

**Pasos de ejecución:**

1. Ejecutar:

```bash
curl -i "$BASE_URL/version?foo=1"
```

2. Revisar código HTTP y cuerpo JSON.

**Resultado esperado verificable:**

- Código HTTP `400`.
- Content-Type `application/json`.
- Cuerpo:

```json
{
  "error": "parametros no soportados"
}
```

### PULSE-HTTP1-07 — GET /version con parámetros adicionales

- **Tipo:** Inválido
- **Escenario:** Verificar el rechazo de múltiples parámetros.
- **Datos de entrada:** `GET /version?foo=1&bar=2`.

**Pasos de ejecución:**

1. Ejecutar:

```bash
curl -i "$BASE_URL/version?foo=1&bar=2"
```

2. Inspeccionar la respuesta.

**Resultado esperado verificable:**

- Código HTTP `400`.
- Content-Type `application/json`.
- Cuerpo con el error `"parametros no soportados"`.

### PULSE-HTTP1-08 — GET /config con configuración vigente

- **Tipo:** Válido
- **Escenario:** Comprobar que el endpoint refleja la configuración cargada desde `pulso.toml`.
- **Datos de entrada:** Archivo `pulso.toml` original del repositorio.

**Pasos de ejecución:**

1. Iniciar ChuspaPulse utilizando `pulso.toml`.
2. Ejecutar:

```bash
curl -i "$BASE_URL/config"
```

3. Inspeccionar los cinco campos JSON.

**Resultado esperado verificable:**

- Código HTTP `200`.
- Content-Type `application/json`.
- JSON válido con los campos `interval_ms`, `http_port`, `log_level`, `output_format` y `version`.
- Valores esperados:

| Campo | Valor |
|---|---|
| `interval_ms` | `10000` |
| `http_port` | `8080` |
| `log_level` | `info` |
| `output_format` | `json` |
| `version` | `0.1.0` |

### PULSE-HTTP1-09 — GET /config sin exposición de información interna

- **Tipo:** Borde
- **Escenario:** Verificar que la respuesta no expone rutas internas de almacenamiento ni información sensible.
- **Datos de entrada:** `GET /config`.

**Pasos de ejecución:**

1. Ejecutar:

```bash
curl -i "$BASE_URL/config"
```

2. Revisar todas las claves del JSON.
3. Comprobar que no se expongan rutas de archivos ni credenciales.

**Resultado esperado verificable:**

- Código HTTP `200`.
- Respuesta JSON con los cinco campos públicos definidos por el handler.
- No aparece `ruta_db`, contraseñas, credenciales ni rutas internas.

### PULSE-HTTP1-10 — Consulta de ruta inexistente

- **Tipo:** Inválido
- **Escenario:** Consultar una ruta HTTP no registrada.
- **Datos de entrada:** `GET /ruta-inexistente`.

**Pasos de ejecución:**

1. Ejecutar:

```bash
curl -i "$BASE_URL/ruta-inexistente"
```

2. Inspeccionar el código HTTP.

**Resultado esperado verificable:**

- Código HTTP `404`.
- El servidor no trata la ruta inexistente como uno de los cuatro endpoints evaluados.

### PULSE-HTTP1-11 — Método POST no soportado

- **Tipo:** Inválido
- **Escenario:** Enviar POST a un endpoint que únicamente registra GET.
- **Datos de entrada:** `POST /health`.

**Pasos de ejecución:**

1. Ejecutar:

```bash
curl -i -X POST "$BASE_URL/health"
```

2. Inspeccionar la respuesta.

**Resultado esperado verificable:**

- Código HTTP `404` para la ruta y método no registrados.
- No se modifica el estado del servidor.

### PULSE-HTTP1-12 — Método DELETE no soportado

- **Tipo:** Inválido
- **Escenario:** Enviar DELETE a un endpoint que únicamente registra GET.
- **Datos de entrada:** `DELETE /config`.

**Pasos de ejecución:**

1. Ejecutar:

```bash
curl -i -X DELETE "$BASE_URL/config"
```

2. Inspeccionar la respuesta.

**Resultado esperado verificable:**

- Código HTTP `404` para la ruta y método no registrados.
- La configuración del agente permanece sin cambios.

### PULSE-HTTP1-13 — GET /health con parámetro no permitido

- **Tipo:** Inválido
- **Escenario:** Comprobar la validación de parámetros de consulta en health.
- **Datos de entrada:** `GET /health?foo=1`.

**Pasos de ejecución:**

1. Ejecutar:

```bash
curl -i "$BASE_URL/health?foo=1"
```

2. Revisar la respuesta JSON.

**Resultado esperado verificable:**

- Código HTTP `400`.
- Content-Type `application/json`.
- La respuesta identifica el error mediante el código `bad_request`.

### PULSE-HTTP1-14 — GET /ready con parámetro no permitido

- **Tipo:** Inválido
- **Escenario:** Comprobar la validación de parámetros de consulta en readiness.
- **Datos de entrada:** `GET /ready?foo=1`.

**Pasos de ejecución:**

1. Ejecutar:

```bash
curl -i "$BASE_URL/ready?foo=1"
```

2. Revisar la respuesta JSON.

**Resultado esperado verificable:**

- Código HTTP `400`.
- Content-Type `application/json`.
- La respuesta identifica el error mediante el código `bad_request`.

## 4. Plantilla de registro de resultados

Completar esta tabla durante la ejecución manual. No registrar resultados hasta haber ejecutado realmente cada caso.

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-HTTP1-01 | | | | |
| PULSE-HTTP1-02 | | | | |
| PULSE-HTTP1-03 | | | | |
| PULSE-HTTP1-04 | | | | |
| PULSE-HTTP1-05 | | | | |
| PULSE-HTTP1-06 | | | | |
| PULSE-HTTP1-07 | | | | |
| PULSE-HTTP1-08 | | | | |
| PULSE-HTTP1-09 | | | | |
| PULSE-HTTP1-10 | | | | |
| PULSE-HTTP1-11 | | | | |
| PULSE-HTTP1-12 | | | | |
| PULSE-HTTP1-13 | | | | |
| PULSE-HTTP1-14 | | | | |

### Datos de la ejecución

| Campo | Registro |
|---|---|
| Ejecutor | |
| Fecha y hora | |
| Sistema operativo y versión | |
| Versión de CMake | |
| Versión del compilador | |
| Versión de curl | |
| Versión de sqlite3 | |
| Commit SHA probado | |
| Rama probada | |

### Gestión de defectos

Por cada fallo confirmado:

1. Abrir un issue de GitHub de tipo `bug`.
2. Adjuntar la evidencia verificable.
3. Referenciar el identificador del caso de prueba.
4. Registrar el número del bug en la columna correspondiente.
5. No utilizar palabras clave de cierre automático en los enlaces del informe.

Los casos que no puedan ejecutarse por problemas del entorno deben marcarse como `Bloqueado`, indicando el motivo y la evidencia disponible.
