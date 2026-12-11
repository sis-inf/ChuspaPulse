#!/usr/bin/env python3
"""ETL incremental de chuspapulse.db a CSV, JSONL o Parquet.

Extrae filas de la tabla snapshots de la base SQLite de ChuspaPulse en el
rango --from / --to, aplica controles de calidad, normaliza los timestamps a
ISO-8601 UTC y escribe los datos limpios junto con un resumen en JSON.

Controles de calidad (una fila se rechaza si):
  - el timestamp no es un entero, es negativo o está fuera de rango,
  - algún valor es nulo, no numérico o no finito (NaN, infinito).

Salida (en la carpeta --out):
  snapshots.csv | snapshots.jsonl | snapshots.parquet   datos aceptados
  resumen.json                                          metadatos del ETL

Formatos: csv y jsonl usan solo la biblioteca estándar de Python (3.8 o
superior). parquet requiere el paquete opcional pyarrow; si no está
instalado, se informa con un error claro.

La base de datos se abre en modo de solo lectura.

Códigos de salida:
  0  el ETL se completó
  1  error de uso, de lectura, de escritura o de base de datos
  2  no hay filas en el rango indicado
"""

import argparse
import csv
import json
import math
import sqlite3
import sys
from datetime import datetime, timezone
from pathlib import Path

COLUMNAS = (
    "cpu_usage",
    "cpu_cores",
    "memory_total",
    "memory_used",
    "memory_available",
    "disk_total",
    "disk_used",
    "disk_free",
    "network_rx_bytes",
    "network_tx_bytes",
)
CAMPOS_SALIDA = ("timestamp", "timestamp_utc") + COLUMNAS
# Límite razonable de timestamp: año 9999.
TS_MAXIMO = 253402300799


class ParserETL(argparse.ArgumentParser):
    """Parser que termina con código 1 (y no 2) ante un error de uso."""

    def error(self, message):
        self.print_usage(sys.stderr)
        self.exit(1, f"{self.prog}: error: {message}\n")


def crear_parser():
    parser = ParserETL(
        prog="etl_sqlite_a_parquet_csv.py",
        description=(
            "Extrae snapshots de chuspapulse.db por rango, descarta filas "
            "corruptas o NaN, normaliza timestamps a ISO-8601 UTC y escribe "
            "CSV, JSONL o Parquet con un resumen."
        ),
        epilog="Códigos de salida: 0 correcto, 1 error, 2 sin filas en el rango.",
    )
    parser.add_argument(
        "--db", default="chuspapulse.db",
        help="ruta de la base SQLite de ChuspaPulse (por defecto: chuspapulse.db)",
    )
    parser.add_argument(
        "--out", default="salida_etl",
        help="carpeta de salida (por defecto: salida_etl)",
    )
    parser.add_argument(
        "--from", dest="desde", default=None,
        help="inicio del rango (inclusive): Unix timestamp o fecha ISO-8601 "
             "(por ejemplo 2026-12-01 o 2026-12-01T10:00:00Z)",
    )
    parser.add_argument(
        "--to", dest="hasta", default=None,
        help="fin del rango (inclusive), mismo formato que --from",
    )
    parser.add_argument(
        "--format", dest="formato", default="csv",
        choices=("csv", "jsonl", "parquet"),
        help="formato de salida (por defecto: csv). parquet requiere pyarrow",
    )
    return parser


def parsear_instante(texto):
    """Convierte un Unix timestamp o una fecha ISO-8601 (UTC) a entero."""
    texto = texto.strip()
    try:
        return int(texto)
    except ValueError:
        pass
    iso = texto[:-1] + "+00:00" if texto.endswith(("Z", "z")) else texto
    try:
        momento = datetime.fromisoformat(iso)
    except ValueError:
        raise ValueError(
            f"fecha no válida: '{texto}' (use Unix timestamp o ISO-8601)"
        )
    if momento.tzinfo is None:
        momento = momento.replace(tzinfo=timezone.utc)
    return int(momento.timestamp())


def iso_utc(ts):
    return datetime.fromtimestamp(ts, tz=timezone.utc).strftime(
        "%Y-%m-%dT%H:%M:%SZ"
    )


def validar_fila(fila):
    """Devuelve (fila_limpia, None) o (None, motivo_de_rechazo)."""
    ts = fila[0]
    if isinstance(ts, bool) or not isinstance(ts, int):
        return None, "timestamp_no_entero"
    if ts < 0 or ts > TS_MAXIMO:
        return None, "timestamp_fuera_de_rango"

    valores = []
    for dato in fila[1:]:
        if dato is None:
            return None, "valor_nulo"
        if isinstance(dato, bool) or not isinstance(dato, (int, float)):
            return None, "valor_no_numerico"
        if isinstance(dato, float) and not math.isfinite(dato):
            return None, "valor_no_finito"
        valores.append(dato)

    return (ts, iso_utc(ts), *valores), None


def extraer(ruta, desde, hasta):
    consulta = f"SELECT timestamp, {', '.join(COLUMNAS)} FROM snapshots"
    condiciones, parametros = [], []
    if desde is not None:
        condiciones.append("timestamp >= ?")
        parametros.append(desde)
    if hasta is not None:
        condiciones.append("timestamp <= ?")
        parametros.append(hasta)
    if condiciones:
        consulta += " WHERE " + " AND ".join(condiciones)
    consulta += " ORDER BY timestamp"

    uri = ruta.resolve().as_uri() + "?mode=ro"
    conexion = sqlite3.connect(uri, uri=True)
    try:
        return conexion.execute(consulta, parametros).fetchall()
    finally:
        conexion.close()


def escribir_csv(destino, filas):
    with open(destino, "w", encoding="utf-8", newline="") as f:
        escritor = csv.writer(f, lineterminator="\n")
        escritor.writerow(CAMPOS_SALIDA)
        escritor.writerows(filas)


def escribir_jsonl(destino, filas):
    with open(destino, "w", encoding="utf-8", newline="") as f:
        for fila in filas:
            f.write(json.dumps(dict(zip(CAMPOS_SALIDA, fila))) + "\n")


def escribir_parquet(destino, filas):
    import pyarrow as pa
    import pyarrow.parquet as pq

    columnas = {
        campo: [fila[i] for fila in filas]
        for i, campo in enumerate(CAMPOS_SALIDA)
    }
    pq.write_table(pa.table(columnas), destino)


def main(argv=None):
    args = crear_parser().parse_args(argv)

    try:
        desde = parsear_instante(args.desde) if args.desde else None
        hasta = parsear_instante(args.hasta) if args.hasta else None
    except ValueError as exc:
        print(f"Error: {exc}", file=sys.stderr)
        return 1
    if desde is not None and hasta is not None and desde > hasta:
        print("Error: --from no puede ser posterior a --to", file=sys.stderr)
        return 1

    if args.formato == "parquet":
        try:
            import pyarrow  # noqa: F401
        except ImportError:
            print(
                "Error: el formato parquet requiere el paquete opcional "
                "pyarrow (pip install pyarrow). Use --format csv o jsonl.",
                file=sys.stderr,
            )
            return 1

    ruta_db = Path(args.db)
    if not ruta_db.is_file():
        print(f"Error: la base de datos no existe: {ruta_db}", file=sys.stderr)
        return 1

    try:
        crudas = extraer(ruta_db, desde, hasta)
    except sqlite3.Error as exc:
        print(
            f"Error: no se pudo leer la tabla snapshots de {ruta_db} ({exc}). "
            "¿Es una base de datos de ChuspaPulse?",
            file=sys.stderr,
        )
        return 1

    if not crudas:
        print("No hay filas en el rango indicado.", file=sys.stderr)
        return 2

    aceptadas, rechazos = [], {}
    for fila in crudas:
        limpia, motivo = validar_fila(fila)
        if motivo:
            rechazos[motivo] = rechazos.get(motivo, 0) + 1
        else:
            aceptadas.append(limpia)

    carpeta = Path(args.out)
    nombre_datos = f"snapshots.{args.formato}"
    escritores = {
        "csv": escribir_csv,
        "jsonl": escribir_jsonl,
        "parquet": escribir_parquet,
    }
    resumen = {
        "db": str(ruta_db),
        "formato": args.formato,
        "desde": iso_utc(desde) if desde is not None else None,
        "hasta": iso_utc(hasta) if hasta is not None else None,
        "filas_extraidas": len(crudas),
        "filas_aceptadas": len(aceptadas),
        "filas_rechazadas": len(crudas) - len(aceptadas),
        "motivos_rechazo": rechazos,
        "primer_timestamp_utc": aceptadas[0][1] if aceptadas else None,
        "ultimo_timestamp_utc": aceptadas[-1][1] if aceptadas else None,
        "archivo_datos": nombre_datos,
        "generado_utc": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
    }

    try:
        carpeta.mkdir(parents=True, exist_ok=True)
        escritores[args.formato](carpeta / nombre_datos, aceptadas)
        (carpeta / "resumen.json").write_text(
            json.dumps(resumen, ensure_ascii=False, indent=2) + "\n",
            encoding="utf-8",
        )
    except OSError as exc:
        print(f"Error: no se pudo escribir en {carpeta}: {exc}", file=sys.stderr)
        return 1

    print(
        f"ETL completo: {resumen['filas_extraidas']} extraídas, "
        f"{resumen['filas_aceptadas']} aceptadas, "
        f"{resumen['filas_rechazadas']} rechazadas."
    )
    for motivo, cantidad in sorted(rechazos.items()):
        print(f"  rechazo {motivo}: {cantidad}")
    print(f"Datos: {carpeta / nombre_datos}")
    print(f"Resumen: {carpeta / 'resumen.json'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())