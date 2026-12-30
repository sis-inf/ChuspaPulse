#!/usr/bin/env python3
"""Detector de anomalías estadísticas para las métricas de ChuspaPulse.

Lee una columna de la tabla snapshots de la base SQLite de ChuspaPulse y
busca puntos anómalos con media móvil y z-score:

  - para cada punto se toma la ventana de los --ventana valores anteriores
    (sin incluir el punto actual),
  - se calcula la media y la desviación estándar muestral de esa ventana,
  - z = (valor - media) / desviación; el punto es anómalo si |z| supera
    --z-umbral.

Casos límite:
  - Si la desviación estándar de la ventana es 0 (valores constantes), el
    z-score no está definido: ese punto no se marca como anomalía y se cuenta
    en "ventanas_sin_variacion".
  - Si hay --ventana puntos o menos, no hay suficientes datos para evaluar.

Solo usa la biblioteca estándar de Python (3.8 o superior). La base de datos
se abre en modo de solo lectura. Los timestamps se reportan en Unix y en UTC.

Códigos de salida:
  0  el análisis se completó (con o sin anomalías)
  1  error de uso, de lectura o de base de datos (incluye BD inexistente)
  2  no hay suficientes puntos para la ventana indicada
"""

import argparse
import json
import sqlite3
import statistics
import sys
from datetime import datetime, timezone
from pathlib import Path

# Columnas numéricas de snapshots (src/storage/schema.cpp).
METRICAS = (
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


class ParserAnomalias(argparse.ArgumentParser):
    """Parser que termina con código 1 (y no 2) ante un error de uso."""

    def error(self, message):
        self.print_usage(sys.stderr)
        self.exit(1, f"{self.prog}: error: {message}\n")


def crear_parser():
    parser = ParserAnomalias(
        prog="detector_anomalias_metricas.py",
        description=(
            "Detecta anomalías en una métrica de chuspapulse.db con media "
            "móvil y z-score."
        ),
        epilog=(
            "Códigos de salida: 0 análisis completo, 1 error, "
            "2 puntos insuficientes."
        ),
    )
    parser.add_argument(
        "--db", default="chuspapulse.db",
        help="ruta de la base SQLite de ChuspaPulse (por defecto: chuspapulse.db)",
    )
    parser.add_argument(
        "--metrica", default="cpu_usage", choices=METRICAS,
        help="columna de snapshots a analizar (por defecto: cpu_usage)",
    )
    parser.add_argument(
        "--ventana", type=int, default=30,
        help="cantidad de puntos anteriores de la ventana móvil, mínimo 2 "
             "(por defecto: 30)",
    )
    parser.add_argument(
        "--z-umbral", type=float, default=3.0,
        help="se marca anomalía si |z| supera este valor, mayor que 0 "
             "(por defecto: 3.0)",
    )
    parser.add_argument(
        "--json", action="store_true",
        help="imprime el resultado en JSON en lugar de texto",
    )
    return parser


def fecha_utc(ts):
    try:
        return datetime.fromtimestamp(ts, tz=timezone.utc).strftime(
            "%Y-%m-%d %H:%M:%S"
        )
    except (OverflowError, OSError, ValueError):
        return str(ts)


def leer_serie(ruta, columna):
    """Devuelve [(timestamp, valor)] ordenado; ignora valores nulos."""
    uri = ruta.resolve().as_uri() + "?mode=ro"
    conexion = sqlite3.connect(uri, uri=True)
    try:
        # 'columna' proviene de la lista cerrada METRICAS (argparse choices).
        filas = conexion.execute(
            f"SELECT timestamp, {columna} FROM snapshots ORDER BY timestamp"
        ).fetchall()
    finally:
        conexion.close()
    return [(ts, v) for ts, v in filas if v is not None]


def detectar(serie, ventana, z_umbral):
    anomalias = []
    sin_variacion = 0
    valores = [v for _, v in serie]

    for i in range(ventana, len(serie)):
        previos = valores[i - ventana:i]
        media = statistics.fmean(previos)
        desviacion = statistics.stdev(previos)
        if desviacion == 0:
            sin_variacion += 1
            continue
        z = (valores[i] - media) / desviacion
        if abs(z) > z_umbral:
            anomalias.append({
                "timestamp": serie[i][0],
                "fecha_utc": fecha_utc(serie[i][0]),
                "valor": valores[i],
                "media_ventana": round(media, 4),
                "desviacion_ventana": round(desviacion, 4),
                "z_score": round(z, 4),
            })
    return anomalias, sin_variacion


def main(argv=None):
    args = crear_parser().parse_args(argv)

    if args.ventana < 2:
        print("Error: --ventana debe ser al menos 2", file=sys.stderr)
        return 1
    if args.z_umbral <= 0:
        print("Error: --z-umbral debe ser mayor que 0", file=sys.stderr)
        return 1

    ruta = Path(args.db)
    if not ruta.is_file():
        print(f"Error: la base de datos no existe: {ruta}", file=sys.stderr)
        return 1

    try:
        serie = leer_serie(ruta, args.metrica)
    except sqlite3.Error as exc:
        print(
            f"Error: no se pudo leer la tabla snapshots de {ruta} ({exc}). "
            "¿Es una base de datos de ChuspaPulse?",
            file=sys.stderr,
        )
        return 1

    if len(serie) <= args.ventana:
        print(
            f"Puntos insuficientes: hay {len(serie)} y la ventana es de "
            f"{args.ventana} (se necesitan más de {args.ventana}). "
            "Reduce --ventana o deja correr ChuspaPulse más tiempo.",
            file=sys.stderr,
        )
        return 2

    anomalias, sin_variacion = detectar(serie, args.ventana, args.z_umbral)
    evaluados = len(serie) - args.ventana

    if args.json:
        print(json.dumps({
            "db": str(ruta),
            "metrica": args.metrica,
            "ventana": args.ventana,
            "z_umbral": args.z_umbral,
            "puntos_totales": len(serie),
            "puntos_evaluados": evaluados,
            "ventanas_sin_variacion": sin_variacion,
            "anomalias": anomalias,
        }, ensure_ascii=False, indent=2))
        return 0

    print(f"Base: {ruta}")
    print(f"Métrica: {args.metrica} | ventana: {args.ventana} | "
          f"z-umbral: {args.z_umbral}")
    print(f"Puntos: {len(serie)} totales, {evaluados} evaluados, "
          f"{sin_variacion} ventanas sin variación")
    if not anomalias:
        print("No se detectaron anomalías.")
    else:
        print(f"Anomalías detectadas: {len(anomalias)}")
        for a in anomalias:
            print(f"  {a['timestamp']}  {a['fecha_utc']} UTC  "
                  f"valor={a['valor']}  media={a['media_ventana']}  "
                  f"z={a['z_score']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())