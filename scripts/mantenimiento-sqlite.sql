-- =============================================================================
-- mantenimiento-sqlite.sql
-- Mantenimiento periodico de la base SQLite de ChuspaPulse.
--
-- Tablas reales (definidas en src/storage/schema.cpp):
--   snapshots(timestamp, cpu_usage, cpu_cores, memory_total, memory_used,
--             memory_available, disk_total, disk_used, disk_free,
--             network_rx_bytes, network_tx_bytes)
--   alerts(id, timestamp, metrica, umbral, valor, mensaje)
-- En ambas tablas `timestamp` es un Unix timestamp en SEGUNDOS (UTC).
--
-- Uso (reemplaza chuspapulse.db por el valor de `ruta_db` de tu configuracion):
--   sqlite3 chuspapulse.db < scripts/mantenimiento-sqlite.sql
--
-- Recomendaciones antes de ejecutarlo:
--   * Haz una copia de seguridad del archivo .db (y de sus -wal / -shm si existen).
--   * Ejecuta el script con el agente detenido o en un momento de poca actividad:
--     VACUUM necesita espacio libre en disco similar al tamano de la base y
--     bloquea las escrituras mientras se ejecuta.
--   * Es seguro volver a ejecutarlo: todo lo que crea usa IF NOT EXISTS y la
--     purga viene comentada.
-- =============================================================================


-- -----------------------------------------------------------------------------
-- 1. Parametros de rendimiento
-- -----------------------------------------------------------------------------

-- Modo WAL: lecturas y escrituras concurrentes (por ejemplo, el sampler guardando
-- snapshots mientras la API HTTP consulta el historial). Es persistente: queda
-- guardado en el archivo de la base. La aplicacion ya lo activa al abrirla
-- (Storage::Storage); aqui se repite para bases creadas o abiertas por otra via.
PRAGMA journal_mode=WAL;

-- synchronous=NORMAL: con WAL reduce los fsync y sigue siendo consistente. Ante un
-- corte de energia solo se pueden perder las ultimas transacciones, no corromperse
-- la base. Es un ajuste POR CONEXION: solo afecta a esta ejecucion del script.
PRAGMA synchronous=NORMAL;


-- -----------------------------------------------------------------------------
-- 2. Indices
-- -----------------------------------------------------------------------------

-- Los dos primeros ya los crea inicializarEsquema() con estos mismos nombres; se
-- repiten con IF NOT EXISTS para dejar el script autosuficiente (no duplican nada).

-- Consultas por rango de tiempo sobre snapshots (history, getPromedio, purga).
CREATE INDEX IF NOT EXISTS idx_snapshots_timestamp
    ON snapshots(timestamp);

-- Historial de alertas ordenado por fecha.
CREATE INDEX IF NOT EXISTS idx_alerts_timestamp
    ON alerts(timestamp);

-- Indice compuesto por nombre de metrica y fecha: acelera consultas como
--   SELECT ... FROM alerts WHERE metrica = 'cpu.usage' AND timestamp >= ?;
-- Nota: `snapshots` no tiene una columna con el nombre de la metrica (cada metrica
-- es una columna), por lo que este indice compuesto solo aplica a `alerts`.
CREATE INDEX IF NOT EXISTS idx_alerts_metrica_timestamp
    ON alerts(metrica, timestamp);


-- -----------------------------------------------------------------------------
-- 3. Purga por antiguedad (PLANTILLA: viene comentada a proposito)
-- -----------------------------------------------------------------------------
-- Ventana de retencion: 30 dias. Para cambiarla, edita '-30 days' (por ejemplo
-- '-7 days' o '-90 days') en TODAS las consultas de este bloque.
--
-- Pasos seguros:
--   a) Haz una copia de seguridad de la base.
--   b) Ejecuta primero las consultas de vista previa (3.1) y revisa los conteos.
--   c) Solo entonces descomenta el bloque 3.2 y vuelve a ejecutar el script.
--
-- Observacion: snapshots tambien se limita por cantidad (Storage::setMaxEntries,
-- 3600 por defecto); esta purga por fecha es un complemento, y es la unica
-- limpieza que existe para `alerts`.

-- 3.1 Vista previa: cuantas filas se borrarian.
-- SELECT COUNT(*) AS snapshots_a_borrar
--   FROM snapshots
--  WHERE timestamp < CAST(strftime('%s', 'now', '-30 days') AS INTEGER);
-- SELECT COUNT(*) AS alertas_a_borrar
--   FROM alerts
--  WHERE timestamp < CAST(strftime('%s', 'now', '-30 days') AS INTEGER);

-- 3.2 Borrado (descomentar solo despues de revisar la vista previa). Va dentro
-- de una transaccion para que sea todo o nada.
-- BEGIN;
-- DELETE FROM snapshots
--  WHERE timestamp < CAST(strftime('%s', 'now', '-30 days') AS INTEGER);
-- DELETE FROM alerts
--  WHERE timestamp < CAST(strftime('%s', 'now', '-30 days') AS INTEGER);
-- COMMIT;


-- -----------------------------------------------------------------------------
-- 4. Estadisticas y compactacion
-- -----------------------------------------------------------------------------

-- Actualiza las estadisticas que usa el planificador de consultas para elegir
-- indices (conviene tras una purga grande o tras crear indices nuevos).
ANALYZE;

-- Reconstruye el archivo y devuelve al sistema operativo el espacio de las filas
-- borradas. No se puede ejecutar dentro de una transaccion: si descomentaste la
-- purga, el COMMIT de arriba debe haberse ejecutado antes de llegar aqui.
VACUUM;
