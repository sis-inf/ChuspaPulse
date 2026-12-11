# Informe de ejecución: señales y apagado limpio

Ejecución manual del plan `tests/casos/funcionales/senales-y-apagado-limpio.md` (PULSE-SIG-01 a PULSE-SIG-09). Issue: #2130.

## Datos generales

| Campo | Valor |
|---|---|
| Fecha de ejecución | 2026-12-11 |
| Persona que ejecuta | magalylucas-beep |
| Autor del plan | denpimen08-debug (persona distinta, se cumple la regla de independencia) |
| Sistema operativo | Ubuntu 26.04.1 LTS (Resolute Raccoon) en WSL2, kernel 6.18.58.1-microsoft-standard-WSL2 |
| CMake | 4.2.3 |
| Compilador | g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0 |
| curl | 8.18.0 |
| SQLite | 3.46.1 |
| SHA de `dev` probado | 73141bb65b1e341a3f05b2f6ed2d70d1de6baeee |
| Binario | chuspapulse v0.1.0 (C++17) |
| Compilación | `cmake -S . -B ~/build-pulse -DCMAKE_CXX_FLAGS="-include cstdint"` (CMAKE_BUILD_TYPE vacío, aserciones activas) |
| Host y puerto | 0.0.0.0:8080 |
| Intervalo de muestreo | `intervalo_segundos = 1` |
| Ruta de la base | `test_signals.db` (relativa a `~/pulse-test`) |

Para el diagnóstico de SIG-08 se usó además una copia compilada con `-DCMAKE_BUILD_TYPE=Release` (sin aserciones). Esa copia no sustituye al build principal.

## Resultados

| ID | Resultado real | Estado | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-SIG-01 | Ctrl+C en primer plano: `/health` 200 antes, log "Senal recibida — iniciando shutdown..." y "chuspapulse detenido correctamente.", código de salida 0. | Pasa | `SIG-01.txt` | - |
| PULSE-SIG-02 | `kill -TERM`: cierre en 0.092 s, código de salida 0, el proceso ya no existe. | Pasa | `SIG-02.txt` | - |
| PULSE-SIG-03 | Puerto 8080 en LISTEN y luego libre. Reinicio inmediato con `/health` 200, sin errores de bind, código de salida 0 en ambas ejecuciones. | Pasa | `SIG-03.txt` | - |
| PULSE-SIG-04 | Con `--interval 200` (log "200 ms"): 24 filas en `snapshots` antes y después, `PRAGMA integrity_check;` = ok, código de salida 0. | Pasa | `SIG-04.txt` | - |
| PULSE-SIG-05 | Mismo PID tras SIGHUP, `/health` 200, `/config` pasó de `interval_ms` 1000 a 2000. Sin embargo, el log advierte que `sampler.intervalo_segundos` requiere reiniciar el agente: el muestreo no aplica el nuevo intervalo hasta reiniciar, lo que no cumple el resultado esperado del plan. Ver observación 2. | Falla | `SIG-05.txt` | #2154 |
| PULSE-SIG-06 | `kill -TERM` y `kill -INT` seguidos: un solo apagado, código de salida 0, integridad ok. | Pasa | `SIG-06.txt` | - |
| PULSE-SIG-07 | Cierre en 0.054 s, código de salida 0, 0 procesos zombie, integridad ok. Ver observación 3. | Pasa (con observación) | `SIG-07.txt`, `SIG-07-detalle.txt` | - |
| PULSE-SIG-08 | Con SIGHUP y `pulso.toml` = `[[[syntax_error`, el proceso murió con código 134 (SIGABRT) en 2 de 2 repeticiones y `/health` devolvió HTTP 000. El último log es una aserción de toml++ (`parser.inl:3037`, `parse_key()`); no aparece el mensaje de error del programa. Con el build Release el comportamiento es el esperado (proceso vivo, `/health` 200, código 0, se conserva la configuración activa). | Falla | `SIG-08.txt`, `SIG-08-detalle.txt` | #2152 |
| PULSE-SIG-09 | `kill -SIGNOEXISTE` lo rechaza el propio `kill` de bash ("invalid signal specification"), código 1. El proceso sigue vivo y `/health` 200. Ver observación 4. | Pasa | `SIG-09.txt` | - |

Resumen: 7 Pasa (1 con observación), 2 Falla, 0 Bloqueado.

## Defectos encontrados

Enlazados sin `Closes`.

| Bug | Caso | Descripción |
|---|---|---|
| #2152 | PULSE-SIG-08 | SIGHUP con `pulso.toml` inválido aborta el proceso (SIGABRT, código 134) en builds con aserciones activas. Hipótesis: `config::recargar` y el bucle de `src/main.cpp` capturan `std::exception`, pero la aserción de toml++ llama a `abort()` y no lanza excepción. |
| #2154 | PULSE-SIG-05 | SIGHUP actualiza `/config` pero el nuevo `sampler.intervalo_segundos` no se aplica al muestreo hasta reiniciar el agente. |

## Observaciones

1. **Rama reutilizada:** la rama `test/ejecucion-senales-y-apagado-limpio` ya existía (en `b7cded0`) y se reutilizó, actualizándola con `git merge dev --no-edit` hasta `73141bb`.
2. **SIG-05:** reclasificado como Falla tras la revisión del PR. Tras SIGHUP, `/config` refleja el valor recargado, pero el muestreo no lo aplica hasta reiniciar el agente (el log lo advierte). Host y puerto tampoco se recargan. Bug #2154.
3. **SIG-07:** en la primera ejecución, de 50 peticiones concurrentes 43 dieron 200 y 7 dieron 000. Para aclararlo se repitió esperando a que las peticiones terminaran antes de la señal (`SIG-07-detalle.txt`): las 50 dieron 200, código de salida 0 e integridad ok. Por tanto, los 000 aparecen cuando la señal llega con peticiones en curso durante el apagado, no por el backlog de LISTEN (`LISTEN 0 5`).
4. **SIG-09:** el rechazo de la señal inexistente lo hace el `kill` de bash, no `chuspapulse`, por lo que el caso no ejercita al programa; se registra tal cual.
5. **Tablas de la base:** la base real contiene las tablas `alerts` y `snapshots`; el plan menciona `metricas`. Se usó `snapshots` en SIG-04.
6. **Opciones de línea de comandos:** `--config` no aparece en `--help`, pero se acepta y valida (archivo inexistente: "Error: el archivo de configuracion no existe: ./noexiste.toml"). `--interval` va en milisegundos (101 a 3600000) y prevalece sobre el TOML.
7. **SIG-08:** el fallo depende de las aserciones de toml++ activas; en Release no ocurre. Detalle en el issue #2152.
