# Ejecución de pruebas manuales: endpoint de historial y persistencia SQLite

- **Issue:** #2139
- **Plan:** `tests/casos/funcionales/http-history-y-persistencia-sqlite.md`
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

13 casos ejecutados: 13 Pasa, 0 Falla, 0 Bloqueado.

En PULSE-SQL-13 el agente se detuvo enviando SIGINT desde un script, equivalente a `Ctrl+C`.

## Resultados

Las evidencias están en `tests/manuales/evidencias/http-history-y-persistencia-sqlite/`.

| ID | Resultado real | Estado (Pasa/Falla/Bloqueado) | Evidencia | Bug (#) |
| --- | --- | --- | --- | --- |
| PULSE-SQL-01 | Se crean `pulse.db`, las tablas `alerts` y `snapshots` y el índice `idx_snapshots_timestamp` | Pasa | `PULSE-SQL-01.txt` | |
| PULSE-SQL-02 | De 4 a 14 registros en 10 s, con intervalo de 1000 ms | Pasa | `PULSE-SQL-02.txt` | |
| PULSE-SQL-03 | HTTP 200 en JSON; `total` 14, igual al conteo en SQLite, en orden ascendente | Pasa | `PULSE-SQL-03.txt` | |
| PULSE-SQL-04 | HTTP 200; `total` 6, igual al conteo en SQLite, dentro del rango pedido | Pasa | `PULSE-SQL-04.txt` | |
| PULSE-SQL-05 | `total` 3, con los tres timestamps más antiguos de la base | Pasa | `PULSE-SQL-05.txt` | |
| PULSE-SQL-06 | `limite` 1 y 10000 dan 200; 0 y 10001 dan 400 | Pasa | `PULSE-SQL-06.txt` | |
| PULSE-SQL-07 | Rango invertido da 400; `desde` igual a `hasta` da 200 con `total` 0 | Pasa | `PULSE-SQL-07.txt` | |
| PULSE-SQL-08 | Los valores no numéricos o negativos dan 400 con el mensaje esperado | Pasa | `PULSE-SQL-08.txt` | |
| PULSE-SQL-09 | `/history` da 404; `from`, `to` y `limit` dan 400 | Pasa | `PULSE-SQL-09.txt` | |
| PULSE-SQL-10 | Parámetro repetido da 400 | Pasa | `PULSE-SQL-10.txt` | |
| PULSE-SQL-11 | Se guarda y devuelve el timestamp 4102444800; el máximo de 64 bits da 200 y el desbordado 400 | Pasa | `PULSE-SQL-11.txt` | |
| PULSE-SQL-12 | Con `hasta=0` y sin `hasta`, `total` 16 en ambas | Pasa | `PULSE-SQL-12.txt` | |
| PULSE-SQL-13 | Los datos se conservan tras reiniciar; el mínimo sigue igual y los registros pasan de 16 a 20 | Pasa | `PULSE-SQL-13.txt` | |
