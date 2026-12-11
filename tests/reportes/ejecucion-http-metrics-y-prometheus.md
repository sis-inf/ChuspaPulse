# Informe de ejecución: endpoints HTTP `/metrics` y `/metrics/prometheus`

Plan ejecutado: `tests/casos/funcionales/http-metrics-y-prometheus.md` (casos `PULSE-HTTP2-01` a `PULSE-HTTP2-12`).
Issue de ejecución: `#2087`.

## Datos generales de la ejecución

| Dato | Valor |
|---|---|
| Fecha de ejecución | 2026-12-06 |
| Persona que ejecutó | Aron (`AroN-ZX3D`) |
| Sistema operativo y versión | Ubuntu 22.04.5 LTS en WSL2 (kernel `6.18.58.1-microsoft-standard-WSL2`), 16 núcleos |
| Versión de CMake | 3.22.1 |
| Versión del compilador | g++ 11.4.0 (Ubuntu 11.4.0-1ubuntu1~22.04.3) |
| Versión de curl | 7.81.0 |
| Versión de SQLite | 3.37.2 |
| Commit SHA de ChuspaPulse probado | `e1f7159` (rama `dev`) |
| Versión del binario | `chuspapulse v0.1.0 (C++17) - 2026` |
| Dirección y puerto HTTP | `http://127.0.0.1:8080` |
| Intervalo de muestreo configurado | 10 s (valor por defecto, sin archivo de configuración); en el caso 12, 3600000 ms |
| Ruta de la base de datos | `chuspapulse.db` dentro de un directorio temporal nuevo por ejecución |

## Resultados

Las evidencias están en `tests/manuales/evidencias/http-metrics-y-prometheus/`. Los casos `01` a `12` se ejecutaron con un script que guarda la salida real de cada comando (`PULSE-HTTP2-XX.txt`); el script no decide el estado, que se asignó leyendo cada salida contra el resultado esperado del plan.

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-HTTP2-01 | Con base nueva, ambos endpoints respondieron `200` con las 10 métricas. La tabla ya tenía 1 snapshot al consultar (el muestreador guarda una muestra al arrancar). `chuspapulse_cpu_usage` valía `0`. Sin cierres ni errores de conexión. | Pasa | `PULSE-HTTP2-01.txt` | — |
| PULSE-HTTP2-02 | `200` en ambos, formato Prometheus, sin `no data available`. La tabla `snapshots` tenía 2 registros. | Pasa | `PULSE-HTTP2-02.txt` | — |
| PULSE-HTTP2-03 | `Content-Type: text/plain; version=0.0.4` en `/metrics`; no `application/json`. | Pasa | `PULSE-HTTP2-03.txt` | — |
| PULSE-HTTP2-04 | `Content-Type: text/plain; version=0.0.4` en `/metrics/prometheus`. Con cuerpo vacío se verificó en el caso 12. | Pasa | `PULSE-HTTP2-04.txt` | — |
| PULSE-HTTP2-05 | `HELP=10 TYPE=10 muestras_chuspapulse_=10 json_error=0`. Todas las muestras con prefijo `chuspapulse_`. | Pasa | `PULSE-HTTP2-05.txt` | — |
| PULSE-HTTP2-06 | `/metrics?foo=bar`: `400` con `{"error":"parametros no soportados"}`. | Pasa | `PULSE-HTTP2-06.txt` | — |
| PULSE-HTTP2-07 | `/metrics/prometheus?foo=bar&baz=qux`: `400` con `{"error":"parametros no soportados"}`. | Pasa | `PULSE-HTTP2-07.txt` | — |
| PULSE-HTTP2-08 | `/metrics?foo=bar&foo=baz`: `400` con `{"error":"parametros no soportados"}`. | Pasa | `PULSE-HTTP2-08.txt` | — |
| PULSE-HTTP2-09 | Timestamp máximo de `1796589891` a `1796589911` tras 22 s; 2 snapshots nuevos (4 en total, separados 10 s). Ambos endpoints `200` y con los valores del último registro (`cpu 0.0124867328463507`, `memory_used 777297920`, `disk_used 57390505984`). Sin timestamps explícitos en las muestras, como indica el plan. | Pasa | `PULSE-HTTP2-09.txt` | — |
| PULSE-HTTP2-10 | 3 solicitudes consecutivas a `/metrics`: `HTTP 200` las tres; formato Prometheus; servidor vivo. | Pasa | `PULSE-HTTP2-10.txt` | — |
| PULSE-HTTP2-11 | 3 solicitudes consecutivas a `/metrics/prometheus`: `HTTP 200` las tres, respuestas idénticas entre sí; servidor vivo. | Pasa | `PULSE-HTTP2-11.txt` | — |
| PULSE-HTTP2-12 | Con la tabla vaciada con el servidor en marcha: `/metrics/prometheus` respondió `200`, `Content-Type: text/plain; version=0.0.4`, `Content-Length: 0` y cuerpo vacío, sin error JSON. Desviación: ver Observaciones. | Pasa | `PULSE-HTTP2-12.txt`, `PULSE-HTTP2-12-vaciado-en-caliente.txt` | — |

## Defectos encontrados

Ningún caso del plan falló, por lo que no se abrió ningún issue `bug` a partir de la ejecución de los casos.

| Bug (#) | Caso | Descripción |
|---|---|---|
| — | — | — |

## Observaciones

- **Desviación en `PULSE-HTTP2-12`:** el plan pide una base de datos sin snapshots al arrancar, pero el agente guarda un snapshot nada más iniciar, incluso con `--interval 3600000`. Con la base vacía al arrancar el cuerpo salió con métricas y la tabla acabó con 1 registro (`PULSE-HTTP2-12.txt`). Para comprobar el comportamiento con la tabla vacía se vació `snapshots` con el servidor ya en marcha y se consultó de inmediato (`PULSE-HTTP2-12-vaciado-en-caliente.txt`). En esa prueba, `/metrics` respondió `503` con `{"error":"no data available"}`, el comportamiento que describe el caso 01.
- **Valores en cero:** en todas las respuestas aparecen `chuspapulse_memory_total 0` y `chuspapulse_memory_available 0`, aunque el equipo tiene memoria; `chuspapulse_network_rx_bytes` y `chuspapulse_network_tx_bytes` también salen en `0`. El plan no exige la exactitud de esos valores, por lo que no se marcó ningún caso como fallido.
- **Compilación en Ubuntu 26.04:** con g++ 15.2.0 la compilación de `dev` (`e1f7159`) falló en `src/storage/schema.cpp` por un error en la dependencia SQLiteCpp (`uint32_t` sin `#include <cstdint>`), el mismo que muestra el CI. Los casos se ejecutaron con un binario compilado en Ubuntu 22.04 y g++ 11.4.0, sin cambios en el código del repositorio. Evidencia: `compilacion.txt`.
- **Arranque inmediato:** el servidor aceptó conexiones en menos de 1 s. En el caso 01 el cuerpo ya tenía datos porque existía un snapshot, con `chuspapulse_cpu_usage 0` (primera lectura).
