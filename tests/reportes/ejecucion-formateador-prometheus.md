# Informe de ejecución: Suite manual del formateador Prometheus

## 1. Datos de ejecución

- **Ejecutor:** Denzel Daniel Pimentel Ramil (`denzelpimentel`)
- **Fecha:** 2026-12-11
- **Sistema operativo:** Ubuntu 26.04.1 LTS (Resolute Raccoon) sobre WSL2 (`Linux 6.18.58.1-microsoft-standard-WSL2`)
- **Arquitectura:** `x86_64` (`linux/amd64`)
- **Entorno nativo, WSL o Docker:** WSL2 (Ubuntu)
- **Commit SHA probado:** `fc57be405752d75892c99d66a587ac0a92043261`
- **Versión de CMake:** `cmake version 4.2.3`
- **Versión del compilador:** `g++ (Ubuntu 15.2.0-16ubuntu1) 15.2.0`
- **Versión de curl:** `curl 8.18.0`
- **Versión de sqlite3:** `3.46.1`
- **Versión de Python:** `Python 3.14.4` (con `prometheus_client`)
- **Versión de promtool o parser equivalente:** `promtool, version 2.53.5+ds1` + `prometheus_client.parser.text_string_to_metric_families`

> **Nota de compilación en GCC 15:** Debido a que `CMakeLists.txt` en el commit probado aplica `-include cstdint` únicamente de forma `PRIVATE` sobre `SQLiteCpp` y `src/storage/schema.cpp` incluye cabeceras de `SQLiteCpp` con `uint32_t`, la compilación externa de prueba se configuró mediante `-DCMAKE_CXX_FLAGS="-include cstdint"` sin modificar ningún archivo fuente del repositorio.

---

## 2. Registro de resultados

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
| --- | --- | --- | --- | --- |
| PULSE-FMT2-01 | `chuspapulse --once --format prometheus` finalizó con código `0`, emitiendo 17 familias de métricas reales válidas. `formato()` devuelve `prometheus` y `contentType()` devuelve `text/plain; version=0.0.4`. `prometheus_client` interpretó las 17 familias sin errores sintácticos; `promtool` devolvió código `3` (solo advertencias de sufijo `_total` por estilo). | Pasa | `tests/manuales/evidencias/formateador-prometheus/01.prom`, `01.log`, `01.exit`, `01-metadata.txt`, `01.parser.log`, `01.prom.check.log` | N/A |
| PULSE-FMT2-02 | Tanto `GET /metrics` como `GET /metrics/prometheus` respondieron HTTP `200` con `Content-Type: text/plain; version=0.0.4` y cuerpos Prometheus válidos interpretados sin errores por `prometheus_client` (`promtool` código `3` por advertencias de sufijo `_total`). | Pasa | `tests/manuales/evidencias/formateador-prometheus/02-metrics.headers`, `02-metrics.prom`, `02-metrics.code`, `02-prometheus.headers`, `02-prometheus.prom`, `02-prometheus.code`, `server.log` | N/A |
| PULSE-FMT2-03 | Se emitieron 2 declaraciones `# HELP` descriptivas seguidas de 2 `# TYPE ... gauge` antes de sus muestras (`25.5` y `1024`), separadas por una línea vacía. `promtool` devolvió código `0`. | Pasa | `tests/manuales/evidencias/formateador-prometheus/03.prom`, `03.prom.check.log` | N/A |
| PULSE-FMT2-04 | Los nombres se normalizaron exactamente a `chuspapulse_disk_sda_1_used 12`, `chuspapulse_9cpu 5` y `chuspapulse_net_rx_bytes 7`, cumpliendo `[a-zA-Z_:][a-zA-Z0-9_:]*`. `promtool` devolvió código `0`. | Pasa | `tests/manuales/evidencias/formateador-prometheus/04.prom`, `04.prom.check.log` | N/A |
| PULSE-FMT2-05 | Los valores controlados (`0`, `-12.5`, `3.125`, `1000000000`) y todas las muestras reales de `01.prom` resultaron numéricas y finitas (`math.isfinite`). `promtool` devolvió código `0`. | Pasa | `tests/manuales/evidencias/formateador-prometheus/05.prom`, `01.prom`, `05.prom.check.log` | N/A |
| PULSE-FMT2-06 | Se agrupó `chuspapulse_cpu_usage` bajo una sola pareja `# HELP` / `# TYPE` con `core="0"` (`10`) y `core="1"` (`20`) en orden, seguida de `chuspapulse_memory_used 1024`. `promtool` devolvió código `0`. | Pasa | `tests/manuales/evidencias/formateador-prometheus/06.prom`, `06.prom.check.log` | N/A |
| PULSE-FMT2-07 | La muestra se serializó en una sola línea física de 3 líneas totales (`HELP`, `TYPE`, muestra): `chuspapulse_disk_path{path="C:\\temp",text="a\"b",note="linea1\nlinea2"} 7`. `promtool` devolvió código `0`. | Pasa | `tests/manuales/evidencias/formateador-prometheus/07.prom`, `07.prom.check.log` | N/A |
| PULSE-FMT2-08 | Las entradas con labels mal formados se normalizaron como nombres completos sin emitir llaves en las métricas (`chuspapulse_bad_9label__x__ 4`, `chuspapulse_bad_core_1_ 5`, `chuspapulse_bad_core__x_ 6`). `promtool` devolvió código `0`. | Pasa | `tests/manuales/evidencias/formateador-prometheus/08.prom`, `08.prom.check.log` | N/A |
| PULSE-FMT2-09 | `net.rx` y `net-rx` generaron sufijos FNV-1a distintos e invariantes al orden (`chuspapulse_net_rx_548b0eb8` = `10` y `chuspapulse_net_rx_f641f9cd` = `20`); `disk\used` y `disk\nused` escaparon correctamente en `# HELP` (`nombre original: disk\\used` y `nombre original: disk\nused`). | Pasa | `tests/manuales/evidencias/formateador-prometheus/09.prom`, `09-inversa.prom`, `09-help.prom` | N/A |
| PULSE-FMT2-10 | Un snapshot sin métricas finalizó con código `0` y generó exactamente `0` bytes sin `HELP`, `TYPE` ni muestras. `promtool` devolvió código `0`. | Pasa | `tests/manuales/evidencias/formateador-prometheus/10.prom`, `10.exit`, `10.prom.check.log` | N/A |
| PULSE-FMT2-11 | Los valores especiales se serializaron en su forma canónica exacta: `chuspapulse_test_nan NaN`, `chuspapulse_test_positive +Inf` y `chuspapulse_test_negative -Inf`. `promtool` devolvió código `0`. | Pasa | `tests/manuales/evidencias/formateador-prometheus/11.prom`, `11.prom.check.log` | N/A |
| PULSE-FMT2-12 | `formatearHistorial` expuso únicamente el último snapshot (`chuspapulse_test_history 20`, omitiendo el valor `10` anterior), y un historial vacío produjo `0` bytes. `promtool` devolvió código `0`. | Pasa | `tests/manuales/evidencias/formateador-prometheus/12.prom`, `12-vacio.prom`, `12.prom.check.log`, `12-vacio.prom.check.log` | N/A |
| PULSE-FMT2-13 | Se validaron las 17 exposiciones generadas con `promtool check metrics` y `prometheus_client`. Ninguna presentó errores sintácticos (`0` en 12 archivos y `3` por advertencia de lint `_total` en 5 archivos). | Pasa | `tests/manuales/evidencias/formateador-prometheus/13-validacion.log` | N/A |
| PULSE-FMT2-14 | `promtool` rechazó las 3 muestras sintácticamente inválidas con código `1` (`invalid metric name`, `invalid escape sequence '\q'`, `expected float as value`). Ambos endpoints HTTP rechazaron `?format=json` con HTTP `400` y cuerpo `{"error":"parametros no soportados"}`. | Pasa | `tests/manuales/evidencias/formateador-prometheus/14-validacion.log`, `14-nombre.prom`, `14-label.prom`, `14-valor.prom`, `14-http-metrics.json`, `14-http-prometheus.json` | N/A |
| PULSE-FMT2-15 | Los valores con 15 dígitos significativos se representaron con punto decimal como `chuspapulse_test_precision 1.23456789012346` y `chuspapulse_test_small 1.23456789012346e-07`. `promtool` devolvió código `0`. | Pasa | `tests/manuales/evidencias/formateador-prometheus/15.prom`, `15.prom.check.log` | N/A |

---

## 3. Resumen de ejecución

- **Total planificado:** 15
- **Total ejecutado:** 15
- **Pasa:** 15
- **Falla:** 0
- **Bloqueado:** 0
- **Bugs registrados:** Ninguno (0 fallos confirmados).
- **Observaciones:**
  - Todas las exposiciones generadas por `FormatterPrometheus` (CLI `--once --format prometheus`, endpoints HTTP `/metrics` y `/metrics/prometheus`, y pruebas controladas de borde) son sintácticamente válidas según `promtool` 2.53.5 y `prometheus_client`.
  - En las métricas reales del sistema (`01.prom`, `02-metrics.prom`, `02-prometheus.prom`) y en la métrica `net.rx` (`09.prom`), `promtool check metrics` devuelve código `3` únicamente por advertencias de convención de nombres (`_total` en contadores/gauges), sin errores de parseo.
  - En `PULSE-FMT2-03`, el formateador emite mensajes `# HELP` descriptivos específicos del dominio (`Porcentaje de uso de CPU.` y `Memoria RAM utilizada en bytes.`) manteniendo el orden estricto `# HELP`, `# TYPE ... gauge`, muestra y línea en blanco entre familias.
