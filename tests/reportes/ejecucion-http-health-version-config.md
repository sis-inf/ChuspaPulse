# Informe de ejecución: endpoints HTTP health, ready, version y config

- **Issue:** #2089
- **Plan:** `tests/casos/funcionales/http-health-version-config.md`

## 1. Datos de la ejecución

| Campo | Registro |
|---|---|
| Ejecutor | Shadogshow |
| Fecha y hora | 2026-12-25, 19:44 (UTC-4) |
| Sistema operativo y versión | Linux Mint 22.3 (kernel 7.0.0-56-generic) |
| Versión de CMake | 3.28.3 |
| Versión del compilador | g++ 13.3.0 |
| Versión de curl | 8.5.0 |
| Versión de sqlite3 | 3.45.1 |
| Commit SHA probado | `1f14b15a9993cf82eb61934169545a83f03cf028` |
| Rama probada | `dev` |

## 2. Notas de ejecución

- El binario se ejecutó desde un directorio temporal con una copia de `pulso.toml` sin cambios, para no crear la base de datos dentro del repositorio.
- Se usaron los comandos `curl` del plan con la opción `-sS` añadida, que oculta la barra de progreso y conserva los mensajes de error.
- **PULSE-HTTP1-04:** se usó un segundo servidor en `127.0.0.1:18080` con una base temporal. El fallo se provocó eliminando la tabla `snapshots` de esa base con `sqlite3`.
- En las evidencias, el nombre del equipo aparece como `<hostname>`. Por eso `Content-Length` no coincide con la longitud del cuerpo mostrado en `/health`.

## 3. Resumen

| Estado | Cantidad | Casos |
|---|---|---|
| Pasa | 12 | 01 a 12 |
| Falla | 2 | 13, 14 |
| Bloqueado | 0 | |

Total: 14 casos ejecutados.

## 4. Resultados por caso

Los archivos de evidencia están en `tests/manuales/evidencias/http-health-version-config/`.

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-HTTP1-01 | HTTP 200, `application/json` y JSON válido con `status: "ok"`, `uptime_seconds: 3`, `version: "0.1.0"` y el nombre del equipo | Pasa | `PULSE-HTTP1-01.txt` | |
| PULSE-HTTP1-02 | Ambas respuestas dan HTTP 200; `uptime_seconds` pasa de 3 a 6 tras esperar 3 s | Pasa | `PULSE-HTTP1-02.txt` | |
| PULSE-HTTP1-03 | HTTP 200, `status: "ready"`, `storage: true` y `sampler: true` | Pasa | `PULSE-HTTP1-03.txt` | |
| PULSE-HTTP1-04 | Sin la tabla `snapshots`: HTTP 503, `status: "not_ready"`, `storage: false` y `sampler: true`. `/health` sigue en 200 | Pasa | `PULSE-HTTP1-04.txt` | |
| PULSE-HTTP1-05 | HTTP 200, `application/json` y `version: "0.1.0"` | Pasa | `PULSE-HTTP1-05.txt` | |
| PULSE-HTTP1-06 | HTTP 400 con `{"error":"parametros no soportados"}` | Pasa | `PULSE-HTTP1-06.txt` | |
| PULSE-HTTP1-07 | HTTP 400 con `{"error":"parametros no soportados"}` | Pasa | `PULSE-HTTP1-07.txt` | |
| PULSE-HTTP1-08 | HTTP 200 con los cinco campos y los valores esperados de `pulso.toml` | Pasa | `PULSE-HTTP1-08.txt` | |
| PULSE-HTTP1-09 | HTTP 200 con solo los cinco campos públicos; no aparecen `ruta_db`, credenciales ni rutas | Pasa | `PULSE-HTTP1-09.txt` | |
| PULSE-HTTP1-10 | HTTP 404 sin cuerpo | Pasa | `PULSE-HTTP1-10.txt` | |
| PULSE-HTTP1-11 | HTTP 404 sin cuerpo; `GET /health` sigue en 200 | Pasa | `PULSE-HTTP1-11.txt` | |
| PULSE-HTTP1-12 | HTTP 404 sin cuerpo; `/config` devuelve lo mismo antes y después | Pasa | `PULSE-HTTP1-12.txt` | |
| PULSE-HTTP1-13 | Esperado: HTTP 400 con `bad_request`. Real: HTTP 200 con el cuerpo normal de `/health`; el parámetro se ignora | Falla | `PULSE-HTTP1-13.txt` | #2181 |
| PULSE-HTTP1-14 | Esperado: HTTP 400 con `bad_request`. Real: HTTP 200 con `status: "ready"`; el parámetro se ignora | Falla | `PULSE-HTTP1-14.txt` | #2181 |

## 5. Bugs asociados

- PULSE-HTTP1-13 y 14: #2181. Las rutas de `src/main.cpp` no pasan el query string a la validación de `handler_health.cpp`.
