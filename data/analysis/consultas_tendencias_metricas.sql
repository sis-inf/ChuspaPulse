-- =============================================================================
-- Consultas de tendencias, picos y alertas sobre chuspapulse.db
-- Esquema: src/storage/schema.cpp (tablas snapshots y alerts)
--
-- Notas generales:
--   * snapshots.timestamp es un Unix timestamp en segundos (UTC).
--   * Las consultas con parametros usan nombres (:umbral_cpu, :umbral_ram,
--     :umbral_disco). Con sqlite3 se pasan con .parameter set :nombre valor
--   * memory_total y memory_available pueden valer 0 si el agente no los
--     recolecto, por eso los porcentajes usan NULLIF para evitar dividir
--     entre cero.
--   * La consulta 6 usa funciones de ventana (SQLite 3.25 o superior).
-- =============================================================================


-- Consulta 1: CPU por hora (promedio, maximo y minimo)
-- Objetivo: ver la tendencia horaria del uso de CPU.
-- Parametros: ninguno.
-- Columnas: hora (UTC), cpu_promedio, cpu_maximo, cpu_minimo (en %),
--           muestras (cantidad de snapshots de esa hora).
SELECT strftime('%Y-%m-%d %H:00', timestamp, 'unixepoch') AS hora,
       ROUND(AVG(cpu_usage), 2) AS cpu_promedio,
       ROUND(MAX(cpu_usage), 2) AS cpu_maximo,
       ROUND(MIN(cpu_usage), 2) AS cpu_minimo,
       COUNT(*)                 AS muestras
FROM snapshots
GROUP BY hora
ORDER BY hora;


-- Consulta 2: RAM por hora (promedio, maximo y minimo)
-- Objetivo: ver la tendencia horaria de la memoria usada.
-- Parametros: ninguno.
-- Columnas: hora (UTC), ram_usada_promedio, ram_usada_maxima,
--           ram_usada_minima (en bytes), ram_pct_promedio (% sobre
--           memory_total, NULL si memory_total vale 0), muestras.
SELECT strftime('%Y-%m-%d %H:00', timestamp, 'unixepoch') AS hora,
       CAST(AVG(memory_used) AS INTEGER) AS ram_usada_promedio,
       MAX(memory_used)                  AS ram_usada_maxima,
       MIN(memory_used)                  AS ram_usada_minima,
       ROUND(100.0 * AVG(memory_used) / NULLIF(AVG(memory_total), 0), 2)
                                         AS ram_pct_promedio,
       COUNT(*)                          AS muestras
FROM snapshots
GROUP BY hora
ORDER BY hora;


-- Consulta 3: disco por hora (promedio, maximo y minimo)
-- Objetivo: ver la tendencia horaria del espacio usado en disco.
-- Parametros: ninguno.
-- Columnas: hora (UTC), disco_usado_promedio, disco_usado_maximo,
--           disco_usado_minimo (en bytes), disco_pct_promedio (% sobre
--           disk_total, NULL si disk_total vale 0), muestras.
SELECT strftime('%Y-%m-%d %H:00', timestamp, 'unixepoch') AS hora,
       CAST(AVG(disk_used) AS INTEGER) AS disco_usado_promedio,
       MAX(disk_used)                  AS disco_usado_maximo,
       MIN(disk_used)                  AS disco_usado_minimo,
       ROUND(100.0 * AVG(disk_used) / NULLIF(AVG(disk_total), 0), 2)
                                       AS disco_pct_promedio,
       COUNT(*)                        AS muestras
FROM snapshots
GROUP BY hora
ORDER BY hora;


-- Consulta 4: picos de CPU por encima de un umbral
-- Objetivo: listar los snapshots donde la CPU supero el umbral.
-- Parametros: :umbral_cpu (porcentaje, por ejemplo 80.0).
-- Columnas: timestamp (Unix), fecha_utc, cpu_usage (%).
SELECT timestamp,
       datetime(timestamp, 'unixepoch') AS fecha_utc,
       cpu_usage
FROM snapshots
WHERE cpu_usage > :umbral_cpu
ORDER BY cpu_usage DESC, timestamp;


-- Consulta 5: picos de RAM o de disco por encima de un umbral
-- Objetivo: listar los snapshots donde la RAM o el disco superaron su umbral.
-- Parametros: :umbral_ram y :umbral_disco (porcentajes, por ejemplo 85.0 y
--             90.0). Solo se evaluan filas con memory_total o disk_total
--             mayor que 0.
-- Columnas: timestamp (Unix), fecha_utc, ram_pct, disco_pct (NULL si no
--           se puede calcular).
SELECT timestamp,
       datetime(timestamp, 'unixepoch') AS fecha_utc,
       ROUND(100.0 * memory_used / NULLIF(memory_total, 0), 2) AS ram_pct,
       ROUND(100.0 * disk_used   / NULLIF(disk_total, 0), 2)   AS disco_pct
FROM snapshots
WHERE (memory_total > 0 AND 100.0 * memory_used / memory_total > :umbral_ram)
   OR (disk_total   > 0 AND 100.0 * disk_used   / disk_total   > :umbral_disco)
ORDER BY timestamp;


-- Consulta 6: tasa de crecimiento diario de registros
-- Objetivo: ver cuantos snapshots se guardan por dia y como cambia ese
--           numero respecto al dia anterior.
-- Parametros: ninguno.
-- Columnas: dia (UTC), registros, variacion (diferencia con el dia anterior,
--           NULL el primer dia), crecimiento_pct (NULL el primer dia).
WITH diario AS (
    SELECT date(timestamp, 'unixepoch') AS dia,
           COUNT(*)                     AS registros
    FROM snapshots
    GROUP BY dia
)
SELECT dia,
       registros,
       registros - LAG(registros) OVER (ORDER BY dia) AS variacion,
       ROUND(100.0 * (registros - LAG(registros) OVER (ORDER BY dia))
             / NULLIF(LAG(registros) OVER (ORDER BY dia), 0), 2) AS crecimiento_pct
FROM diario
ORDER BY dia;


-- Consulta 7: resumen general de la base
-- Objetivo: conocer el volumen y el rango de tiempo de los datos guardados.
-- Parametros: ninguno.
-- Columnas: total_registros, primer_registro_utc, ultimo_registro_utc,
--           dias_con_datos.
SELECT COUNT(*)                                   AS total_registros,
       datetime(MIN(timestamp), 'unixepoch')      AS primer_registro_utc,
       datetime(MAX(timestamp), 'unixepoch')      AS ultimo_registro_utc,
       COUNT(DISTINCT date(timestamp, 'unixepoch')) AS dias_con_datos
FROM snapshots;


-- Consulta 8: resumen de metricas disponibles
-- Objetivo: saber que columnas de snapshots tienen datos reales (distintos
--           de 0) y entre que valores se mueven.
-- Parametros: ninguno.
-- Columnas: metrica (nombre de la columna), muestras_con_dato (valores
--           distintos de 0), minimo, maximo.
SELECT 'cpu_usage' AS metrica, COUNT(NULLIF(cpu_usage, 0)) AS muestras_con_dato, MIN(cpu_usage) AS minimo, MAX(cpu_usage) AS maximo FROM snapshots
UNION ALL
SELECT 'cpu_cores', COUNT(NULLIF(cpu_cores, 0)), MIN(cpu_cores), MAX(cpu_cores) FROM snapshots
UNION ALL
SELECT 'memory_total', COUNT(NULLIF(memory_total, 0)), MIN(memory_total), MAX(memory_total) FROM snapshots
UNION ALL
SELECT 'memory_used', COUNT(NULLIF(memory_used, 0)), MIN(memory_used), MAX(memory_used) FROM snapshots
UNION ALL
SELECT 'memory_available', COUNT(NULLIF(memory_available, 0)), MIN(memory_available), MAX(memory_available) FROM snapshots
UNION ALL
SELECT 'disk_total', COUNT(NULLIF(disk_total, 0)), MIN(disk_total), MAX(disk_total) FROM snapshots
UNION ALL
SELECT 'disk_used', COUNT(NULLIF(disk_used, 0)), MIN(disk_used), MAX(disk_used) FROM snapshots
UNION ALL
SELECT 'disk_free', COUNT(NULLIF(disk_free, 0)), MIN(disk_free), MAX(disk_free) FROM snapshots
UNION ALL
SELECT 'network_rx_bytes', COUNT(NULLIF(network_rx_bytes, 0)), MIN(network_rx_bytes), MAX(network_rx_bytes) FROM snapshots
UNION ALL
SELECT 'network_tx_bytes', COUNT(NULLIF(network_tx_bytes, 0)), MIN(network_tx_bytes), MAX(network_tx_bytes) FROM snapshots;


-- Consulta 9: alertas disparadas por metrica
-- Objetivo: resumir el historial de la tabla alerts.
-- Parametros: ninguno.
-- Columnas: metrica, disparos, valor_maximo, primera_utc, ultima_utc.
SELECT metrica,
       COUNT(*)                              AS disparos,
       MAX(valor)                            AS valor_maximo,
       datetime(MIN(timestamp), 'unixepoch') AS primera_utc,
       datetime(MAX(timestamp), 'unixepoch') AS ultima_utc
FROM alerts
GROUP BY metrica
ORDER BY disparos DESC;