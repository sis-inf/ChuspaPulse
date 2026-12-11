# Informe de ejecución: seguridad de exposición HTTP y `/config`

Plan ejecutado: `tests/casos/no-funcionales/seguridad/exposicion-http-y-config.md` (casos `PULSE-SEC-01` a `PULSE-SEC-13`).
Issue de ejecución: `#1966`.

## Datos generales de la ejecución

| Dato | Valor |
|---|---|
| Fecha de ejecución | 2026-12-11 |
| Persona que ejecutó | Magaly Lucas (`magalylucas-beep`), distinta del autor del plan (`AroN-ZX3D`) |
| Sistema operativo y versión | Ubuntu 26.04.1 LTS en WSL2 (kernel `6.18.58.1-microsoft-standard-WSL2`), 12 núcleos |
| Versión de CMake | 4.2.3 |
| Versión del compilador | g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0 |
| Versión de curl | 8.18.0 |
| Versión de SQLite | 3.46.1 (2024-08-13) |
| Commit SHA de ChuspaPulse probado | `b7cded0` (rama `dev`) |
| Versión del binario | `chuspapulse v0.1.0 (C++17) - 2026` |
| Dirección y puerto HTTP | `127.0.0.1:18080` (salvo los casos de puerto y host) |
| Intervalo de muestreo configurado | 10000 ms (valor por defecto) |
| Ruta de la base de datos | `chuspapulse.db` en el directorio de trabajo de cada caso |

## Resultados

Las evidencias están en `tests/manuales/evidencias/exposicion-http-y-config/`. Cada `SEC-XX.txt` guarda la salida real de los comandos del caso; el estado se asignó leyendo cada salida contra el resultado esperado del plan.

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-SEC-01 | `/config` respondió `200` con 5 claves (`interval_ms`, `http_port`, `log_level`, `output_format`, `version`). La búsqueda de datos sensibles no encontró coincidencias (`grep=1`). | Pasa | `SEC-01.txt` | — |
| PULSE-SEC-02 | `/version` respondió `200` con `{"version": "0.1.0"}` (una sola clave). `/version?debug=1` respondió `400` con `{"error":"parametros no soportados"}`. | Pasa | `SEC-02.txt` | — |
| PULSE-SEC-03 | `/config` con parámetros de consulta respondió `200`; `a.json` y `b.json` son idénticos (`diff=0`). | Pasa | `SEC-03.txt` | — |
| PULSE-SEC-04 | Los pasos 4 a 7 respondieron `400` con `{"error":"parametro invalido: ..."}`, sin texto de SQL ni de SQLite. Tablas antes y después iguales (`alerts`, `snapshots`; `diff=0`), `integrity_check` imprimió `ok` y el servidor siguió vivo. | Pasa | `SEC-04.txt` | — |
| PULSE-SEC-05 | Los pasos 3 a 7 respondieron `400` con `parametro invalido`; el paso 8 respondió `400` con `{"error":"parametro repetido"}`. Sin `500` ni trazas; el error del paso 7 no repite los 5000 caracteres. Servidor vivo. | Pasa | `SEC-05.txt` | — |
| PULSE-SEC-06 | `limite=1` y `limite=10000` respondieron `200`; `0`, `10001`, `-1` y `9223372036854775808` respondieron `400`. Los mensajes de los pasos 4 y 5 fueron los esperados. | Pasa | `SEC-06.txt` | — |
| PULSE-SEC-07 | Paso 3 (`/history?limit=5`): `404`, como se esperaba. Paso 4 (`/metrics/history?limit=0`): `400` con `parametro no soportado: solo se admiten desde, hasta y limite`; el plan espera `200` con `limit` ignorado. | Falla | `SEC-07.txt`, `SEC-07-detalle.txt` | #2148 |
| PULSE-SEC-08 | Los 6 valores de puerto inválidos terminaron con `exit=1` y el log dice `Valor inválido para puerto`. El TOML con `4294975376` también terminó con `exit=1`, con mensaje de rango y sin truncar a `8080`. Paso 5: `ss=1`. | Pasa | `SEC-08.txt` | — |
| PULSE-SEC-09 | Con el puerto 80 sin privilegios (uid 1000, `ip_unprivileged_port_start = 1024`) no hay socket (`ss=1`) ni conexión (`curl=7`), como se esperaba. Pero `server.log` dice `Servidor HTTP escuchando en 0.0.0.0:80` sin ningún error y el proceso sigue vivo a los 3 y 8 s. El puerto 1024 respondió `200`. | Falla | `SEC-09.txt`, `SEC-09-detalle.txt` | #2146 |
| PULSE-SEC-10 | Con binding en `127.0.0.1`, `ss` muestra `127.0.0.1:18080` (no `0.0.0.0`). El acceso por `127.0.0.1` dio `200` y por la IP `172.30.133.103` dio `curl=7` (rechazada). | Pasa | `SEC-10.txt` | — |
| PULSE-SEC-11 | Con binding en `0.0.0.0`, `ss` muestra `0.0.0.0:18080`, el acceso por la IP de la máquina dio `200` y el log dice escuchando en `0.0.0.0:18080`. | Pasa | `SEC-11.txt` | — |
| PULSE-SEC-12 | Con `999.999.999.999` y `127.0.0.1;touch pwned` no hubo socket (`ss=1`) y no se creó `pwned` (`ls=2`), pero el log dice `escuchando en <host>:18080` sin error. Con host vacío quedó un socket `LISTEN [::1]:18080` (`ss=0`); el plan espera `ss=1`. | Falla | `SEC-12.txt` | #2146, #2147 |
| PULSE-SEC-13 | El proceso terminó al arrancar con `Valor inválido para nivel_log`, una de las dos condiciones válidas del plan. No se emitió JSON. | Pasa | `SEC-13.txt` | — |

## Defectos encontrados

Resultado: 10 casos Pasan y 3 Fallan (`SEC-07`, `SEC-09`, `SEC-12`).

| Bug (#) | Caso | Descripción |
|---|---|---|
| #2146 | PULSE-SEC-09, PULSE-SEC-12 | El log dice "escuchando" aunque el bind falle: en `main.cpp` el mensaje se registra en la línea 569 y `server.listen(...)` se llama en la 572 sin comprobar su resultado. |
| #2147 | PULSE-SEC-12 | Con host vacío el servidor queda escuchando en `[::1]:18080`. El host se copia sin validar desde el entorno (`config.cpp`, línea 75). |
| #2148 | PULSE-SEC-07 | El plan espera `200` con parámetros desconocidos en `/metrics/history`, pero el handler los rechaza con `400` a propósito (`handler_history.cpp`, líneas 57-59). Parece plan desactualizado. |

Los bugs están enlazados sin `Closes`.

## Observaciones

- **Opciones de compilación:** el binario se compiló con `CMAKE_CXX_FLAGS="-include cstdint"` y `CMAKE_BUILD_TYPE` vacío (según `build/CMakeCache.txt`), con g++ 15.2.0. No hay cambios locales en el código del repositorio: `git status` solo mostraba la carpeta de evidencias sin seguimiento.
- **Tabla `metricas` en SEC-04:** el plan menciona la tabla `metricas` en el payload, pero la base real tiene `alerts` y `snapshots`. El payload `DROP TABLE metricas` era inofensivo igualmente y la integridad se comprobó con `.tables` e `integrity_check` (`ok`). No se abrió bug.
- **SEC-12 con host vacío:** no se determinó qué hace la librería HTTP internamente con un host vacío; solo se observó el socket en `[::1]:18080`.
- **Marcas de hora:** los `server.log` usan hora local (UTC-4) y las cabeceras de la evidencia usan UTC.
