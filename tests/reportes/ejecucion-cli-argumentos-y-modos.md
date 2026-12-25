# Ejecución de pruebas manuales: argumentos CLI, modos de ejecución y códigos de salida

- **Issue:** #2106
- **Plan:** `tests/casos/funcionales/cli-argumentos-y-modos.md`
- **Ejecutado por:** pabloalonzo-cloud
- **Fecha:** 24/12/2026
- **Commit probado:** `ded51d0` (`dev`)

## Entorno

| Elemento | Versión |
|---|---|
| Sistema operativo | Ubuntu 26.04.1 LTS (WSL2, kernel 6.18.58.1) |
| cmake | 4.2.3 |
| g++ | 15.2.0 |
| curl | 8.18.0 |
| sqlite3 | 3.46.1 |

## Resumen

19 casos ejecutados: 18 Pasa, 1 Falla, 0 Bloqueado.

## Resultados

Las evidencias están en `tests/manuales/evidencias/cli-argumentos-y-modos/`.

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
|---|---|---|---|---|
| PULSE-CLI-01 | `--help` y `-h` salen con 0 y muestran la misma ayuda; `--config` no aparece en ella | Pasa | `PULSE-CLI-01.txt` | |
| PULSE-CLI-02 | Imprime `chuspapulse v0.1.0 (C++17) - 2026` y sale con 0 | Pasa | `PULSE-CLI-02.txt` | |
| PULSE-CLI-03 | Los argumentos se procesan de izquierda a derecha; códigos y mensajes esperados | Pasa | `PULSE-CLI-03.txt` | |
| PULSE-CLI-04 | JSON con `timestamp` y `metricas`; sale con 0 y no crea la base de datos | Pasa | `PULSE-CLI-04.txt` | |
| PULSE-CLI-05 | CSV con cabecera y fila de 8 columnas; `ram_total_mb` distinto de 0 | Pasa | `PULSE-CLI-05.txt` | |
| PULSE-CLI-06 | Formato Prometheus con HELP, TYPE y valores numéricos | Pasa | `PULSE-CLI-06.txt` | |
| PULSE-CLI-07 | Texto con líneas de CPU, RAM, Disco y Red | Pasa | `PULSE-CLI-07.txt` | |
| PULSE-CLI-08 | JSON por defecto; prevalecen `--format` y su última repetición | Pasa | `PULSE-CLI-08.txt` | |
| PULSE-CLI-09 | Se respeta la prioridad `--config`, `chuspapulse.toml`, `pulso.toml` | Pasa | `PULSE-CLI-09.txt` | |
| PULSE-CLI-10 | Intervalo de 1000 ms con `--interval` (10 snapshots nuevos en 10 s); sin él, 10000 ms | Pasa | `PULSE-CLI-10.txt` | |
| PULSE-CLI-11 | Acepta 101 y 3600000; rechaza los valores fuera de rango con 1 | Pasa | `PULSE-CLI-11.txt` | |
| PULSE-CLI-12 | Rechaza todos los valores no numéricos con 1 y el mensaje esperado | Pasa | `PULSE-CLI-12.txt` | |
| PULSE-CLI-13 | `--port` se rechaza; el puerto cambia con `CHUSPAPULSE_SERVIDOR_PUERTO` | Pasa | `PULSE-CLI-13.txt` | |
| PULSE-CLI-14 | `ram` emite además `memory.total` y `memory.available`; `cpu,ram,disk` muestra ocho métricas en lugar de seis | Falla | `PULSE-CLI-14.txt` | #2172 |
| PULSE-CLI-15 | Rechaza las listas inválidas con 1 y sin métricas | Pasa | `PULSE-CLI-15.txt` | |
| PULSE-CLI-16 | Rechaza `xml`, `JSON` y `yaml` con 1 | Pasa | `PULSE-CLI-16.txt` | |
| PULSE-CLI-17 | Rechaza los argumentos desconocidos con 1; no crea la base de datos | Pasa | `PULSE-CLI-17.txt` | |
| PULSE-CLI-18 | Las opciones sin valor salen con 1 y el mensaje esperado | Pasa | `PULSE-CLI-18.txt` | |
| PULSE-CLI-19 | Una ruta inexistente o un directorio en `--config` salen con 1 | Pasa | `PULSE-CLI-19.txt` | |
