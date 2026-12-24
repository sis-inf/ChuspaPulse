# Administración del historial SQLite de ChuspaPulse

El agente guarda las mediciones en la base indicada por `[storage].ruta_db` en
`pulso.toml`. Si la ruta es relativa, se resuelve desde donde se inicia el agente.
Antes de analizar un período, comprueba qué fechas cubre la base.

## Esquema

Según [schema.cpp](../../src/storage/schema.cpp), ambas tablas usan
`timestamp INTEGER` en segundos Unix (UTC). Todas las columnas son obligatorias.

| Tabla | Columnas además de `timestamp` | Índice temporal |
| --- | --- | --- |
| `snapshots` (una fila por muestra) | `cpu_usage` (REAL), `cpu_cores`, `memory_total`, `memory_used`, `memory_available`, `disk_total`, `disk_used`, `disk_free`, `network_rx_bytes` y `network_tx_bytes` (INTEGER) | `idx_snapshots_timestamp` |
| `alerts` (una fila por alerta) | `id` (INTEGER PRIMARY KEY AUTOINCREMENT), `metrica` y `mensaje` (TEXT), `umbral` y `valor` (REAL) | `idx_alerts_timestamp` |

El tiempo no es una clave única. En `snapshots` las métricas tienen valor
predeterminado cero. Comprueba los totales antes de calcular porcentajes.

## Espacio y retención

Para un intervalo de **t** segundos y **d** días completos, se generan
`86 400 × d / t` muestras. Estima el espacio en MiB como
`muestras × bytes por muestra / 1 048 576`. La tabla supone 128 bytes por
muestra con su índice, como hipótesis de planificación. Representa el volumen
generado antes de purgar, sin alertas, páginas libres ni archivos WAL.

| Intervalo | Muestras/día | MiB/día | MiB en 30 días | Cobertura de 3600 muestras |
| --- | ---: | ---: | ---: | ---: |
| 1 s | 86 400 | 10,55 | 316,41 | 1 h |
| 5 s | 17 280 | 2,11 | 63,28 | 5 h |
| 60 s | 1 440 | 0,18 | 5,27 | 60 h |

[Storage](../../src/storage/storage.hpp) limita por defecto el historial a
3600 muestras y [descarta las más antiguas](../../src/storage/storage.cpp).
Para la base activa usa `min(muestras, 3600)` con ese límite. La purga libera
páginas para reutilización y el archivo puede conservar su tamaño. Para ajustar
la estimación, mide una copia representativa con `PRAGMA page_count;` y
`PRAGMA page_size;` y multiplica ambos valores para obtener los bytes del
archivo completo. Presupuesta aparte las alertas según su frecuencia y la
longitud de los mensajes.

Para comparar semanas, recomiendo conservar 30 días de datos archivados.
Exporta las muestras antes de que roten (por ejemplo, cada 4 h a 5 s) y evita
duplicar los períodos solapados. Respalda las alertas antes de purgarlas por
fecha, ya que el límite de muestras no las cubre. La plantilla de purga de
30 días viene comentada en el script de mantenimiento.

## Respaldo, consultas y reporte

Desde la raíz del repositorio, usa Bash, la consola SQLite con soporte para
`.parameter` y funciones de ventana, y Python 3. Ajusta `DB` a una base creada
por el agente con varias muestras. El ejemplo supone un intervalo de 10 s.
La copia de trabajo permite probar el mantenimiento sin modificar el original.

```bash
set -e
DB=chuspapulse.db
test -s "$DB"
DIR=$(mktemp -d)
sqlite3 -readonly "$DB" ".backup '$DIR/respaldo.db'"
sqlite3 "$DIR/respaldo.db" 'PRAGMA integrity_check;'
sqlite3 "$DIR/respaldo.db" ".backup '$DIR/trabajo.db'"
BASE="$DIR/trabajo.db"
sqlite3 "$BASE" "SELECT count(*), datetime(min(timestamp),'unixepoch'),
  datetime(max(timestamp),'unixepoch') FROM snapshots;"
echo "$DIR"
```

Comprueba que la integridad devuelva `ok` y que haya muestras del período
deseado. En la misma sesión, ejecuta el mantenimiento y consulta tendencias
con umbrales de CPU, RAM y disco en porcentaje. Reserva espacio adicional
para `VACUUM` y evita escrituras concurrentes durante el mantenimiento.

```bash
sqlite3 -bail "$BASE" < scripts/mantenimiento-sqlite.sql
sqlite3 -bail -header -column "$BASE" <<'SQL'
.parameter init
.parameter set :umbral_cpu 80
.parameter set :umbral_ram 85
.parameter set :umbral_disco 90
.read data/analysis/consultas_tendencias_metricas.sql
SQL
```

Para revisar cobertura, huecos y picos, indica el intervalo real en segundos.
El informe se guarda junto a las copias. Conserva el respaldo intacto en
almacenamiento persistente antes de retirar el directorio temporal.

```bash
python3 data/analysis/exportar_reporte_sla.py --db "$BASE" --intervalo 10 --out "$DIR/sla.md"
cat "$DIR/sla.md"
```
