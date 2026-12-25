# Informe de ejecución: configuración TOML, variables de entorno y recarga con SIGHUP

- **Issue:** #2104
- **Plan:** `tests/casos/funcionales/configuracion-toml-y-env.md`
- **Ejecutado por:** Shadogshow
- **Fecha:** 2026-12-25
- **Commit probado:** `1f14b15a9993cf82eb61934169545a83f03cf028` (`dev`)

## 1. Entorno

| Elemento | Versión |
|---|---|
| Sistema operativo | Linux Mint 22.3 (kernel 7.0.0-56-generic) |
| chuspapulse | 0.1.0 |
| cmake | 3.28.3 |
| g++ | 13.3.0 |
| curl | 8.5.0 |
| sqlite3 | 3.45.1 |

## 2. Notas de ejecución

- Los comandos de cada caso se ejecutaron desde un script con los pasos del plan. El binario y los insumos se guardaron fuera del repositorio.
- **PULSE-CFG-04:** en lugar de `rm -f /tmp/no-existe-cfg.toml` se comprobó con `ls` que el archivo no existía.
- **PULSE-CFG-11 y 18:** en lugar de borrar `cfg.toml` se renombró a `cfg.toml.bak`. El agente deja de encontrarlo igualmente.
- Al final de los casos que arrancan el agente se añadió el contenido de `server.log`.
- En las evidencias, el directorio temporal aparece como `<tmp>`.

## 3. Resumen

| Estado | Cantidad | Casos |
|---|---|---|
| Pasa | 18 | 01 a 14, 16 a 19 |
| Falla | 1 | 15 |
| Bloqueado | 0 | |

Total: 19 casos ejecutados.

El fallo de PULSE-CFG-15 se debe a que el plan está desactualizado, no a un defecto del agente (ver sección 5).

## 4. Resultados por caso

Los archivos de evidencia están en `tests/manuales/evidencias/configuracion-toml-y-env/`.

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-CFG-01 | `/config` y el log muestran todos los valores de `valido.toml`; se crea solo `cfg-prueba.db` y `--once` sale en CSV | Pasa | `PULSE-CFG-01.txt` | |
| PULSE-CFG-02 | `pulso.toml` con BOM se carga sin errores: puerto 8080 e intervalo de 10000 ms | Pasa | `PULSE-CFG-02.txt` | |
| PULSE-CFG-03 | Sin archivo se usan los valores por defecto: `0.0.0.0:8080`, 10000 ms, `chuspapulse.db` y umbrales 80/85/90 | Pasa | `PULSE-CFG-03.txt` | |
| PULSE-CFG-04 | `exit=1` con `el archivo de configuracion no existe`; `out.txt` vacío | Pasa | `PULSE-CFG-04.txt` | |
| PULSE-CFG-05 | `exit=1` con el mensaje de puerto 99999 fuera de rango, con y sin `--once` | Pasa | `PULSE-CFG-05.txt` | |
| PULSE-CFG-06 | `exit=1` con `Valor inválido para intervalo_segundos: -5` | Pasa | `PULSE-CFG-06.txt` | |
| PULSE-CFG-07 | `exit=1` con `Error parseando`, la ruta del archivo y la descripción del error; `out.txt` vacío | Pasa | `PULSE-CFG-07.txt` | |
| PULSE-CFG-08 | Puertos 1 y 65535 e intervalo 1 dan `exit=0`; puertos 0, 65536 y `"8080"` e intervalo 0 dan `exit=1` con su mensaje | Pasa | `PULSE-CFG-08.txt` | |
| PULSE-CFG-09 | Prevalecen `[http]`, `[alertas]` y `[general]`; nadie escucha en 18081 | Pasa | `PULSE-CFG-09.txt` | |
| PULSE-CFG-10 | Las cinco variables sobrescriben el TOML; se crea solo `env.db` y nadie escucha en 18080 | Pasa | `PULSE-CFG-10.txt` | |
| PULSE-CFG-11 | Los seis valores inválidos dan `exit=1` con el mensaje esperado; sin TOML, `abc` también falla | Pasa | `PULSE-CFG-11.txt` | |
| PULSE-CFG-12 | `CHUSPAPULSE_PORT=abc` se ignora: `exit=0` y puerto 18080 | Pasa | `PULSE-CFG-12.txt` | |
| PULSE-CFG-13 | Los intervalos, el nivel de log y el formato inválidos dan `exit=1` con el mensaje esperado | Pasa | `PULSE-CFG-13.txt` | |
| PULSE-CFG-14 | La variable de intervalo tapa el valor inválido del TOML (`exit=0`); la de puerto no (`exit=1`) | Pasa | `PULSE-CFG-14.txt` | |
| PULSE-CFG-15 | Esperado: el log pide reiniciar por `servidor.puerto, sampler.intervalo_segundos, nivel_log`. Real: solo por `servidor.puerto, nivel_log`, y el intervalo se actualiza sin reiniciar (`2000 ms -> 5000 ms`). El resto coincide | Falla | `PULSE-CFG-15.txt` | #2183 |
| PULSE-CFG-16 | `Configuracion recargada y valida: sin cambios.`; mismos valores y proceso vivo | Pasa | `PULSE-CFG-16.txt` | |
| PULSE-CFG-17 | Tres recargas rechazadas con los motivos esperados; se conserva la configuración y el proceso sigue vivo | Pasa | `PULSE-CFG-17.txt` | |
| PULSE-CFG-18 | La recarga avisa de que el archivo no existe; se conserva la configuración y el proceso sigue vivo | Pasa | `PULSE-CFG-18.txt` | |
| PULSE-CFG-19 | `sin cambios`; `/config` mantiene `log_level: "debug"`, fijado por entorno | Pasa | `PULSE-CFG-19.txt` | |

## 5. Bugs asociados

- PULSE-CFG-15: #2183. El plan es anterior al cambio de #2155 (arreglo de #2154), que aplica `sampler.intervalo_segundos` al recibir `SIGHUP` sin reiniciar el agente.
